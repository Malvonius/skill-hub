#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TKGameMode.generated.h"

/** Server-side rules: no pawn, spawns the ocean director that builds the scene. */
UCLASS()
class ATKGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATKGameMode();

	virtual void StartPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
};
