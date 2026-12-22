#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/GlaiveMotion.h"
#include "GlaiveWeaponComponent.generated.h"

class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UGlaiveWeaponComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGlaiveWeaponComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // Lab-only two-bladed proxy (D16: two blades, one short) with a second contact zone.
    // Read once in BeginPlay; the campaign profiles are staged later by D24, not by this flag.
    UPROPERTY(EditAnywhere, Category="Weapon")
    bool bTwoBladeProxy = false;

    USceneComponent* GetPivot() const { return Pivot; }
    UStaticMeshComponent* GetShaft() const { return Shaft; }
    UStaticMeshComponent* GetBlade() const { return Blade; }
    UStaticMeshComponent* GetShortBlade() const { return ShortBlade; }
    bool IsTwoBladeProxy() const { return ShortBlade != nullptr; }
    const FTransform& GetTargetBladeTransform() const { return TargetBladeTransform; }
    const FTransform& GetActualBladeTransform() const { return ActualBladeTransform; }
    const FTransform& GetRecoveryStartPose() const { return Motion.GetRecoveryStartPose(); }
    FVector GetPrimaryGripWorldLocation() const { return TargetPivotTransform.GetLocation(); }
    FTransform GetPrimaryGripWorldTransform() const { return TargetPivotTransform; }
    FVector GetSecondaryGripWorldLocation() const;
    FTransform GetSecondaryGripWorldTransform() const { return FTransform(TargetPivotTransform.GetRotation(), GetSecondaryGripWorldLocation(), TargetPivotTransform.GetScale3D()); }
    FRotator GetPrimaryGripWorldRotation() const { return TargetPivotTransform.GetRotation().Rotator(); }
    FRotator GetSecondaryGripWorldRotation() const { return TargetPivotTransform.GetRotation().Rotator(); }
    static FVector ClampGripTarget(const USkeletalMeshComponent* Mesh, FName ShoulderBone, FName ElbowBone, FName HandBone, const FVector& Target);
    FRotator GetSpineRotation() const;

private:
    void SimulateStep(float StepSeconds);
    void CompletePhaseSegment(ECombatAttackPhase Phase, double EndProgress);
    void ApplyObstaclePose(const FTransform& ContactPose);
    void ApplyMotion(ECombatAttackPhase Phase, double Progress, float StepSeconds);

    UPROPERTY()
    TObjectPtr<USceneComponent> Pivot;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Shaft;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Blade;

    // Only created in BeginPlay when the two-blade proxy is requested.
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ShortBlade;

    FGlaiveMotion Motion;
    FTransform TargetPivotTransform = FTransform::Identity;
    FTransform TargetBladeTransform = FTransform::Identity;
    FTransform ActualBladeTransform = FTransform::Identity;
    FTransform BasePose = FTransform::Identity;
    ECombatAttackPhase LastSimulatedPhase = ECombatAttackPhase::Idle;
    FDelegateHandle SimulationStepHandle;
    FDelegateHandle PhaseSegmentHandle;
};
