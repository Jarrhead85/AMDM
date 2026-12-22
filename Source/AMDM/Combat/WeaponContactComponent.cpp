#include "Combat/WeaponContactComponent.h"

#include "AMDM.h"
#include "Combat/CombatStateComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

namespace
{
    constexpr ECollisionChannel WeaponCollisionChannel = ECC_GameTraceChannel1;
    constexpr const TCHAR* TargetTag = TEXT("CombatTarget");
    constexpr const TCHAR* LightFurnitureTag = TEXT("AMDM.Hardness.Light");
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
        PhaseChangedHandle = CombatState->OnPhaseChanged.AddLambda([this](ECombatAttackPhase Phase, ECombatGestureDirection)
        {
            HandlePhaseChanged(Phase);
        });
    }
}

void UWeaponContactComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (CombatState)
    {
        CombatState->OnPhaseChanged.Remove(PhaseChangedHandle);
    }
    Super::EndPlay(EndPlayReason);
}

void UWeaponContactComponent::SetBlade(UStaticMeshComponent* InBlade)
{
    Zones.Reset();
    AddBlade(InBlade);
}

void UWeaponContactComponent::AddBlade(UStaticMeshComponent* InBlade)
{
    if (!InBlade)
    {
        return;
    }
    for (const FContactZone& Zone : Zones)
    {
        if (Zone.Blade.Get() == InBlade)
        {
            return;
        }
    }
    FContactZone& Zone = Zones.AddDefaulted_GetRef();
    Zone.Blade = InBlade;
    Zone.PreviousTransform = InBlade->GetComponentTransform();
    Zone.bHasPreviousSample = false;
}

void UWeaponContactComponent::BeginAttack()
{
    ++CurrentAttackId;
    if (CurrentAttackId == 0)
    {
        ++CurrentAttackId;
    }
    for (FContactZone& Zone : Zones)
    {
        Zone.SweepSteps = 0;
    }
    WindowSweepSteps = 0;
    WindowHits = 0;
    ResetLedger();
    ResetZoneSamples();
}

void UWeaponContactComponent::ResetContacts()
{
    ResetLedger();
    ResetZoneSamples();
}

void UWeaponContactComponent::ResetLedger()
{
    UniqueTargets.Reset();
    UniqueLightContacts.Reset();
    bHasObstacleTransform = false;
    LastObstacleContactTime = 0.0;
}

bool UWeaponContactComponent::HitTarget(AActor* Target) const
{
    return Target && UniqueTargets.Contains(Target);
}

ECombatObstacleHardness UWeaponContactComponent::HardnessOf(const AActor* Actor)
{
    return Actor && Actor->ActorHasTag(LightFurnitureTag)
        ? ECombatObstacleHardness::Light
        : ECombatObstacleHardness::Solid;
}

void UWeaponContactComponent::ResetZoneSamples()
{
    for (FContactZone& Zone : Zones)
    {
        Zone.bHasPreviousSample = false;
    }
}

void UWeaponContactComponent::HandlePhaseChanged(ECombatAttackPhase Phase)
{
    if (Phase == ECombatAttackPhase::Release)
    {
        BeginAttack();
    }
    else if (Phase == ECombatAttackPhase::Active)
    {
        const UStaticMeshComponent* Primary = Zones.Num() > 0 ? Zones[0].Blade.Get() : nullptr;
        UE_LOG(LogAMDMCombat, Log, TEXT("Active window opened: AttackId=%u Zones=%d Blade=%s"), CurrentAttackId,
            Zones.Num(), Primary ? *Primary->GetComponentLocation().ToString() : TEXT("none"));
    }
    else
    {
        if (Phase == ECombatAttackPhase::Recovery)
        {
            UE_LOG(LogAMDMCombat, Log, TEXT("Contact window closed: AttackId=%u SweepSteps=%d Hits=%d Targets=%d Light=%d"),
                CurrentAttackId, WindowSweepSteps, WindowHits, UniqueTargets.Num(), UniqueLightContacts.Num());
        }
        ResetZoneSamples();
    }
}

