#include "TKGameMode.h"

#include "Engine/World.h"
#include "TKHUD.h"
#include "TKOceanDirector.h"
#include "TKPlayerController.h"

ATKGameMode::ATKGameMode()
{
	PlayerControllerClass = ATKPlayerController::StaticClass();
	HUDClass = ATKHUD::StaticClass();
	DefaultPawnClass = nullptr; // the game is played with the mouse; nothing walks around
}

void ATKGameMode::StartPlay()
{
	// Spawned before Super::StartPlay so it receives BeginPlay with everything else.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<ATKOceanDirector>(ATKOceanDirector::StaticClass(), FTransform::Identity, Params);
	Super::StartPlay();
}

void ATKGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// No RestartPlayer: there is no pawn to spawn. Only give the player its HUD.
	if (NewPlayer)
	{
		InitializeHUDForPlayer(NewPlayer);
	}
}
