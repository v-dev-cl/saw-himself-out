#include "SawHimselfOutGameMode.h"

#include "Player/EllenCharacter.h"
#include "Player/EllenPlayerController.h"
#include "UI/ChapterHUD.h"

ASawHimselfOutGameMode::ASawHimselfOutGameMode()
{
	DefaultPawnClass = AEllenCharacter::StaticClass();
	HUDClass = AChapterHUD::StaticClass();
	PlayerControllerClass = AEllenPlayerController::StaticClass();
}
