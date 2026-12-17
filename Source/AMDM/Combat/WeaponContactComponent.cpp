#include "Combat/WeaponContactComponent.h"

#include "AMDM.h"
#include "Combat/CombatStateComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

UWeaponContactComponent::UWeaponContactComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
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
    else if (Phase != ECombatAttackPhase::Active)
    {
        bHasPreviousSample = false;
    }
}

void UWeaponContactComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!Blade || !CombatState || !CombatState->CanApplyDamage())
    {
        bHasPreviousSample = false;
        return;
    }

    const FVector Center = Blade->GetComponentLocation();
    const FQuat Rotation = Blade->GetComponentQuat();
    if (!bHasPreviousSample)
    {
        PreviousCenter = Center;
        PreviousRotation = Rotation;
        bHasPreviousSample = true;
    }

    const double Distance = FVector::Distance(PreviousCenter, Center);
    const int32 Steps = FMath::Clamp(FMath::CeilToInt(Distance / 10.0), 1, 64);
    if (!Blade->GetStaticMesh())
    {
        return;
    }
    const FVector HalfExtent = Blade->GetStaticMesh()->GetBounds().BoxExtent * Blade->GetComponentScale();
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        const float Alpha = static_cast<float>(Step) / Steps;
        const FVector Start = FMath::Lerp(PreviousCenter, Center, static_cast<float>(Step - 1) / Steps);
        const FVector End = FMath::Lerp(PreviousCenter, Center, Alpha);
        const FQuat SampleRotation = FQuat::Slerp(PreviousRotation, Rotation, Alpha);
        TraceSegment(Start, End, HalfExtent, SampleRotation);
        if (!CombatState->CanApplyDamage())
        {
            break;
        }
    }
    PreviousCenter = Center;
    PreviousRotation = Rotation;
}

void UWeaponContactComponent::TraceSegment(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation)
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    if (!World || !Owner || !CombatState || !CombatState->CanApplyDamage() || HalfExtent.GetMin() <= 0.0)
    {
        return;
    }

    TArray<FHitResult> Hits;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(AMDMWeaponSweep), false, Owner);
    FCollisionResponseParams ResponseParams;
    World->SweepMultiByChannel(Hits, Start, End, Rotation, ECC_Visibility,
        FCollisionShape::MakeBox(HalfExtent), Params, ResponseParams);
    Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });

    for (const FHitResult& Hit : Hits)
    {
        AActor* HitActor = Hit.GetActor();
        if (!Hit.bBlockingHit || !HitActor || HitActor == Owner)
        {
            continue;
        }
        if (HitActor->ActorHasTag(TEXT("CombatTarget")))
        {
            if (!UniqueTargets.Contains(HitActor))
            {
                UniqueTargets.Add(HitActor);
                UE_LOG(LogAMDMCombat, Log, TEXT("Contact: AttackId=%u TargetId=%s Time=%.4f"),
                    CurrentAttackId, *HitActor->GetName(), Hit.Time);
            }
            continue;
        }

        UE_LOG(LogAMDMCombat, Log, TEXT("Obstacle: AttackId=%u Actor=%s Time=%.4f"),
            CurrentAttackId, *HitActor->GetName(), Hit.Time);
        CombatState->Obstacle();
        break;
    }
}
