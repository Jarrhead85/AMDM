#include "Lab/CombatLabGameMode.h"

#include "Combat/CombatLabCharacter.h"
#include "Combat/CombatLabPlayerController.h"

ACombatLabGameMode::ACombatLabGameMode()
{
    DefaultPawnClass = ACombatLabCharacter::StaticClass();
    PlayerControllerClass = ACombatLabPlayerController::StaticClass();
}
