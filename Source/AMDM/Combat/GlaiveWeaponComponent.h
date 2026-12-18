#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/GlaiveMotion.h"
#include "GlaiveWeaponComponent.generated.h"

class USceneComponent;
class UStaticMeshComponent;

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UGlaiveWeaponComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGlaiveWeaponComponent();
    virtual void BeginPlay() override;

    USceneComponent* GetPivot() const { return Pivot; }
    UStaticMeshComponent* GetBlade() const { return Blade; }
    const FTransform& GetTargetBladeTransform() const { return TargetBladeTransform; }
    const FTransform& GetActualBladeTransform() const { return ActualBladeTransform; }
    FVector GetPrimaryGripWorldLocation() const { return TargetPivotTransform.GetLocation(); }
    FVector GetSecondaryGripWorldLocation() const;
    FRotator GetSpineRotation() const;

private:
    void SimulateStep(float StepSeconds);
    void ApplyMotion(ECombatAttackPhase Phase, double Progress, float StepSeconds);

    UPROPERTY()
    TObjectPtr<USceneComponent> Pivot;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Shaft;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Blade;

    FGlaiveMotion Motion;
    FTransform TargetPivotTransform = FTransform::Identity;
    FTransform TargetBladeTransform = FTransform::Identity;
    FTransform ActualBladeTransform = FTransform::Identity;
    ECombatAttackPhase LastSimulatedPhase = ECombatAttackPhase::Idle;
};
