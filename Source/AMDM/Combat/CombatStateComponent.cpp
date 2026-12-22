#include "Combat/CombatStateComponent.h"

#include "AMDM.h"

namespace
{
    amdm::AttackTiming TimingForAmplitude(ECombatGestureAmplitude Amplitude)
    {
        switch (Amplitude)
        {
        case ECombatGestureAmplitude::Short: return {0.10, 0.12, 0.22};
        case ECombatGestureAmplitude::Medium: return {0.12, 0.18, 0.30};
        case ECombatGestureAmplitude::Long: return {0.15, 0.24, 0.40};
        default: return {0.10, 0.12, 0.22};
        }
    }
}

UCombatStateComponent::UCombatStateComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UCombatStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    AdvanceTime(DeltaTime);
}

void UCombatStateComponent::AdvanceTime(float DeltaTime)
{
    if (!FMath::IsFinite(DeltaTime) || DeltaTime <= 0.0f)
    {
        return;
    }

    float Remaining = DeltaTime;
    constexpr float MaxStep = 1.0f / 120.0f;
    constexpr float MinStep = 1.e-6f;
    while (Remaining > MinStep)
    {
        const ECombatAttackPhase CurrentPhase = Phase();
        const double PhaseRemaining = PhaseRemainingSeconds();
        const float StepLimit = FMath::Min(Remaining, MaxStep);
        const bool bPhaseEndsInsideStep = PhaseRemaining > 0.0 &&
            PhaseRemaining <= static_cast<double>(StepLimit) + 1.e-6;
        const float Step = bPhaseEndsInsideStep
            ? FMath::Clamp(static_cast<float>(PhaseRemaining), MinStep, StepLimit)
            : StepLimit;

        if (bPhaseEndsInsideStep &&
            (CurrentPhase == ECombatAttackPhase::Release || CurrentPhase == ECombatAttackPhase::Active))
        {
            OnPhaseSegmentComplete.Broadcast(CurrentPhase, 1.0);
        }

        Remaining = FMath::Max(0.0f, Remaining - Step);
        Machine.Advance(Step, [this](amdm::AttackPhase)
        {
            LastCompletionReason = ECombatAttackPhaseReason::TimeElapsed;
            BroadcastPhase();
        });
        OnSimulationStep.Broadcast(Step);
    }
}

bool UCombatStateComponent::BeginAttack()
{
    if (!Machine.Begin())
    {
        return false;
    }
    LastCompletionReason = ECombatAttackPhaseReason::None;
    CommittedDirection = ECombatGestureDirection::None;
    CommittedAmplitude = ECombatGestureAmplitude::None;
    TrajectoryYawDegrees = 0.0;
    CommittedYawDegrees = 0.0;
    BroadcastPhase();
    return true;
}

bool UCombatStateComponent::CommitAttack(ECombatGestureDirection Direction, ECombatGestureAmplitude Amplitude)
{
    if (Direction == ECombatGestureDirection::None || Amplitude == ECombatGestureAmplitude::None ||
        !Machine.Commit(TimingForAmplitude(Amplitude)))
    {
        return false;
    }
    LastCompletionReason = ECombatAttackPhaseReason::None;
    CommittedDirection = Direction;
    CommittedAmplitude = Amplitude;
    CommittedYawDegrees = (static_cast<int32>(Direction) - 1) * 45.0;
    TrajectoryYawDegrees = CommittedYawDegrees;
    BroadcastPhase();
    return true;
}

bool UCombatStateComponent::CorrectAttack(double DeltaYawDegrees)
{
    if (Phase() != ECombatAttackPhase::Release || !FMath::IsFinite(DeltaYawDegrees))
    {
        return false;
    }
    TrajectoryYawDegrees = FMath::Clamp(TrajectoryYawDegrees + DeltaYawDegrees,
        CommittedYawDegrees - 15.0, CommittedYawDegrees + 15.0);
    return true;
}

bool UCombatStateComponent::Obstacle()
{
    if (!Machine.Obstacle())
    {
        return false;
    }
    LastCompletionReason = ECombatAttackPhaseReason::Obstacle;
    BroadcastPhase();
    return true;
}

bool UCombatStateComponent::CancelAttack()
{
    if (!Machine.Cancel())
    {
        return false;
    }
    LastCompletionReason = ECombatAttackPhaseReason::Cancelled;
    CommittedDirection = ECombatGestureDirection::None;
    CommittedAmplitude = ECombatGestureAmplitude::None;
    BroadcastPhase();
    return true;
}

void UCombatStateComponent::InterruptPreparation()
{
    CancelAttack();
}

double UCombatStateComponent::PhaseDuration() const
{
    const amdm::AttackTiming Timing = TimingForAmplitude(CommittedAmplitude);
    switch (Machine.Phase())
    {
    case amdm::AttackPhase::Release: return Timing.release;
    case amdm::AttackPhase::Active: return Timing.active;
    case amdm::AttackPhase::Recovery: return Timing.recovery;
    default: return 0.0;
    }
}

double UCombatStateComponent::PhaseRemainingSeconds() const
{
    const double Duration = PhaseDuration();
    if (Duration <= 0.0)
    {
        return 0.0;
    }
    return FMath::Max(0.0, (1.0 - PhaseProgress()) * Duration);
}

ECombatAttackPhase UCombatStateComponent::ToUE(amdm::AttackPhase Phase)
{
    switch (Phase)
    {
    case amdm::AttackPhase::Windup: return ECombatAttackPhase::Windup;
    case amdm::AttackPhase::Release: return ECombatAttackPhase::Release;
    case amdm::AttackPhase::Active: return ECombatAttackPhase::Active;
    case amdm::AttackPhase::Recovery: return ECombatAttackPhase::Recovery;
    default: return ECombatAttackPhase::Idle;
    }
}

void UCombatStateComponent::BroadcastPhase()
{
    const ECombatAttackPhase CurrentPhase = Phase();
    OnPhaseChanged.Broadcast(CurrentPhase, CommittedDirection);
    UE_LOG(LogAMDMCombat, Log, TEXT("Attack phase: %d, direction: %d"),
        static_cast<int32>(CurrentPhase), static_cast<int32>(CommittedDirection));
}
