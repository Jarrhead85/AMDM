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
    FTransform MakePose(double Yaw)
    {
        const double Radians = FMath::DegreesToRadians(Yaw);
        const double Pitch = 55.0 + 50.0 * FMath::Sin(Radians);
        const double ActorYaw = 45.0 * FMath::Cos(Radians);
        return FTransform(FRotator(Pitch, ActorYaw, 0.0), FGlaiveMotion::BaseGripLocation());
    }

    FTransform WindupPose(double Yaw, double GestureLength)
    {
        const double Pullback = 45.0 * (1.0 - FMath::Exp(-GestureLength / 0.35));
        FTransform Pose = MakePose(Yaw - Pullback);
        const double Radians = FMath::DegreesToRadians(Yaw);
        Pose.SetLocation(FGlaiveMotion::BaseGripLocation() - FVector(0.08 * Pullback * FMath::Cos(Radians),
            0.08 * Pullback * FMath::Sin(Radians), 0.0));
        return Pose;
    }

    FTransform AttackPose(double Yaw, double Swing)
    {
        const double Radians = FMath::DegreesToRadians(Yaw);
        const double Horizontal = FMath::Cos(Radians);
        const double Vertical = FMath::Sin(Radians);
        const double Pitch = 55.0 + (50.0 + Swing) * Vertical;
        const double ActorYaw = (45.0 + Swing) * Horizontal;
        const FVector GripOffset(0.08 * Swing * Horizontal, 0.08 * Swing * Vertical, 0.0);
        return FTransform(FRotator(Pitch, ActorYaw, 0.0), FGlaiveMotion::BaseGripLocation() + GripOffset);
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

    FTransform ReadyPose(double Yaw, ECombatGestureAmplitude Amplitude)
    {
        return AttackPose(Yaw, -SwingHalfArc(Amplitude));
    }

    FTransform FollowThroughPose(double Yaw, ECombatGestureAmplitude Amplitude)
    {
        return AttackPose(Yaw, SwingHalfArc(Amplitude));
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
    CurrentPose = InCurrentPose;
    ReleaseStartPose = InCurrentPose;
    RecoveryStartPose = InCurrentPose;
    bReleaseCaptured = false;
    bRecoveryCaptured = false;
}

FTransform FGlaiveMotion::Advance(ECombatAttackPhase Phase, double PhaseProgress, double DirectionYaw,
    ECombatGestureAmplitude Amplitude, double DeltaSeconds, double GestureLength)
{
    if (!FMath::IsFinite(DirectionYaw))
    {
        DirectionYaw = 0.0;
    }
    if (!FMath::IsFinite(GestureLength))
    {
        GestureLength = 0.0;
    }
    const double Alpha = FMath::IsFinite(PhaseProgress) ? FMath::Clamp(PhaseProgress, 0.0, 1.0) : 0.0;
    const double Delta = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.0, DeltaSeconds) : 0.0;

    switch (Phase)
    {
    case ECombatAttackPhase::Windup:
        bReleaseCaptured = false;
        bRecoveryCaptured = false;
        CurrentPose = SmoothPose(CurrentPose, WindupPose(DirectionYaw, GestureLength), Delta, 30.0);
        break;
    case ECombatAttackPhase::Release:
        if (!bReleaseCaptured)
        {
            ReleaseStartPose = CurrentPose;
            bReleaseCaptured = true;
        }
        bRecoveryCaptured = false;
        CurrentPose = BlendPose(ReleaseStartPose, ReadyPose(DirectionYaw, Amplitude), Alpha);
        break;
    case ECombatAttackPhase::Active:
        bReleaseCaptured = false;
        bRecoveryCaptured = false;
        CurrentPose = BlendPose(ReadyPose(DirectionYaw, Amplitude), FollowThroughPose(DirectionYaw, Amplitude), Alpha);
        break;
    case ECombatAttackPhase::Recovery:
        bReleaseCaptured = false;
        if (!bRecoveryCaptured)
        {
            RecoveryStartPose = CurrentPose;
            bRecoveryCaptured = true;
        }
        CurrentPose = BlendPose(RecoveryStartPose, MakePose(0.0), Alpha);
        break;
    default:
        bReleaseCaptured = false;
        bRecoveryCaptured = false;
        CurrentPose = SmoothPose(CurrentPose, MakePose(0.0), Delta, 18.0);
        break;
    }
    return CurrentPose;
}
