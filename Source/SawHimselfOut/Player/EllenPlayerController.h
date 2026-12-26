#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EllenPlayerController.generated.h"

/** Shows every key to the screen first, so menus work while the game is paused or Ellen can't move. */
UCLASS()
class SAWHIMSELFOUT_API AEllenPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	/** For the picture tools, which have no keyboard: "ShoKey Down" in the console presses a key. */
	UFUNCTION(Exec)
	void ShoKey(FName Key);
};
