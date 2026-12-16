#include "TKGameMode.h"

#include "Engine/World.h"
#include "TKDiver.h"
#include "TKHUD.h"
#include "TKOceanDirector.h"
#include "TKPlayerController.h"

ATKGameMode::ATKGameMode()
{
	PlayerControllerClass = ATKPlayerController::StaticClass();
	HUDClass = ATKHUD::StaticClass();
	DefaultPawnClass = ATKDiver::StaticClass();
}

void ATKGameMode::StartPlay()
{
	// Spawned before Super::StartPlay so it receives BeginPlay with everything else.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<ATKOceanDirector>(ATKOceanDirector::StaticClass(), FTransform::Identity, Params);
	Super::StartPlay();
}

void ATKGameMode::RestartPlayer(AController* NewPlayer)
{
	// The level has no PlayerStart: the diver always spawns on the plaza, facing the heart.
	if (NewPlayer && !NewPlayer->IsPendingKillPending())
	{
		RestartPlayerAtTransform(NewPlayer, ATKOceanDirector::PlayerStartTransform());
	}
}
