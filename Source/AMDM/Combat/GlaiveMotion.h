#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatStateComponent.h"

class AMDM_API FGlaiveMotion
{
public:
    FGlaiveMotion();

    static FVector BaseGripLocation();
    static FRotator BaseGripRotation();

    void Reset(const FTransform& CurrentPose);
    FTransform Advance(ECombatAttackPhase Phase, double PhaseProgress, double DirectionYaw,
        ECombatGestureAmplitude Amplitude, double DeltaSeconds, double GestureLength = 0.0);

private:
    FTransform CurrentPose;
    FTransform ReleaseStartPose;
    FTransform RecoveryStartPose;
    bool bReleaseCaptured = false;
    bool bRecoveryCaptured = false;
};
