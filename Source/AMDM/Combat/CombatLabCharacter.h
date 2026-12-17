#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/GlaiveMotion.h"
#include "CombatLabCharacter.generated.h"

class UCameraComponent;
class UCombatInputComponent;
class UCombatStateComponent;
class UWeaponContactComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
class USpringArmComponent;
struct FInputActionValue;

UCLASS()
class AMDM_API ACombatLabCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ACombatLabCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    UCombatInputComponent* GetCombatInput() const { return CombatInput; }
    UCombatStateComponent* GetCombatState() const { return CombatState; }
    void ToggleTargetAccompaniment();
    void SetTargetAccompaniment(bool bEnabled);

private:
    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void BeginGesture();
    void ReleaseGesture();
    void CancelGesture();
    void ToggleMenu();
    AActor* FindTarget() const;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(VisibleAnywhere, Category="Combat")
    TObjectPtr<UCombatInputComponent> CombatInput;

    UPROPERTY(VisibleAnywhere, Category="Combat")
    TObjectPtr<UCombatStateComponent> CombatState;

    UPROPERTY(VisibleAnywhere, Category="Combat")
    TObjectPtr<UWeaponContactComponent> WeaponContacts;

    UPROPERTY(VisibleAnywhere, Category="Combat|Debug")
    TObjectPtr<USceneComponent> DebugGlaivePivot;

    UPROPERTY(VisibleAnywhere, Category="Combat|Debug")
    TObjectPtr<UStaticMeshComponent> DebugGlaiveShaft;

    UPROPERTY(VisibleAnywhere, Category="Combat|Debug")
    TObjectPtr<UStaticMeshComponent> DebugGlaiveBlade;

    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputMappingContext> InputMapping;

    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputAction> MoveAction;
    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputAction> LookAction;
    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputAction> GestureAction;
    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputAction> CancelAction;
    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputAction> CameraModeAction;
    UPROPERTY(VisibleAnywhere, Category="Input")
    TObjectPtr<UInputAction> MenuAction;

    UPROPERTY(EditDefaultsOnly, Category="Combat")
    float GestureSensitivity = 0.0025f;

    FGlaiveMotion GlaiveMotion;
    bool bTargetAccompaniment = false;
};
