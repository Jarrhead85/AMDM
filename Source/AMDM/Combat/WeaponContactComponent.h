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
// COMBAT_DESIGN "Контакты": walls and heavy furniture stop the swing; light furniture keeps
// the swing going. Small decoration is kept out of the AMDM_Combat channel by its collision
// response and never reaches this classification.
UENUM()
enum class ECombatObstacleHardness : uint8
{
    Solid,
    Light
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
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // One weapon shares a single AttackId across all contact zones; every zone keeps
    // its own swept trajectory. SetBlade resets the zone list to the primary blade.
    void SetBlade(UStaticMeshComponent* InBlade);
    void AddBlade(UStaticMeshComponent* InBlade);
    void BeginAttack();
    void TraceSegment(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation);
    void ProcessWeaponMotion(float StepSeconds, ECombatContactMode Mode);
    void ResetContacts();

    static ECombatObstacleHardness HardnessOf(const AActor* Actor);

    uint32 AttackId() const { return CurrentAttackId; }
    int32 ContactCount() const { return UniqueTargets.Num(); }
    int32 LightContactCount() const { return UniqueLightContacts.Num(); }
    int32 ZoneCount() const { return Zones.Num(); }
    bool HitTarget(AActor* Target) const;
    bool HasObstacleTransform() const { return bHasObstacleTransform; }
    const FTransform& GetLastObstacleTransform() const { return LastObstacleTransform; }
    double GetLastObstacleContactTime() const { return LastObstacleContactTime; }

private:
    struct FContactZone
    {
        TWeakObjectPtr<UStaticMeshComponent> Blade;
        FTransform PreviousTransform = FTransform::Identity;
        int32 SweepSteps = 0;
        bool bHasPreviousSample = false;
    };

    struct FWeaponHit
    {
        FHitResult Hit;
        double Order = 0.0;
        bool bIsTarget = false;
        bool bStopsSwing = false;
        ECombatObstacleHardness Hardness = ECombatObstacleHardness::Solid;
        int32 ZoneIndex = 0;
    };

    void HandlePhaseChanged(ECombatAttackPhase Phase);
    void AppendSegmentHits(const FVector& Start, const FVector& End, const FVector& HalfExtent, const FQuat& Rotation,
        double TimeOffset, double TimeScale, int32 ZoneIndex, TArray<FWeaponHit>& Events) const;
    bool ProcessEvents(TArray<FWeaponHit>& Events, ECombatContactMode Mode,
        const TArray<FTransform>& PreviousByZone, const TArray<FTransform>& CurrentByZone);
    void ResetLedger();
    void ResetZoneSamples();

    TArray<FContactZone> Zones;
    UPROPERTY()
    TObjectPtr<UCombatStateComponent> CombatState;

    // Both ledgers are keyed by (AttackId, actor): a second blade or a repeated pass
    // over the same actor does not add a second entry.
    TSet<TWeakObjectPtr<AActor>> UniqueTargets;
    TSet<TWeakObjectPtr<AActor>> UniqueLightContacts;
    FTransform LastObstacleTransform = FTransform::Identity;
    double LastObstacleContactTime = 0.0;
    uint32 CurrentAttackId = 0;
    int32 WindowSweepSteps = 0;
    int32 WindowHits = 0;
    bool bHasObstacleTransform = false;
    FDelegateHandle PhaseChangedHandle;
};
