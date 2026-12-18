#include "Combat/WeaponContactComponent.h"

#include "AMDM.h"
#include "Combat/CombatStateComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

namespace
{
    constexpr ECollisionChannel WeaponCollisionChannel = ECC_GameTraceChannel1;
}

UWeaponContactComponent::UWeaponContactComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UWeaponContactComponent::BeginPlay()
{
    Super::BeginPlay();
    CombatState = GetOwner() ? GetOwner()->FindComponentByClass<UCombatStateComponent>() : nullptr;
    if (CombatState)
    {
        CombatState->OnPhaseChanged.AddLambda([this](ECombatAttackPhase Phase, ECombatGestureDirection)
        {
            HandlePhaseChanged(Phase);
        });
    }
}

void UWeaponContactComponent::SetBlade(UStaticMeshComponent* InBlade)
{
    Blade = InBlade;
}

void UWeaponContactComponent::BeginAttack()
{
    ++CurrentAttackId;
    if (CurrentAttackId == 0)
    {
        ++CurrentAttackId;
    }
    UniqueTargets.Reset();
    WindowSweepSteps = 0;
    WindowHits = 0;
    bHasPreviousSample = false;
}

void UWeaponContactComponent::ResetContacts()
{
    UniqueTargets.Reset();
    bHasPreviousSample = false;
}

bool UWeaponContactComponent::HitTarget(AActor* Target) const
{
    return Target && UniqueTargets.Contains(Target);
}

void UWeaponContactComponent::HandlePhaseChanged(ECombatAttackPhase Phase)
{
    if (Phase == ECombatAttackPhase::Release)
    {
        BeginAttack();
    }
    else if (Phase == ECombatAttackPhase::Active)
    {
        UE_LOG(LogAMDMCombat, Log, TEXT("Active window opened: AttackId=%u Blade=%s"), CurrentAttackId,
            Blade ? *Blade->GetComponentLocation().ToString() : TEXT("none"));
    }
    else
    {
        if (Phase == ECombatAttackPhase::Recovery)
        {
            UE_LOG(LogAMDMCombat, Log, TEXT("Contact window closed: AttackId=%u SweepSteps=%d Hits=%d Targets=%d"),
                CurrentAttackId, WindowSweepSteps, WindowHits, UniqueTargets.Num());
        }
        bHasPreviousSample = false;
    }
}

void UWeaponContactComponent::AppendSegmentHits(const FVector& Start, const FVector& End, const FVector& HalfExtent,
    const FQuat& Rotation, double TimeOffset, double TimeScale, TArray<FWeaponHit>& Events) const
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    if (!World || !Owner || HalfExtent.GetMin() <= 0.0)
    {
        return;
    }

    TArray<FHitResult> Hits;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(AMDMWeaponSweep), false, Owner);
    FCollisionResponseParams ResponseParams;
    World->SweepMultiByChannel(Hits, Start, End, Rotation, WeaponCollisionChannel,
        FCollisionShape::MakeBox(HalfExtent), Params, ResponseParams);
    for (const FHitResult& Hit : Hits)
    {
        if (!Hit.bBlockingHit || !Hit.GetActor() || Hit.GetActor() == Owner)
        {
            continue;
        }
        FWeaponHit& Event = Events.AddDefaulted_GetRef();
        Event.Hit = Hit;
        Event.Order = TimeOffset + static_cast<double>(Hit.Time) * TimeScale;
    }
}

bool UWeaponContactComponent::ProcessEvents(TArray<FWeaponHit>& Events, ECombatContactMode Mode)
{
    Events.Sort([](const FWeaponHit& A, const FWeaponHit& B) { return A.Order < B.Order; });
    for (const FWeaponHit& Event : Events)
    {
        AActor* HitActor = Event.Hit.GetActor();
        if (HitActor->ActorHasTag(TEXT("CombatTarget")))
        {
            if (Mode == ECombatContactMode::Full && !UniqueTargets.Contains(HitActor))
            {
                UniqueTargets.Add(HitActor);
                UE_LOG(LogAMDMCombat, Log, TEXT("Contact: AttackId=%u TargetId=%s Time=%.4f"),
                    CurrentAttackId, *HitActor->GetName(), Event.Hit.Time);
            }
            continue;
        }

        UE_LOG(LogAMDMCombat, Log, TEXT("Obstacle: AttackId=%u Actor=%s Time=%.4f"),
            CurrentAttackId, *HitActor->GetName(), Event.Hit.Time);
        if (CombatState->Obstacle())
        {
            bHasPreviousSample = false;
            return true;
        }
    }
    return false;
}

