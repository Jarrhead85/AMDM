#include "Lab/CombatLabGameMode.h"

#include "Combat/CombatLabCharacter.h"
#include "Combat/CombatLabPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"

ACombatLabGameMode::ACombatLabGameMode()
{
    DefaultPawnClass = ACombatLabCharacter::StaticClass();
    PlayerControllerClass = ACombatLabPlayerController::StaticClass();
}

void ACombatLabGameMode::BeginPlay()
{
    Super::BeginPlay();
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("CombatTarget")))
        {
            if (UStaticMeshComponent* Mesh = It->FindComponentByClass<UStaticMeshComponent>())
            {
                Mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);
            }
        }
    }
}
