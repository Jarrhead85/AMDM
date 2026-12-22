#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CombatLabGameMode.generated.h"

UCLASS()
class AMDM_API ACombatLabGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACombatLabGameMode();
    virtual void BeginPlay() override;
};
