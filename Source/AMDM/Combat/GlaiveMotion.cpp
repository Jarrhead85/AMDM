#include "Combat/GlaiveMotion.h"

FVector FGlaiveMotion::BaseGripLocation()
{
    return FVector(45.0, -20.0, 85.0);
}

FRotator FGlaiveMotion::BaseGripRotation()
{
    return FRotator(55.0, 45.0, 0.0);
}

namespace
{
    FTransform GetBasePose(const FTransform& Base)
    {
        return Base.Equals(FTransform::Identity, 0.0001f)
            ? FTransform(FGlaiveMotion::BaseGripRotation(), FGlaiveMotion::BaseGripLocation())
            : Base;
    }

    FTransform MakePoseFromRadians(const FTransform& Base, double Radians)
    {
        const FTransform ActualBase = GetBasePose(Base);
        const double Pitch = ActualBase.GetRotation().Rotator().Pitch + 50.0 * FMath::Sin(Radians);
        const double ActorYaw = ActualBase.GetRotation().Rotator().Yaw * FMath::Cos(Radians);
        return FTransform(FRotator(Pitch, ActorYaw, 0.0), ActualBase.GetLocation());
    }

    FTransform MakePose(const FTransform& Base, double Yaw)
    {
        return MakePoseFromRadians(Base, FMath::DegreesToRadians(Yaw));
    }

    FTransform WindupPose(const FTransform& Base, const FVector2D& Direction, double PullbackResponseScale, double GestureLength)
    {
        const FTransform ActualBase = GetBasePose(Base);
        const double Radians = FMath::Atan2(Direction.Y, Direction.X);
        const double Pullback = 45.0 * (1.0 - FMath::Exp(-GestureLength / PullbackResponseScale));
        FTransform Pose = MakePoseFromRadians(ActualBase, Radians - FMath::DegreesToRadians(Pullback));
        Pose.SetLocation(ActualBase.GetLocation() - FVector(0.08 * Pullback * FMath::Cos(Radians),
            0.08 * Pullback * FMath::Sin(Radians), 0.0));
        return Pose;
    }

    FTransform AttackPose(const FTransform& Base, double Yaw, double Swing)
    {
        const FTransform ActualBase = GetBasePose(Base);
        const double Radians = FMath::DegreesToRadians(Yaw);
        const double Horizontal = FMath::Cos(Radians);
        const double Vertical = FMath::Sin(Radians);
        const double Pitch = ActualBase.GetRotation().Rotator().Pitch + (50.0 + Swing) * Vertical;
        const double ActorYaw = (ActualBase.GetRotation().Rotator().Yaw + Swing) * Horizontal;
        const FVector GripOffset(0.08 * Swing * Horizontal, 0.08 * Swing * Vertical, 0.0);
        return FTransform(FRotator(Pitch, ActorYaw, 0.0), ActualBase.GetLocation() + GripOffset);
    }

    double SwingHalfArc(ECombatGestureAmplitude Amplitude)
    {
        switch (Amplitude)
        {
        case ECombatGestureAmplitude::Short: return 40.0;
        case ECombatGestureAmplitude::Medium: return 65.0;
        case ECombatGestureAmplitude::Long: return 90.0;
        default: return 40.0;
        }
    }

    FTransform ReadyPose(const FTransform& Base, double Yaw, ECombatGestureAmplitude Amplitude)
    {
        return AttackPose(Base, Yaw, -SwingHalfArc(Amplitude));
    }

    FTransform FollowThroughPose(const FTransform& Base, double Yaw, ECombatGestureAmplitude Amplitude)
    {
        return AttackPose(Base, Yaw, SwingHalfArc(Amplitude));
    }

    FTransform BlendPose(const FTransform& From, const FTransform& To, double Alpha)
    {
        const double Eased = FMath::Clamp(Alpha, 0.0, 1.0);
        const double Weight = Eased * Eased * (3.0 - 2.0 * Eased);
        return FTransform(FQuat::Slerp(From.GetRotation(), To.GetRotation(), Weight).GetNormalized(),
            FMath::Lerp(From.GetLocation(), To.GetLocation(), Weight));
    }

    FTransform SmoothPose(const FTransform& From, const FTransform& To, double DeltaSeconds, double Speed)
    {
        const double Weight = 1.0 - FMath::Exp(-Speed * FMath::Max(0.0, DeltaSeconds));
        return FTransform(FQuat::Slerp(From.GetRotation(), To.GetRotation(), Weight).GetNormalized(),
            FMath::Lerp(From.GetLocation(), To.GetLocation(), Weight));
    }
}

FGlaiveMotion::FGlaiveMotion()
{
    Reset(FTransform::Identity);
}

void FGlaiveMotion::Reset(const FTransform& InCurrentPose)
{
    BasePose = InCurrentPose;
    CurrentPose = InCurrentPose;
    ReleaseStartPose = InCurrentPose;
    RecoveryStartPose = InCurrentPose;
    bReleaseCaptured = false;
    bRecoveryCaptured = false;
}

void FGlaiveMotion::SetContactPose(const FTransform& Pose)
{
    CurrentPose = Pose;
    RecoveryStartPose = Pose;
    bReleaseCaptured = false;
    bRecoveryCaptured = true;
}

FTransform FGlaiveMotion::Advance(ECombatAttackPhase Phase, double PhaseProgress, const FVector2D& PreviewVector,
    double DirectionYaw, ECombatGestureAmplitude Amplitude, double DeltaSeconds, double GestureLength,
    const UCombatGestureSettings* Tuning)
{
    if (!FMath::IsFinite(DirectionYaw))
    {
        DirectionYaw = 0.0;
    }
    if (!FMath::IsFinite(GestureLength))
    {
        GestureLength = 0.0;
    }
    const double PullbackResponseScale = Tuning ? Tuning->PullbackResponseScale : 0.35;
    const double Alpha = FMath::IsFinite(PhaseProgress) ? FMath::Clamp(PhaseProgress, 0.0, 1.0) : 0.0;
    const double Delta = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.0, DeltaSeconds) : 0.0;

    switch (Phase)
    {
    case ECombatAttackPhase::Windup:
        bReleaseCaptured = false;
        bRecoveryCaptured = false;
        CurrentPose = SmoothPose(CurrentPose, WindupPose(BasePose, PreviewVector, PullbackResponseScale, GestureLength), Delta, 45.0);
        break;
    case ECombatAttackPhase::Release:
        if (!bReleaseCaptured)
        {
            ReleaseStartPose = CurrentPose;
            bReleaseCaptured = true;
        }
        bRecoveryCaptured = false;
        CurrentPose = BlendPose(ReleaseStartPose, ReadyPose(BasePose, DirectionYaw, Amplitude), Alpha);
        break;
    case ECombatAttackPhase::Active:
        bReleaseCaptured = false;
        bRecoveryCaptured = false;
        CurrentPose = BlendPose(ReadyPose(BasePose, DirectionYaw, Amplitude), FollowThroughPose(BasePose, DirectionYaw, Amplitude), Alpha);
        break;
    case ECombatAttackPhase::Recovery:
        bReleaseCaptured = false;
        if (!bRecoveryCaptured)
        {
            RecoveryStartPose = CurrentPose;
            bRecoveryCaptured = true;
        }
        CurrentPose = BlendPose(RecoveryStartPose, MakePose(BasePose, 0.0), Alpha);
        break;
    default:
        bReleaseCaptured = false;
        bRecoveryCaptured = false;
        CurrentPose = SmoothPose(CurrentPose, MakePose(BasePose, 0.0), Delta, 30.0);
        break;
    }
    return CurrentPose;
}
