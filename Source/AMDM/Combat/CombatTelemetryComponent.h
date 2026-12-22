#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/CombatStateComponent.h"
#include "Input/CombatInputComponent.h"
#include "CombatTelemetryComponent.generated.h"

class USceneComponent;
class UStaticMeshComponent;

USTRUCT()
struct FCombatTelemetrySnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    FVector2D RawMouseDelta = FVector2D::ZeroVector;

    UPROPERTY()
    FVector2D NormalizedGestureDelta = FVector2D::ZeroVector;

    UPROPERTY()
    FVector2D AccumulatedGesture = FVector2D::ZeroVector;

    UPROPERTY()
    ECombatInputContext Context = ECombatInputContext::Camera;

    UPROPERTY()
    double PreviewYaw = 0.0;

    UPROPERTY()
    ECombatGestureAmplitude Amplitude = ECombatGestureAmplitude::None;

    UPROPERTY()
    FTransform TargetBladeTransform = FTransform::Identity;

    UPROPERTY()
    FTransform ActualBladeTransform = FTransform::Identity;

    UPROPERTY()
    ECombatAttackPhase Phase = ECombatAttackPhase::Idle;

    UPROPERTY()
    double PhaseProgress = 0.0;

    UPROPERTY()
    double FPS = 0.0;

    UPROPERTY()
    double FrameTimeMs = 0.0;

    UPROPERTY()
    bool bMouseDeltaRoutedToWeapon = false;

    UPROPERTY()
    double PrimaryHandGapCm = 0.0;

    UPROPERTY()
    double SecondaryHandGapCm = 0.0;
};

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UCombatTelemetryComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCombatTelemetryComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    void RecordMouseDelta(const FVector2D& Delta, bool bRoutedToWeapon);
    void SetTrackedWeapon(USceneComponent* InPivot, UStaticMeshComponent* InBlade);
    const FCombatTelemetrySnapshot& GetSnapshot() const { return Snapshot; }

private:
    FCombatTelemetrySnapshot Snapshot;
    TWeakObjectPtr<USceneComponent> TrackedPivot;
    TWeakObjectPtr<UStaticMeshComponent> TrackedBlade;
    float LogAccumulator = 0.0f;
};