void UWeaponContactComponent::TraceSegment(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation)
{
    if (!CombatState)
    {
        return;
    }
    const ECombatContactMode Mode = CombatState->CanApplyDamage()
        ? ECombatContactMode::Full
        : (CombatState->Phase() == ECombatAttackPhase::Release ? ECombatContactMode::ObstacleOnly : ECombatContactMode::None);
    if (Mode == ECombatContactMode::None)
    {
        return;
    }
    TArray<FWeaponHit> Events;
    AppendSegmentHits(Start, End, HalfExtent, Rotation, 0.0, 1.0, Events);
    ProcessEvents(Events, Mode);
}

void UWeaponContactComponent::ProcessWeaponMotion(float StepSeconds, ECombatContactMode Mode)
{
    if (Mode == ECombatContactMode::None || !Blade || !CombatState)
    {
        bHasPreviousSample = false;
        return;
    }
    if (!Blade->GetStaticMesh())
    {
        bHasPreviousSample = false;
        return;
    }

    const FTransform Current = Blade->GetComponentTransform();
    if (WindowSweepSteps < 3)
    {
        UE_LOG(LogAMDMCombat, Log, TEXT("Sweep sample: AttackId=%u Current=%s Previous=%s"),
            CurrentAttackId, *Current.GetLocation().ToString(), *PreviousBladeTransform.GetLocation().ToString());
    }
    if (!bHasPreviousSample)
    {
        PreviousBladeTransform = Current;
        bHasPreviousSample = true;
        return;
    }

    const FVector HalfExtent = Blade->GetStaticMesh()->GetBounds().BoxExtent * Blade->GetComponentScale();
    const FVector ContactPoints[] =
    {
        FVector::ZeroVector,
        FVector(0.0, 0.0, HalfExtent.Z),
        FVector(0.0, 0.0, -HalfExtent.Z)
    };
    double MaxPointDistance = 0.0;
    for (const FVector& Point : ContactPoints)
    {
        MaxPointDistance = FMath::Max(MaxPointDistance,
            FVector::Distance(PreviousBladeTransform.TransformPosition(Point), Current.TransformPosition(Point)));
    }
    const double AngularDegrees = FMath::RadiansToDegrees(
        PreviousBladeTransform.GetRotation().AngularDistance(Current.GetRotation()));
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Max(MaxPointDistance / 5.0, AngularDegrees / 5.0)));

    TArray<FWeaponHit> Events;
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        const float Alpha0 = static_cast<float>(Step - 1) / Steps;
        const float Alpha1 = static_cast<float>(Step) / Steps;
        const FQuat Rotation = FQuat::Slerp(PreviousBladeTransform.GetRotation(), Current.GetRotation(), Alpha1).GetNormalized();
        const FVector Center = FMath::Lerp(PreviousBladeTransform.GetLocation(), Current.GetLocation(), Alpha1);
        const FTransform Sample(Rotation, Center, Current.GetScale3D());
        for (const FVector& Point : ContactPoints)
        {
            const FVector Start = FTransform(
                FQuat::Slerp(PreviousBladeTransform.GetRotation(), Current.GetRotation(), Alpha0).GetNormalized(),
                FMath::Lerp(PreviousBladeTransform.GetLocation(), Current.GetLocation(), Alpha0),
                Current.GetScale3D()).TransformPosition(Point);
            const FVector End = Sample.TransformPosition(Point);
            AppendSegmentHits(Start, End, HalfExtent, Rotation, static_cast<double>(Step - 1) / Steps,
                1.0 / Steps, Events);
        }
    }

    WindowSweepSteps += Steps;
    WindowHits += Events.Num();
    if (ProcessEvents(Events, Mode))
    {
        return;
    }
    PreviousBladeTransform = Current;
    bHasPreviousSample = true;
}
