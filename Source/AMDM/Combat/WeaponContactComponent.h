#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponContactComponent.generated.h"

enum class ECombatAttackPhase : uint8;
class UCombatStateComponent;
class UStaticMeshComponent;

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UWeaponContactComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UWeaponContactComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    void SetBlade(UStaticMeshComponent* InBlade);
    void BeginAttack();
    void TraceSegment(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation);
    void ResetContacts();

    uint32 AttackId() const { return CurrentAttackId; }
    int32 ContactCount() const { return UniqueTargets.Num(); }
    bool HitTarget(AActor* Target) const;

private:
    void HandlePhaseChanged(ECombatAttackPhase Phase);

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY()
    TObjectPtr<UCombatStateComponent> CombatState;

    TSet<TWeakObjectPtr<AActor>> UniqueTargets;
    FVector PreviousCenter = FVector::ZeroVector;
    FQuat PreviousRotation = FQuat::Identity;
    uint32 CurrentAttackId = 0;
    bool bHasPreviousSample = false;
};
