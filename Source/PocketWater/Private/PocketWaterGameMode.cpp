#include "PocketWaterGameMode.h"

#include "AnglerCharacter.h"
#include "PocketWaterHUD.h"
#include "PocketWaterPlayerController.h"

APocketWaterGameMode::APocketWaterGameMode()
{
    DefaultPawnClass = AAnglerCharacter::StaticClass();
    PlayerControllerClass = APocketWaterPlayerController::StaticClass();
    HUDClass = APocketWaterHUD::StaticClass();
}
