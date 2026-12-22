#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/GestureSettings.h"

class AMDM_API FGlaiveMotion
{
public:
    FGlaiveMotion();

    static FVector BaseGripLocation();
    static FRotator BaseGripRotation();

    void Reset(const FTransform& CurrentPose);
    void SetContactPose(const FTransform& Pose);
    const FTransform& GetRecoveryStartPose() const { return RecoveryStartPose; }
    FTransform Advance(ECombatAttackPhase Phase, double PhaseProgress, const FVector2D& PreviewVector,
        double DirectionYaw, ECombatGestureAmplitude Amplitude, double DeltaSeconds, double GestureLength = 0.0,
        const UCombatGestureSettings* Tuning = nullptr);
    FTransform Advance(ECombatAttackPhase Phase, double PhaseProgress, double DirectionYaw,
        ECombatGestureAmplitude Amplitude, double DeltaSeconds, double GestureLength = 0.0)
    {
        const double Radians = FMath::DegreesToRadians(DirectionYaw);
        return Advance(Phase, PhaseProgress, FVector2D(FMath::Cos(Radians), FMath::Sin(Radians)),
            DirectionYaw, Amplitude, DeltaSeconds, GestureLength, nullptr);
    }

private:
    FTransform BasePose;
    FTransform CurrentPose;
    FTransform ReleaseStartPose;
    FTransform RecoveryStartPose;
    bool bReleaseCaptured = false;
    bool bRecoveryCaptured = false;
};
