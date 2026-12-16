#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TKGameMode.generated.h"

/** Server-side rules: spawns the ocean director that builds the scene and the first-person diver on the plaza. */
UCLASS()
class ATKGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATKGameMode();

	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
};
