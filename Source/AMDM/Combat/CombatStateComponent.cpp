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
    while (Remaining > 0.0f)
    {
        const float Step = FMath::Min(Remaining, MaxStep);
        Remaining -= Step;
        Machine.Advance(Step, [this](amdm::AttackPhase)
        {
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
    BroadcastPhase();
    return true;
}

bool UCombatStateComponent::CancelAttack()
{
    if (!Machine.Cancel())
    {
        return false;
    }
    CommittedDirection = ECombatGestureDirection::None;
    CommittedAmplitude = ECombatGestureAmplitude::None;
    BroadcastPhase();
    return true;
}

void UCombatStateComponent::InterruptPreparation()
{
    CancelAttack();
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
