#include "Player/EllenPlayerController.h"

#include "InputKeyEventArgs.h"
#include "UI/ChapterHUD.h"

bool AEllenPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// A key that was let go always reaches the game too, or she would keep walking after a pause.
	if (AChapterHUD* Screen = GetHUD<AChapterHUD>(); Screen && Screen->HandleKey(Params.Key, Params.Event))
	{
		return true;
	}
	return Super::InputKey(Params);
}

void AEllenPlayerController::ShoKey(FName Key)
{
	if (AChapterHUD* Screen = GetHUD<AChapterHUD>())
	{
		Screen->HandleKey(FKey(Key), IE_Pressed);
	}
}
