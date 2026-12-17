#include "Combat/GlaiveMotion.h"

namespace
{
    FTransform MakePose(double Yaw)
    {
        const double Radians = FMath::DegreesToRadians(Yaw);
        const double Pitch = 55.0 + 50.0 * FMath::Sin(Radians);
        const double ActorYaw = 45.0 * FMath::Cos(Radians);
        return FTransform(FRotator(Pitch, ActorYaw, 0.0));
    }

    FTransform WindupPose(double Yaw, double GestureLength)
    {
        const double Pullback = 25.0 * FMath::Clamp(GestureLength / 0.45, 0.0, 1.0);
        return MakePose(Yaw - Pullback);
    }

    FTransform AttackPose(double Yaw, double Swing)
    {
        const double Radians = FMath::DegreesToRadians(Yaw);
        const double Horizontal = FMath::Cos(Radians);
        const double Vertical = FMath::Sin(Radians);
        const double Pitch = 55.0 + (50.0 + Swing) * Vertical;
        const double ActorYaw = (45.0 + Swing) * Horizontal;
        return FTransform(FRotator(Pitch, ActorYaw, 0.0));
    }

    FTransform ReadyPose(double Yaw, ECombatGestureAmplitude)
    {
        return AttackPose(Yaw, -65.0);
    }

    FTransform FollowThroughPose(double Yaw, ECombatGestureAmplitude)
    {
        return AttackPose(Yaw, 65.0);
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
