#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CombatLabPlayerController.generated.h"

class UCombatInputComponent;

UCLASS()
class AMDM_API ACombatLabPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ACombatLabPlayerController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    void SetMenuOpen(bool bOpen);

private:
    void HandleFocusLoss();
    UCombatInputComponent* GetCombatInput() const;
    FDelegateHandle FocusDelegateHandle;
};
