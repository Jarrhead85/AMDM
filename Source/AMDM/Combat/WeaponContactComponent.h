#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponContactComponent.generated.h"

enum class ECombatAttackPhase : uint8;
enum class ECombatContactMode : uint8
{
    None,
    ObstacleOnly,
    Full
};
class UCombatStateComponent;
class UStaticMeshComponent;

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UWeaponContactComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UWeaponContactComponent();
    virtual void BeginPlay() override;

    void SetBlade(UStaticMeshComponent* InBlade);
    void BeginAttack();
    void TraceSegment(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation);
    void ProcessWeaponMotion(float StepSeconds, ECombatContactMode Mode);
    void ResetContacts();

    uint32 AttackId() const { return CurrentAttackId; }
    int32 ContactCount() const { return UniqueTargets.Num(); }
    bool HitTarget(AActor* Target) const;

private:
    struct FWeaponHit
    {
        FHitResult Hit;
        double Order = 0.0;
    };

    void HandlePhaseChanged(ECombatAttackPhase Phase);
    void AppendSegmentHits(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation,
        double TimeOffset, double TimeScale, TArray<FWeaponHit>& Events) const;
    bool ProcessEvents(TArray<FWeaponHit>& Events, ECombatContactMode Mode);

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY()
    TObjectPtr<UCombatStateComponent> CombatState;

    TSet<TWeakObjectPtr<AActor>> UniqueTargets;
    FTransform PreviousBladeTransform = FTransform::Identity;
    uint32 CurrentAttackId = 0;
    int32 WindowSweepSteps = 0;
    int32 WindowHits = 0;
    bool bHasPreviousSample = false;
};
