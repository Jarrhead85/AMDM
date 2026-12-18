#include "Combat/CombatLabPlayerController.h"

#include "GameFramework/Pawn.h"
#include "Combat/CombatStateComponent.h"
#include "Input/CombatInputComponent.h"
#include "Misc/CoreDelegates.h"

ACombatLabPlayerController::ACombatLabPlayerController()
{
    SetTickableWhenPaused(true);
    bShouldPerformFullTickWhenPaused = true;
}

void ACombatLabPlayerController::BeginPlay()
{
    Super::BeginPlay();
    FocusDelegateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(
        this, &ACombatLabPlayerController::HandleFocusLoss);
}

void ACombatLabPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(FocusDelegateHandle);
    Super::EndPlay(EndPlayReason);
}

void ACombatLabPlayerController::SetMenuOpen(bool bOpen)
{
    if (bOpen && GetPawn())
    {
        if (UCombatStateComponent* State = GetPawn()->FindComponentByClass<UCombatStateComponent>())
        {
            State->InterruptPreparation();
        }
    }
    if (UCombatInputComponent* Input = GetCombatInput())
    {
        bOpen ? Input->OpenMenu() : Input->CloseMenu();
    }
    SetPause(bOpen);
    bShowMouseCursor = bOpen;
    if (bOpen)
    {
        FInputModeGameAndUI InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetHideCursorDuringCapture(false);
        SetInputMode(InputMode);
    }
    else
    {
        FlushPressedKeys();
        FInputModeGameOnly InputMode;
        SetInputMode(InputMode);
    }
}

void ACombatLabPlayerController::HandleFocusLoss()
{
    if (GetPawn())
    {
        if (UCombatStateComponent* State = GetPawn()->FindComponentByClass<UCombatStateComponent>())
        {
            State->InterruptPreparation();
        }
    }
    if (UCombatInputComponent* Input = GetCombatInput())
    {
        Input->HandleFocusLoss();
    }
    if (APlayerController* Controller = Cast<APlayerController>(this))
    {
        Controller->FlushPressedKeys();
    }
}

UCombatInputComponent* ACombatLabPlayerController::GetCombatInput() const
{
    return GetPawn() ? GetPawn()->FindComponentByClass<UCombatInputComponent>() : nullptr;
}