void UWeaponContactComponent::AppendSegmentHits(const FVector& Start, const FVector& End, const FVector& HalfExtent,
    const FQuat& Rotation, double TimeOffset, double TimeScale, int32 ZoneIndex, TArray<FWeaponHit>& Events) const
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
        AActor* HitActor = Hit.GetActor();
        if (!HitActor || HitActor == Owner)
        {
            continue;
        }
        const bool bIsTarget = HitActor->ActorHasTag(TargetTag);
        // Small decoration answers to neither target nor blocking hit and is skipped here.
        if (!Hit.bBlockingHit && !bIsTarget)
        {
            continue;
        }
        FWeaponHit& Event = Events.AddDefaulted_GetRef();
        Event.Hit = Hit;
        Event.Order = TimeOffset + static_cast<double>(Hit.Time) * TimeScale;
        Event.ZoneIndex = ZoneIndex;
        if (bIsTarget)
        {
            // A tagged target stays a target even if its body blocks the channel.
            Event.bIsTarget = true;
            continue;
        }
        Event.Hardness = HardnessOf(HitActor);
        Event.bStopsSwing = Hit.bBlockingHit && Event.Hardness == ECombatObstacleHardness::Solid;
    }
}

bool UWeaponContactComponent::ProcessEvents(TArray<FWeaponHit>& Events, ECombatContactMode Mode,
    const TArray<FTransform>& PreviousByZone, const TArray<FTransform>& CurrentByZone)
{
    // An obstacle ahead of a target blocks every later contact of the same step,
    // whichever blade either one belongs to.
    Events.Sort([](const FWeaponHit& A, const FWeaponHit& B)
    {
        if (!FMath::IsNearlyEqual(A.Order, B.Order, 1.e-6))
        {
            return A.Order < B.Order;
        }
        if (A.bStopsSwing != B.bStopsSwing)
        {
            return A.bStopsSwing > B.bStopsSwing;
        }
        return A.Hit.GetActor()->GetPathName() < B.Hit.GetActor()->GetPathName();
    });

    for (const FWeaponHit& Event : Events)
    {
        AActor* HitActor = Event.Hit.GetActor();
        if (Event.bIsTarget)
        {
            if (Mode == ECombatContactMode::Full && !UniqueTargets.Contains(HitActor))
            {
                UniqueTargets.Add(HitActor);
                UE_LOG(LogAMDMCombat, Log, TEXT("Contact: AttackId=%u TargetId=%s Zone=%d Time=%.4f"),
                    CurrentAttackId, *HitActor->GetName(), Event.ZoneIndex, Event.Order);
            }
            continue;
        }
        if (!Event.bStopsSwing)
        {
            if (Mode == ECombatContactMode::Full && !UniqueLightContacts.Contains(HitActor))
            {
                UniqueLightContacts.Add(HitActor);
                UE_LOG(LogAMDMCombat, Log, TEXT("Light contact: AttackId=%u Actor=%s Zone=%d Time=%.4f"),
                    CurrentAttackId, *HitActor->GetName(), Event.ZoneIndex, Event.Order);
            }
            continue;
        }

        const FTransform& Previous = PreviousByZone.IsValidIndex(Event.ZoneIndex) ? PreviousByZone[Event.ZoneIndex] : FTransform::Identity;
        const FTransform& Current = CurrentByZone.IsValidIndex(Event.ZoneIndex) ? CurrentByZone[Event.ZoneIndex] : FTransform::Identity;
        const FQuat ContactRotation = FQuat::Slerp(Previous.GetRotation(), Current.GetRotation(), Event.Order).GetNormalized();
        const FVector ContactCenter = FMath::Lerp(Previous.GetLocation(), Current.GetLocation(), Event.Order);
        LastObstacleTransform = FTransform(ContactRotation, ContactCenter, FVector::OneVector);
        LastObstacleContactTime = Event.Order;
        bHasObstacleTransform = true;

        UE_LOG(LogAMDMCombat, Log, TEXT("Obstacle: AttackId=%u Actor=%s Zone=%d Time=%.4f"),
            CurrentAttackId, *HitActor->GetName(), Event.ZoneIndex, Event.Order);
        if (CombatState->Obstacle())
        {
            ResetZoneSamples();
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
    AppendSegmentHits(Start, End, HalfExtent, Rotation, 0.0, 1.0, 0, Events);
    const FTransform SegmentStart(Rotation, Start, FVector::OneVector);
    const TArray<FTransform> PreviousByZone{SegmentStart};
    const TArray<FTransform> CurrentByZone{SegmentStart};
    ProcessEvents(Events, Mode, PreviousByZone, CurrentByZone);
}

void UWeaponContactComponent::ProcessWeaponMotion(float StepSeconds, ECombatContactMode Mode)
{
    if (Mode == ECombatContactMode::None || !CombatState)
    {
        ResetZoneSamples();
        return;
    }

    TArray<FTransform> PreviousByZone;
    TArray<FTransform> CurrentByZone;
    PreviousByZone.Reserve(Zones.Num());
    CurrentByZone.Reserve(Zones.Num());

    TArray<FWeaponHit> Events;
    for (int32 ZoneIndex = 0; ZoneIndex < Zones.Num(); ++ZoneIndex)
    {
        FContactZone& Zone = Zones[ZoneIndex];
        UStaticMeshComponent* Blade = Zone.Blade.Get();
        if (!Blade || !Blade->GetStaticMesh())
        {
            Zone.bHasPreviousSample = false;
            PreviousByZone.Add(FTransform::Identity);
            CurrentByZone.Add(FTransform::Identity);
            continue;
        }

        const FTransform Current = Blade->GetComponentTransform();
        if (Zone.SweepSteps < 3)
        {
            UE_LOG(LogAMDMCombat, Log, TEXT("Sweep sample: AttackId=%u Zone=%d Current=%s Previous=%s"),
                CurrentAttackId, ZoneIndex, *Current.GetLocation().ToString(), *Zone.PreviousTransform.GetLocation().ToString());
        }
        PreviousByZone.Add(Zone.PreviousTransform);
        CurrentByZone.Add(Current);
        if (!Zone.bHasPreviousSample)
        {
            Zone.PreviousTransform = Current;
            Zone.bHasPreviousSample = true;
            continue;
        }

        const FVector MeshBounds = Blade->GetStaticMesh()->GetBounds().BoxExtent;
        const FVector HalfExtent = MeshBounds * Blade->GetComponentScale();
        const FVector ContactPoints[] =
        {
            FVector::ZeroVector,
            FVector(0.0, 0.0, MeshBounds.Z),
            FVector(0.0, 0.0, -MeshBounds.Z)
        };
        double MaxPointDistance = 0.0;
        for (const FVector& Point : ContactPoints)
        {
            MaxPointDistance = FMath::Max(MaxPointDistance,
                FVector::Distance(Zone.PreviousTransform.TransformPosition(Point), Current.TransformPosition(Point)));
        }
        const double AngularDegrees = FMath::RadiansToDegrees(
            Zone.PreviousTransform.GetRotation().AngularDistance(Current.GetRotation()));
        const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Max(MaxPointDistance / 5.0, AngularDegrees / 5.0)));

        const int32 ZoneEventStart = Events.Num();
        for (int32 Step = 1; Step <= Steps; ++Step)
        {
            const float Alpha0 = static_cast<float>(Step - 1) / Steps;
            const float Alpha1 = static_cast<float>(Step) / Steps;
            const FQuat Rotation = FQuat::Slerp(Zone.PreviousTransform.GetRotation(), Current.GetRotation(), Alpha1).GetNormalized();
            const FVector Center = FMath::Lerp(Zone.PreviousTransform.GetLocation(), Current.GetLocation(), Alpha1);
            const FVector Start = FMath::Lerp(Zone.PreviousTransform.GetLocation(), Current.GetLocation(), Alpha0);
            AppendSegmentHits(Start, Center, HalfExtent, Rotation, static_cast<double>(Step - 1) / Steps, 1.0 / Steps, ZoneIndex, Events);
        }
        Zone.SweepSteps += Steps;
        WindowSweepSteps += Steps;
        WindowHits += Events.Num() - ZoneEventStart;
    }

    if (ProcessEvents(Events, Mode, PreviousByZone, CurrentByZone))
    {
        return;
    }
    for (FContactZone& Zone : Zones)
    {
        if (UStaticMeshComponent* Blade = Zone.Blade.Get())
        {
            Zone.PreviousTransform = Blade->GetComponentTransform();
            Zone.bHasPreviousSample = true;
        }
    }
}
