#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/GestureSettings.h"
#include "amdm/CombatCore.hpp"
#include "CombatInputComponent.generated.h"

UENUM()
enum class ECombatInputContext : uint8
{
    Camera,
    Attack,
    Guard,
    Magic,
    Menu
};

UENUM()
enum class ECombatGestureDirection : uint8
{
    None,
    Right,
    DownRight,
    Down,
    DownLeft,
    Left,
    UpLeft,
    Up,
    UpRight
};

UENUM()
enum class ECombatGestureAmplitude : uint8
{
    None,
    Short,
    Medium,
    Long
};

UCLASS(ClassGroup=(AMDM), meta=(BlueprintSpawnableComponent))
class AMDM_API UCombatInputComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCombatInputComponent();

    bool RequestContexts(const TArray<ECombatInputContext>& Requests);
    bool ReleaseContext(ECombatInputContext Context);
    bool BeginAttack();
    bool AddGestureDelta(FVector2D Delta);
    bool ReleaseAttack();
    void CancelPreparation();
    void OpenMenu();
    void CloseMenu();
    void HandleFocusLoss();

    ECombatInputContext Owner() const;
    bool IsCameraInputAllowed() const;
    bool IsMenuOpen() const { return bMenuOpen; }
    ECombatGestureDirection LastDirection() const { return LastCommittedDirection; }
    ECombatGestureDirection PreviewDirection() const
    {
        const auto Resolved = Gesture.Resolve(Settings);
        return Resolved ? static_cast<ECombatGestureDirection>(static_cast<uint8>(Resolved->direction) + 1) : ECombatGestureDirection::None;
    }
    ECombatGestureAmplitude LastAmplitude() const { return LastCommittedAmplitude; }
    FVector2D PreviewVector() const
    {
        const amdm::Vec2 Value = Gesture.Displacement();
        const double Length = FMath::Sqrt(Value.x * Value.x + Value.y * Value.y);
        if (!FMath::IsFinite(Length) || Length <= 0.0)
        {
            return FVector2D::ZeroVector;
        }
        const double Response = Length / (Length + GestureTuning->PreviewResponseScale);
        return FVector2D(Value.x * Response, Value.y * Response);
    }
    FVector2D GestureDisplacement() const { const amdm::Vec2 Value = Gesture.Displacement(); return FVector2D(Value.x, Value.y); }
    FVector2D LastInputDelta() const { return LastDelta; }
    int32 CommitCount() const { return CommitCounter; }

    UPROPERTY(EditAnywhere, Category="Combat|Gesture")
    TObjectPtr<UCombatGestureSettings> GestureTuning;

private:
    void ResetGesture();

    amdm::InputArbiter Arbiter;
    amdm::GestureAccumulator Gesture;
    amdm::GestureSettings Settings;
    ECombatGestureDirection LastCommittedDirection = ECombatGestureDirection::None;
    ECombatGestureAmplitude LastCommittedAmplitude = ECombatGestureAmplitude::None;
    FVector2D LastDelta = FVector2D::ZeroVector;
    int32 CommitCounter = 0;
    bool bPreparing = false;
    bool bMenuOpen = false;
    FString DebugPhase = TEXT("Idle");
};
