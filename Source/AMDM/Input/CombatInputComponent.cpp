#include "Input/CombatInputComponent.h"

#include "AMDM.h"
#include "Engine/Engine.h"

namespace
{
    int32 ContextPriority(ECombatInputContext Context)
    {
        switch (Context)
        {
        case ECombatInputContext::Menu: return 4;
        case ECombatInputContext::Magic: return 3;
        case ECombatInputContext::Guard:
        case ECombatInputContext::Attack: return 2;
        default: return 1;
        }
    }

    amdm::InputContext ToCore(ECombatInputContext Context)
    {
        switch (Context)
        {
        case ECombatInputContext::Attack: return amdm::InputContext::Attack;
        case ECombatInputContext::Guard: return amdm::InputContext::Guard;
        case ECombatInputContext::Magic: return amdm::InputContext::Magic;
        case ECombatInputContext::Menu: return amdm::InputContext::Menu;
        default: return amdm::InputContext::Camera;
        }
    }

    ECombatInputContext FromCore(amdm::InputContext Context)
    {
        switch (Context)
        {
        case amdm::InputContext::Attack: return ECombatInputContext::Attack;
        case amdm::InputContext::Guard: return ECombatInputContext::Guard;
        case amdm::InputContext::Magic: return ECombatInputContext::Magic;
        case amdm::InputContext::Menu: return ECombatInputContext::Menu;
        default: return ECombatInputContext::Camera;
        }
    }
}

UCombatInputComponent::UCombatInputComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    Settings.sectors = 8;
}

void UCombatInputComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (GEngine && GetOwner() && GetOwner()->GetWorld() && GetOwner()->GetWorld()->IsGameWorld())
    {
        const FString Direction = LastCommittedDirection == ECombatGestureDirection::None
            ? TEXT("None")
            : *StaticEnum<ECombatGestureDirection>()->GetNameStringByValue(static_cast<int64>(LastCommittedDirection));
        const FVector2D Displacement = GestureDisplacement();
        GEngine->AddOnScreenDebugMessage(1001, 0.0f, FColor::Cyan,
            FString::Printf(TEXT("GCS P2 | %s | Dir: %s | Gesture: %.3f, %.3f (%.3f) | Mouse: %.1f, %.1f | Commits: %d"),
                *DebugPhase, *Direction, Displacement.X, Displacement.Y, Displacement.Length(), LastDelta.X, LastDelta.Y, CommitCounter));
    }
}

bool UCombatInputComponent::RequestContexts(const TArray<ECombatInputContext>& Requests)
{
    if (Requests.Contains(ECombatInputContext::Menu))
    {
        OpenMenu();
        return true;
    }
    if (Arbiter.Owner() != amdm::InputContext::Camera)
    {
        return false;
    }

    TArray<ECombatInputContext> Sorted = Requests;
    Sorted.StableSort([](ECombatInputContext A, ECombatInputContext B)
    {
        return ContextPriority(A) > ContextPriority(B);
    });
    for (ECombatInputContext Context : Sorted)
    {
        if (Context == ECombatInputContext::Camera || Context == ECombatInputContext::Menu)
        {
            continue;
        }
        if (Arbiter.Acquire(ToCore(Context)))
        {
            if (Context == ECombatInputContext::Attack)
            {
                bPreparing = true;
                ResetGesture();
                DebugPhase = TEXT("Windup");
            }
            return true;
        }
    }
    return false;
}

bool UCombatInputComponent::ReleaseContext(ECombatInputContext Context)
{
    if (Context == ECombatInputContext::Attack)
    {
        ResetGesture();
        bPreparing = false;
        if (DebugPhase != TEXT("Committed(P0)"))
        {
            DebugPhase = TEXT("Idle");
        }
    }
    return Arbiter.Release(ToCore(Context));
}

bool UCombatInputComponent::BeginAttack()
{
    return RequestContexts({ECombatInputContext::Attack});
}

bool UCombatInputComponent::AddGestureDelta(FVector2D Delta)
{
    LastDelta = Delta;
    if (!bPreparing || Owner() != ECombatInputContext::Attack ||
        !FMath::IsFinite(Delta.X) || !FMath::IsFinite(Delta.Y))
    {
        return false;
    }
    return Gesture.Add({Delta.X, Delta.Y});
}

bool UCombatInputComponent::ReleaseAttack()
{
    if (!bPreparing || Owner() != ECombatInputContext::Attack)
    {
        return false;
    }

    const auto ResolvedGesture = Gesture.Resolve(Settings);
    LastCommittedDirection = ECombatGestureDirection::None;
    LastCommittedAmplitude = ECombatGestureAmplitude::None;
    bool bCommitted = false;
    if (ResolvedGesture)
    {
        LastCommittedDirection = static_cast<ECombatGestureDirection>(static_cast<uint8>(ResolvedGesture->direction) + 1);
        bCommitted = LastCommittedDirection != ECombatGestureDirection::None;
        switch (ResolvedGesture->amplitude)
        {
        case amdm::Amplitude::Short: LastCommittedAmplitude = ECombatGestureAmplitude::Short; break;
        case amdm::Amplitude::Medium: LastCommittedAmplitude = ECombatGestureAmplitude::Medium; break;
        case amdm::Amplitude::Long: LastCommittedAmplitude = ECombatGestureAmplitude::Long; break;
        }
    }

    bPreparing = false;
    ResetGesture();
    if (bCommitted)
    {
        ++CommitCounter;
        DebugPhase = TEXT("Release");
        UE_LOG(LogAMDMCombat, Log, TEXT("Gesture committed: %s, amplitude: %s"),
            *StaticEnum<ECombatGestureDirection>()->GetNameStringByValue(static_cast<int64>(LastCommittedDirection)),
            *StaticEnum<ECombatGestureAmplitude>()->GetNameStringByValue(static_cast<int64>(LastCommittedAmplitude)));
    }
    else
    {
        DebugPhase = TEXT("Idle");
        UE_LOG(LogAMDMCombat, Verbose, TEXT("Gesture release rejected"));
        ReleaseContext(ECombatInputContext::Attack);
    }
    return bCommitted;
}

void UCombatInputComponent::CancelPreparation()
{
    if (bPreparing)
    {
        UE_LOG(LogAMDMCombat, Verbose, TEXT("Gesture preparation cancelled"));
    }
    ResetGesture();
    bPreparing = false;
    DebugPhase = TEXT("Idle");
    if (Owner() == ECombatInputContext::Attack)
    {
        Arbiter.Release(amdm::InputContext::Attack);
    }
}

void UCombatInputComponent::OpenMenu()
{
    CancelPreparation();
    Arbiter.Acquire(amdm::InputContext::Menu);
    bMenuOpen = true;
    DebugPhase = TEXT("Menu");
}

void UCombatInputComponent::CloseMenu()
{
    ResetGesture();
    bPreparing = false;
    Arbiter.Release(amdm::InputContext::Menu);
    bMenuOpen = false;
    DebugPhase = TEXT("Idle");
}

void UCombatInputComponent::HandleFocusLoss()
{
    if (!bMenuOpen)
    {
        CancelPreparation();
        Arbiter.LoseFocus();
    }
    ResetGesture();
}

ECombatInputContext UCombatInputComponent::Owner() const
{
    return FromCore(Arbiter.Owner());
}

bool UCombatInputComponent::IsCameraInputAllowed() const
{
    return !bMenuOpen && Owner() == ECombatInputContext::Camera;
}

void UCombatInputComponent::ResetGesture()
{
    Gesture.Reset();
}
