#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Input/CombatInputComponent.h"
#include "amdm/CombatCore.hpp"
#include "CombatStateComponent.generated.h"

UENUM()
enum class ECombatAttackPhase : uint8
{
    Idle,
    Windup,
    Release,
    Active,
    Recovery
};

UENUM()
enum class ECombatAttackPhaseReason : uint8
{
    None,
    TimeElapsed,
    Obstacle,
    Cancelled
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FCombatPhaseChanged, ECombatAttackPhase, ECombatGestureDirection);
DECLARE_MULTICAST_DELEGATE_OneParam(FCombatSimulationStep, float);
DECLARE_MULTICAST_DELEGATE_TwoParams(FCombatPhaseSegmentComplete, ECombatAttackPhase, double);

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UCombatStateComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCombatStateComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    void AdvanceTime(float DeltaTime);

    bool BeginAttack();
    bool CommitAttack(ECombatGestureDirection Direction, ECombatGestureAmplitude Amplitude = ECombatGestureAmplitude::Short);
    bool CorrectAttack(double DeltaYawDegrees);
    bool Obstacle();
    bool CancelAttack();
    void InterruptPreparation();

    ECombatAttackPhase Phase() const { return ToUE(Machine.Phase()); }
    ECombatGestureDirection Direction() const { return CommittedDirection; }
    ECombatGestureAmplitude Amplitude() const { return CommittedAmplitude; }
    double TrajectoryYaw() const { return TrajectoryYawDegrees; }
    double PhaseProgress() const { return Machine.PhaseProgress(); }
    double PhaseDuration() const;
    double PhaseRemainingSeconds() const;
    ECombatAttackPhaseReason CompletionReason() const { return LastCompletionReason; }
    bool CanApplyDamage() const { return Machine.Phase() == amdm::AttackPhase::Active; }
    FCombatPhaseChanged OnPhaseChanged;
    FCombatSimulationStep OnSimulationStep;
    FCombatPhaseSegmentComplete OnPhaseSegmentComplete;

private:
    static ECombatAttackPhase ToUE(amdm::AttackPhase Phase);
    void BroadcastPhase();

    amdm::AttackMachine Machine;
    ECombatGestureDirection CommittedDirection = ECombatGestureDirection::None;
    ECombatGestureAmplitude CommittedAmplitude = ECombatGestureAmplitude::None;
    ECombatAttackPhaseReason LastCompletionReason = ECombatAttackPhaseReason::None;
    double TrajectoryYawDegrees = 0.0;
    double CommittedYawDegrees = 0.0;
};
