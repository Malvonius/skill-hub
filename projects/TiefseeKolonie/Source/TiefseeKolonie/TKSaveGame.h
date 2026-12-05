#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "TKEconomy.h"
#include "TKSaveGame.generated.h"

UCLASS()
class UTKSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() FTKEconomyState State;
	/** UTC, so time zone and daylight-saving changes do not create offline time. */
	UPROPERTY() FDateTime SavedUtc;
};
