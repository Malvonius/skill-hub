#include "TKOceanDirector.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "TKEconomySubsystem.h"
#include "TKHUD.h"
#include "TKSynth.h"
#include "TiefseeKolonie.h"

namespace TKLook
{
	// All visual tuning in one place. Change, hot-reload (Live Coding: Ctrl+Alt+F11), compare.
	constexpr float TierSpacing = 900.f;     // cm between depth bands
	constexpr float CameraX = -1800.f;       // camera looks along +X at the Y/Z plane
	constexpr float CameraFollow = 1.2f;     // FInterpTo speed when the colony grows deeper
	constexpr int32 PoolPerTier = 40;        // creatures shown per tier (owned beyond that only add light)
	constexpr int32 SnowCount = 220;
	constexpr int32 BubbleCount = 96;
	constexpr float ExposureBias = 0.f;      // raise if the scene is too dark on your monitor
	constexpr float SunLuxTop = 6.f;
	constexpr float SunLuxDeep = 0.4f;
	constexpr float TierLightCandela = 250.f;
	constexpr float HeartCandela = 120.f;
	constexpr float FishCandela = 200.f;
	constexpr float ShakeAmplitude = 35.f;
	constexpr float FishSwimSeconds = 8.f;
	constexpr float WreckSinkSeconds = 16.f;
	constexpr float WreckCandela = 160.f;
	const FLinearColor WaterTop(0.02f, 0.10f, 0.13f);
	const FLinearColor WaterDeep(0.004f, 0.008f, 0.03f);
	const FLinearColor LavaGlow(0.9f, 0.2f, 0.02f);
	const FLinearColor HeartColor(1.f, 0.3f, 0.7f);
	const FLinearColor FishColor(1.f, 0.78f, 0.15f);
	const FLinearColor WreckColor(0.35f, 0.22f, 0.10f);
	const FLinearColor RelicGlow(0.55f, 1.f, 0.75f);
}

ATKOceanDirector::ATKOceanDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeF(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeF(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatF(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	SphereMesh = SphereF.Object;
	ConeMesh = ConeF.Object;
	CylinderMesh = CylinderF.Object;
	CubeMesh = CubeF.Object;
	BaseMaterial = MatF.Object;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(70.f);
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = TKLook::ExposureBias;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = 1.4f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.7f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.f;

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetRelativeRotation(FRotator(-40.f, 10.f, 0.f));
	Sun->SetIntensity(TKLook::SunLuxTop);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);

	Synth = CreateDefaultSubobject<UTKSynth>(TEXT("Synth"));
	Synth->SetupAttachment(Camera);
	Synth->SetAutoActivate(false);

	Heart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Heart"));
	Heart->SetupAttachment(Root);
	Heart->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Heart->SetCastShadow(false);

	HeartLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeartLight"));
	HeartLight->SetupAttachment(Heart);
	HeartLight->SetIntensityUnits(ELightUnits::Candelas);
	HeartLight->SetAttenuationRadius(900.f);
	HeartLight->SetCastShadows(false);
	HeartLight->SetLightColor(TKLook::HeartColor);

	Fish = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fish"));
	Fish->SetupAttachment(Root);
	Fish->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Fish->SetCastShadow(false);

	FishLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FishLight"));
	FishLight->SetupAttachment(Fish);
	FishLight->SetIntensityUnits(ELightUnits::Candelas);
	FishLight->SetAttenuationRadius(700.f);
	FishLight->SetCastShadows(false);
	FishLight->SetLightColor(TKLook::FishColor);

	Wreck = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wreck"));
	Wreck->SetupAttachment(Root);
	Wreck->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Wreck->SetCastShadow(false);

	WreckLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("WreckLight"));
	WreckLight->SetupAttachment(Wreck);
	WreckLight->SetIntensityUnits(ELightUnits::Candelas);
	WreckLight->SetAttenuationRadius(600.f);
	WreckLight->SetCastShadows(false);
	WreckLight->SetLightColor(TKLook::RelicGlow);

	SnowPool = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Snow"));
	SnowPool->SetupAttachment(Root);
	BubblePool = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bubbles"));
	BubblePool->SetupAttachment(Root);

	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		UInstancedStaticMeshComponent* Pool = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("TierPool%d"), Tier));
		Pool->SetupAttachment(Root);
		TierPools.Add(Pool);

		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("TierLight%d"), Tier));
		Light->SetupAttachment(Root);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetAttenuationRadius(2000.f);
		Light->SetCastShadows(false);
		Light->SetIntensity(0.f);
		TierLights.Add(Light);
	}
}

UMaterialInstanceDynamic* ATKOceanDirector::MakeColor(const FLinearColor& Color)
{
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	if (Mid)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Mid;
}

UInstancedStaticMeshComponent* ATKOceanDirector::MakePool(UInstancedStaticMeshComponent* Pool, UStaticMesh* Mesh, int32 Count, bool bShadows)
{
	Pool->SetStaticMesh(Mesh);
	Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pool->SetCastShadow(bShadows);
	Pool->ClearInstances();
	for (int32 i = 0; i < Count; ++i)
	{
		Pool->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
	}
	return Pool;
}

void ATKOceanDirector::BeginPlay()
{
	Super::BeginPlay();

	if (!SphereMesh || !ConeMesh || !CylinderMesh || !CubeMesh || !BaseMaterial)
	{
		UE_LOG(LogTiefsee, Error, TEXT("Engine basic shapes not found: is Engine Content available?"));
		return;
	}

	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		UE_LOG(LogTiefsee, Error, TEXT("UTKEconomySubsystem missing"));
		return;
	}
	Econ->OnPurchased.AddUObject(this, &ATKOceanDirector::HandlePurchased);
	Econ->OnUpgradeBought.AddUObject(this, &ATKOceanDirector::HandleUpgrade);
	Econ->OnEruption.AddUObject(this, &ATKOceanDirector::HandleEruption);
	Econ->OnRelicFound.AddUObject(this, &ATKOceanDirector::HandleRelicFound);
	Econ->OnReset.AddUObject(this, &ATKOceanDirector::HandleReset);
	Econ->OnDrift.AddUObject(this, &ATKOceanDirector::HandleDrift);

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(this);
	}

	// Creature pools: one ISM per tier, shapes chosen to read differently at a glance.
	UStaticMesh* TierMesh[TKEcon::NumTiers] = { ConeMesh.Get(), SphereMesh.Get(), CylinderMesh.Get(), ConeMesh.Get(), CubeMesh.Get(), SphereMesh.Get(), CylinderMesh.Get(), SphereMesh.Get() };
	TierVisuals.SetNum(TKEcon::NumTiers);
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		UInstancedStaticMeshComponent* Pool = TierPools[Tier];
		Pool->SetStaticMesh(TierMesh[Tier]);
		Pool->SetMaterial(0, MakeColor(TKEcon::Tier(Tier).Color * 0.6f));
		Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pool->ClearInstances();

		FTKTierVisual& Vis = TierVisuals[Tier];
		FRandomStream Rng(1000 + Tier);
		const FVector Anchor = TierAnchor(Tier);
		const bool bOnFloor = Tier == 2 || Tier == 4;
		for (int32 i = 0; i < TKLook::PoolPerTier; ++i)
		{
			const float Z = bOnFloor ? Rng.FRandRange(-300.f, -220.f) : Rng.FRandRange(-260.f, 260.f);
			Vis.Base.Add(Anchor + FVector(Rng.FRandRange(-150.f, 250.f), Rng.FRandRange(-750.f, 750.f), Z));
			Vis.Phase.Add(Rng.FRandRange(0.f, 2.f * PI));
			Vis.BornTime.Add(-100.f);
			Pool->AddInstance(FTransform(FQuat::Identity, Vis.Base.Last(), FVector::ZeroVector));
		}
		Vis.Shown = FMath::Min(Econ->GetState().Owned[Tier], TKLook::PoolPerTier); // loaded save: no pop-in storm

		TierLights[Tier]->SetLightColor(TKEcon::Tier(Tier).Color);
		TierLights[Tier]->SetRelativeLocation(Anchor + FVector(-300.f, 0.f, 200.f));
	}

	MakePool(SnowPool, SphereMesh, TKLook::SnowCount, false)->SetMaterial(0, MakeColor(FLinearColor(0.55f, 0.85f, 1.f)));
	MakePool(BubblePool, SphereMesh, TKLook::BubbleCount, false)->SetMaterial(0, MakeColor(FLinearColor(0.7f, 0.95f, 1.f)));
	FRandomStream SnowRng(7);
	Snow.SetNum(TKLook::SnowCount);
	for (FTKMote& M : Snow)
	{
		M.Offset = FVector(SnowRng.FRandRange(-500.f, 600.f), SnowRng.FRandRange(-1500.f, 1500.f), SnowRng.FRandRange(-900.f, 900.f));
		M.Speed = SnowRng.FRandRange(15.f, 45.f);
		M.Phase = SnowRng.FRandRange(0.f, 2.f * PI);
		M.Scale = SnowRng.FRandRange(0.025f, 0.06f);
	}
	Bubbles.SetNum(TKLook::BubbleCount);

	Heart->SetStaticMesh(SphereMesh);
	Heart->SetMaterial(0, MakeColor(TKLook::HeartColor));
	Heart->OnClicked.AddDynamic(this, &ATKOceanDirector::HandleHeartClicked);

	Fish->SetStaticMesh(SphereMesh);
	Fish->SetMaterial(0, MakeColor(TKLook::FishColor));
	Fish->OnClicked.AddDynamic(this, &ATKOceanDirector::HandleFishClicked);
	SetFishActive(false);

	Wreck->SetStaticMesh(CubeMesh);
	Wreck->SetMaterial(0, MakeColor(TKLook::WreckColor));
	Wreck->OnClicked.AddDynamic(this, &ATKOceanDirector::HandleWreckClicked);
	SetWreckActive(false);

	Fog->SetVolumetricFog(true);
	Fog->SetFogHeightFalloff(0.0002f);

	const int32 Deepest = FMath::Max(0, Econ->GetDeepestTier());
	CameraZ = -Deepest * TKLook::TierSpacing + 150.f;
	RefreshDrone();
	Synth->Start();
}

void ATKOceanDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UTKEconomySubsystem* Econ = GetEconomy())
	{
		Econ->OnPurchased.RemoveAll(this);
		Econ->OnUpgradeBought.RemoveAll(this);
		Econ->OnEruption.RemoveAll(this);
		Econ->OnRelicFound.RemoveAll(this);
		Econ->OnReset.RemoveAll(this);
		Econ->OnDrift.RemoveAll(this);
	}
	Synth->Stop(); // no queued sound command may outlive this actor
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	Super::EndPlay(EndPlayReason);
}

UTKEconomySubsystem* ATKOceanDirector::GetEconomy() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UTKEconomySubsystem>() : nullptr;
}

ATKHUD* ATKOceanDirector::GetTKHUD() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ATKHUD>(PC->GetHUD()) : nullptr;
}

bool ATKOceanDirector::IntenseEffects() const
{
	const ATKHUD* HUD = GetTKHUD();
	return !HUD || HUD->bIntenseEffects;
}

FVector ATKOceanDirector::TierAnchor(int32 Tier) const
{
	return FVector(0.f, -400.f, -Tier * TKLook::TierSpacing);
}

FVector ATKOceanDirector::HeartLocation() const
{
	return FVector(-200.f, -950.f, CameraZ + 120.f);
}

void ATKOceanDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (TierVisuals.Num() != TKEcon::NumTiers)
	{
		return; // BeginPlay bailed out
	}
	if (HitStopEndRealTime > 0.0 && FPlatformTime::Seconds() >= HitStopEndRealTime)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		HitStopEndRealTime = 0.0;
	}
	const float Time = GetWorld()->GetTimeSeconds();
	UpdateCamera(DeltaSeconds, Time);
	UpdateCreatures(Time);
	UpdateSnow(DeltaSeconds, Time);
	UpdateBubbles(DeltaSeconds);
	UpdateHeart(DeltaSeconds, Time);
	UpdateFish(DeltaSeconds, Time);
	UpdateWreck(DeltaSeconds, Time);
	UpdateAtmosphere(DeltaSeconds);
	if (const ATKHUD* HUD = GetTKHUD(); HUD && HUD->SoundVolume != AppliedSoundVolume)
	{
		AppliedSoundVolume = FMath::Clamp(HUD->SoundVolume, 0.f, 1.f);
		Synth->SetVolumeMultiplier(AppliedSoundVolume * AppliedSoundVolume); // squared: feels linear to the ear
	}
}

void ATKOceanDirector::UpdateCamera(float Dt, float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	const int32 Deepest = Econ ? FMath::Max(0, Econ->GetDeepestTier()) : 0;
	const float TargetZ = -Deepest * TKLook::TierSpacing + 150.f;
	CameraZ = FMath::FInterpTo(CameraZ, TargetZ, Dt, TKLook::CameraFollow);

	Trauma = FMath::Max(0.f, Trauma - Dt * 1.5f);
	const float Shake = IntenseEffects() ? Trauma * Trauma * TKLook::ShakeAmplitude : 0.f;
	const FVector Offset(0.f, Shake * FMath::PerlinNoise1D(Time * 25.f), Shake * FMath::PerlinNoise1D(Time * 25.f + 100.f));
	Camera->SetWorldLocationAndRotation(FVector(TKLook::CameraX, 0.f, CameraZ) + Offset, FRotator::ZeroRotator);
}

void ATKOceanDirector::UpdateCreatures(float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		FTKTierVisual& Vis = TierVisuals[Tier];
		const int32 Owned = Econ ? Econ->GetState().Owned[Tier] : 0;
		const int32 Desired = FMath::Min(Owned, TKLook::PoolPerTier);
		for (int32 i = Vis.Shown; i < Desired; ++i)
		{
			Vis.BornTime[i] = Time;
		}
		Vis.Shown = Desired;

		UInstancedStaticMeshComponent* Pool = TierPools[Tier];
		for (int32 i = 0; i < TKLook::PoolPerTier; ++i)
		{
			FTransform T(FQuat::Identity, Vis.Base[i], FVector::ZeroVector);
			if (i < Vis.Shown)
			{
				// Back-out ease: new creatures pop in with a little overshoot.
				const float A = FMath::Clamp((Time - Vis.BornTime[i]) / 0.45f, 0.f, 1.f) - 1.f;
				const float Pop = 1.f + 2.70158f * A * A * A + 1.70158f * A * A;
				const float Ph = Vis.Phase[i];
				FVector Pos = Vis.Base[i];
				FRotator Rot = FRotator::ZeroRotator;
				FVector Scale;
				switch (Tier)
				{
				case 0: // krill: darting cones
					Pos += FVector(0.f, 60.f * FMath::Sin(Time * 1.3f + Ph), 18.f * FMath::Sin(Time * 2.1f + Ph));
					Rot = FRotator(0.f, 0.f, FMath::Cos(Time * 1.3f + Ph) > 0.f ? -90.f : 90.f);
					Scale = FVector(0.18f, 0.18f, 0.35f);
					break;
				case 1: // jellyfish: pulsing bells drifting up and down
				{
					const float Pulse = FMath::Sin(Time * 3.f + Ph);
					Pos.Z += 40.f * FMath::Sin(Time * 0.6f + Ph);
					Scale = FVector(0.45f * (1.f + 0.12f * Pulse), 0.45f * (1.f + 0.12f * Pulse), 0.32f * (1.f - 0.15f * Pulse));
					break;
				}
				case 2: // pumps: pistons on the sea floor
					Scale = FVector(0.3f, 0.3f, 0.6f + 0.2f * FMath::Sin(Time * 4.f + Ph));
					break;
				case 3: // drillers: spinning cones pointing down
					Rot = FRotator(180.f, Time * 120.f + Ph * 57.f, 0.f);
					Scale = FVector(0.35f, 0.35f, 0.7f);
					break;
				default: // cathedrals: tall swaying spires
				{
					const float Height = 1.5f + FMath::Fmod(Ph * 7.f, 2.f);
					Pos.Z += Height * 50.f;
					Rot = FRotator(0.f, 0.f, 2.f * FMath::Sin(Time * 0.7f + Ph));
					Scale = FVector(0.5f, 0.5f, Height);
					break;
				}
				}
				T = FTransform(Rot, Pos, Scale * FMath::Max(0.f, Pop));
			}
			Pool->UpdateInstanceTransform(i, T, false, false, true);
		}
		Pool->MarkRenderStateDirty();

		const float Glow = Vis.Shown > 0 ? TKLook::TierLightCandela * (0.85f + 0.15f * FMath::Sin(Time * 1.7f + Tier)) : 0.f;
		TierLights[Tier]->SetIntensity(Glow * (0.4f + 0.6f * Vis.Shown / static_cast<float>(TKLook::PoolPerTier)));
	}
}

void ATKOceanDirector::UpdateSnow(float Dt, float Time)
{
	for (int32 i = 0; i < Snow.Num(); ++i)
	{
		FTKMote& M = Snow[i];
		M.Offset.Z -= M.Speed * Dt;
		M.Offset.Y += 8.f * FMath::Sin(Time * 0.5f + M.Phase) * Dt;
		if (M.Offset.Z < -900.f)
		{
			M.Offset.Z += 1800.f; // wrap: endless plankton snow around the camera
		}
		const FVector Pos(M.Offset.X, M.Offset.Y, CameraZ + M.Offset.Z);
		SnowPool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Pos, FVector(M.Scale)), false, false, true);
	}
	SnowPool->MarkRenderStateDirty();
}

void ATKOceanDirector::SpawnBubbles(const FVector& At, int32 Count, float Spread)
{
	for (int32 n = 0; n < Count; ++n)
	{
		FTKBubble& B = Bubbles[NextBubble];
		NextBubble = (NextBubble + 1) % Bubbles.Num(); // ring buffer: oldest bubble is recycled
		B.Pos = At + FMath::VRand() * FMath::FRandRange(0.f, Spread);
		B.Vel = FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(80.f, 180.f));
		B.Age = 0.f;
		B.Life = FMath::FRandRange(1.2f, 2.4f);
		B.Scale = FMath::FRandRange(0.05f, 0.13f);
		B.bActive = true;
	}
}

void ATKOceanDirector::UpdateBubbles(float Dt)
{
	for (int32 i = 0; i < Bubbles.Num(); ++i)
	{
		FTKBubble& B = Bubbles[i];
		float Scale = 0.f;
		if (B.bActive)
		{
			B.Age += Dt;
			if (B.Age >= B.Life)
			{
				B.bActive = false;
			}
			else
			{
				B.Vel.Z += 40.f * Dt;
				B.Pos += B.Vel * Dt + FVector(0.f, 25.f * FMath::Sin(B.Age * 7.f + i) * Dt, 0.f);
				const float In = FMath::Min(1.f, B.Age / 0.1f);
				const float Out = 1.f - FMath::Max(0.f, (B.Age - 0.7f * B.Life) / (0.3f * B.Life));
				Scale = B.Scale * In * Out;
			}
		}
		BubblePool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, B.Pos, FVector(Scale)), false, false, true);
	}
	BubblePool->MarkRenderStateDirty();
}

void ATKOceanDirector::UpdateHeart(float Dt, float Time)
{
	HeartPunch = FMath::Max(0.f, HeartPunch - Dt * 5.f);
	HeartGlow = FMath::Max(0.f, HeartGlow - Dt * 3.f);
	const float Beat = FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * 2.2f)), 8.f); // short "lub" each cycle
	const float Squash = HeartPunch * HeartPunch;
	Heart->SetWorldLocation(HeartLocation());
	Heart->SetWorldScale3D(FVector(1.2f + 0.25f * Squash + 0.08f * Beat, 1.2f + 0.25f * Squash + 0.08f * Beat, 1.2f - 0.3f * Squash + 0.05f * Beat));
	HeartLight->SetIntensity(TKLook::HeartCandela * (0.7f + 0.3f * Beat + 2.f * HeartGlow));
}

void ATKOceanDirector::SetFishActive(bool bActive)
{
	// Shown by UpdateFish after its first move, so it never flashes at the old spot.
	Fish->SetVisibility(false, true);
	Fish->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FishT = bActive ? 0.f : -1.f;
}

void ATKOceanDirector::UpdateFish(float Dt, float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (FishT < 0.f)
	{
		if (Econ && Econ->HasUpgrade(TKEcon::Up_CurrentNet))
		{
			FishCountdown -= Dt;
			if (FishCountdown <= 0.f)
			{
				FishCountdown = FMath::FRandRange(40.f, 80.f) * (Econ->HasLavaNode(TKEcon::Ln_SwarmCall) ? 0.5f : 1.f);
				SetFishActive(true);
			}
		}
		return;
	}
	FishT += Dt / TKLook::FishSwimSeconds;
	if (FishT >= 1.f)
	{
		SetFishActive(false); // escaped
		return;
	}
	const FVector Pos(-100.f, FMath::Lerp(-1700.f, 700.f, FishT), CameraZ - 150.f + 120.f * FMath::Sin(FishT * 2.f * PI * 1.5f));
	Fish->SetWorldLocationAndRotation(Pos, FRotator(0.f, 90.f + 15.f * FMath::Sin(Time * 12.f), 0.f));
	Fish->SetWorldScale3D(FVector(0.55f, 0.22f, 0.22f));
	if (!Fish->IsVisible())
	{
		Fish->SetVisibility(true, true);
		Fish->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	FishLight->SetIntensity(TKLook::FishCandela * (0.8f + 0.2f * FMath::Sin(Time * 9.f)));
	if (FMath::FRand() < Dt * 6.f)
	{
		SpawnBubbles(Pos, 1, 10.f); // trail
	}
}

void ATKOceanDirector::SetWreckActive(bool bActive)
{
	Wreck->SetVisibility(false, true); // shown by UpdateWreck after its first move
	Wreck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WreckT = bActive ? 0.f : -1.f;
	WreckY = FMath::FRandRange(-500.f, 500.f);
}

void ATKOceanDirector::UpdateWreck(float Dt, float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (WreckT < 0.f)
	{
		if (Econ && Econ->IsWreckUnlocked())
		{
			WreckCountdown -= Dt;
			if (WreckCountdown <= 0.f)
			{
				WreckCountdown = FMath::FRandRange(90.f, 150.f); // only if this one sinks unopened
				SetWreckActive(true);
			}
		}
		return;
	}
	WreckT += Dt / TKLook::WreckSinkSeconds;
	if (WreckT >= 1.f)
	{
		SetWreckActive(false); // sank into the dark
		return;
	}
	// A treasure crate tumbles slowly down through the view, swaying in the current.
	const FVector Pos(-50.f, WreckY + 80.f * FMath::Sin(Time * 0.9f), CameraZ + FMath::Lerp(650.f, -650.f, WreckT));
	Wreck->SetWorldLocationAndRotation(Pos, FRotator(12.f * FMath::Sin(Time * 1.3f), Time * 20.f, 18.f * FMath::Sin(Time * 0.7f)));
	Wreck->SetWorldScale3D(FVector(0.9f, 0.6f, 0.55f));
	if (!Wreck->IsVisible())
	{
		Wreck->SetVisibility(true, true);
		Wreck->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	WreckLight->SetIntensity(TKLook::WreckCandela * (0.6f + 0.4f * FMath::Sin(Time * 3.f)));
	if (FMath::FRand() < Dt * 3.f)
	{
		SpawnBubbles(Pos, 1, 30.f);
	}
}

void ATKOceanDirector::UpdateAtmosphere(float Dt)
{
	FogFlash = FMath::Max(0.f, FogFlash - Dt * 0.6f);
	const float Depth01 = FMath::Clamp(-CameraZ / (TKLook::TierSpacing * (TKEcon::NumTiers - 1)), 0.f, 1.f);
	FLinearColor Water = FMath::Lerp(TKLook::WaterTop, TKLook::WaterDeep, Depth01);
	Water = FMath::Lerp(Water, TKLook::LavaGlow, FogFlash * 0.6f);
	Fog->SetFogInscatteringColor(Water);
	Fog->SetFogDensity(FMath::Lerp(0.02f, 0.05f, Depth01));
	Sun->SetIntensity(FMath::Lerp(TKLook::SunLuxTop, TKLook::SunLuxDeep, Depth01));
	Sun->SetLightColor(FMath::Lerp(FLinearColor(0.5f, 0.9f, 1.f), FLinearColor(0.2f, 0.3f, 0.8f), Depth01));
	Camera->PostProcessSettings.SceneFringeIntensity = IntenseEffects() ? 4.f * FogFlash : 0.f;
}

void ATKOceanDirector::Popup(const FVector& At, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->AddPopup(At, Text, Color, Scale);
	}
}

void ATKOceanDirector::AddTrauma(float Amount)
{
	Trauma = FMath::Min(1.f, Trauma + Amount);
}

void ATKOceanDirector::RefreshDrone()
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	Synth->SetDroneLayers(Econ ? Econ->GetDeepestTier() + 2 : 1); // a base hum even before the first buy
}

void ATKOceanDirector::HandlePurchased(int32 Tier, int32 Count, bool bFirstOfTier)
{
	const double Now = FPlatformTime::Seconds();
	BuyStreak = (Now - LastBuyTime < 1.2) ? BuyStreak + 1 : 0;
	LastBuyTime = Now;
	Synth->PlayBuy(Tier, BuyStreak);

	// Instance index Count-1 is not born yet this frame; use the newest visible slot instead.
	const FTKTierVisual& Vis = TierVisuals[Tier];
	const int32 Slot = FMath::Clamp(FMath::Min(Vis.Shown + Count, TKLook::PoolPerTier) - 1, 0, TKLook::PoolPerTier - 1);
	const FVector At = Vis.Base[Slot];
	SpawnBubbles(At, FMath::Clamp(3 + Count, 4, 14), 40.f);
	Popup(At, FString::Printf(TEXT("+%d"), Count), TKEcon::Tier(Tier).Color);

	if (bFirstOfTier)
	{
		Synth->PlayWhalePing();
		AddTrauma(0.3f);
		Popup(TierAnchor(Tier) + FVector(0.f, 0.f, 250.f), FString::Printf(TEXT("Neue Tiefe: %s"), TKEcon::Tier(Tier).Name), TKEcon::Tier(Tier).Color, 1.6f);
		RefreshDrone();
	}
}

void ATKOceanDirector::HandleUpgrade(int32 UpgradeId)
{
	Synth->PlayUpgrade();
	Popup(HeartLocation() + FVector(0.f, 250.f, 150.f), FString::Printf(TEXT("%s!"), UpgradeId < 0 ? TEXT("Lava-Ader") : TKEcon::Upgrade(UpgradeId).Name), FLinearColor(0.5f, 1.f, 1.f), 1.3f);
	SpawnBubbles(HeartLocation(), 12, 80.f);
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->Flash(FLinearColor(0.3f, 0.9f, 1.f), 0.15f);
	}
}

void ATKOceanDirector::HandleEruption(int32 LavaGained)
{
	Synth->PlayEruption();
	WreckCountdown = FMath::FRandRange(120.f, 240.f); // the new run's wreck comes a few minutes in
	if (const UTKEconomySubsystem* Econ = GetEconomy(); Econ && !Econ->HasUpgrade(TKEcon::Up_CurrentNet))
	{
		SetFishActive(false); // swarm upgrade lost (kept with Strömungs-Gedächtnis)
	}
	AddTrauma(1.f);
	FogFlash = 1.f;
	if (IntenseEffects())
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 0.1f); // hit stop, restored in Tick (real time)
		HitStopEndRealTime = FPlatformTime::Seconds() + 0.3;
	}
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->Flash(TKLook::LavaGlow, 0.8f);
	}
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		if (TierVisuals[Tier].Shown > 0)
		{
			SpawnBubbles(TierAnchor(Tier), 18, 500.f);
		}
	}
	if (LavaGained > 0) // 0 = called by HandleDrift, which shows its own text
	{
		Popup(HeartLocation() + FVector(0.f, 400.f, 100.f), FString::Printf(TEXT("VULKAN! +%d Lava"), LavaGained), TKLook::LavaGlow, 2.2f);
	}
	RefreshDrone();
}

void ATKOceanDirector::HandleDrift(int32 PlatesGained)
{
	HandleEruption(0); // same quake, bubbles, fog flash and swarm/wreck handling
	Synth->PlayWhalePing();
	AddTrauma(1.f);
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->Flash(FLinearColor(0.4f, 0.8f, 1.f), 0.9f);
	}
	Popup(HeartLocation() + FVector(0.f, 400.f, -60.f), FString::Printf(TEXT("KONTINENTALDRIFT! +%d Platten"), PlatesGained), FLinearColor(0.5f, 0.85f, 1.f), 2.4f);
}

void ATKOceanDirector::HandleReset()
{
	SetFishActive(false);
	SetWreckActive(false);
	RefreshDrone();
}

void ATKOceanDirector::HandleRelicFound(int32 RelicId)
{
	const FVector At = Wreck->GetComponentLocation();
	Synth->PlayUpgrade();
	Synth->PlayWhalePing();
	AddTrauma(0.35f);
	SpawnBubbles(At, 30, 160.f);
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->Flash(TKLook::RelicGlow, 0.35f);
	}
	const TKEcon::FRelicDef& Def = TKEcon::Relic(RelicId);
	Popup(At, FString::Printf(TEXT("FUND: %s"), Def.Name), TKLook::RelicGlow, 1.8f);
	Popup(At + FVector(0.f, 0.f, -90.f), Def.Desc, TKLook::RelicGlow);
}

void ATKOceanDirector::HandleWreckClicked(UPrimitiveComponent* /*TouchedComponent*/, FKey /*ButtonPressed*/)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || WreckT < 0.f)
	{
		return;
	}
	Econ->OpenWreck(); // effects run in HandleRelicFound
	SetWreckActive(false);
}

void ATKOceanDirector::HandleHeartClicked(UPrimitiveComponent* /*TouchedComponent*/, FKey /*ButtonPressed*/)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return;
	}
	const double Gain = Econ->ClickHeart();
	Synth->PlayHeart();
	HeartPunch = 1.f;
	HeartGlow = 1.f;
	SpawnBubbles(HeartLocation(), 5, 60.f);
	Popup(HeartLocation() + FVector(0.f, 0.f, 90.f), TEXT("+") + TKEcon::FormatNumber(Gain), TKLook::HeartColor);
}

void ATKOceanDirector::HandleFishClicked(UPrimitiveComponent* /*TouchedComponent*/, FKey /*ButtonPressed*/)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || FishT < 0.f)
	{
		return;
	}
	const FVector At = Fish->GetComponentLocation();
	const double Gain = Econ->CatchSwarm();
	if (Gain <= 0.0)
	{
		SetFishActive(false);
		return;
	}
	SetFishActive(false);
	Synth->PlaySwarm();
	AddTrauma(0.2f);
	SpawnBubbles(At, 20, 120.f);
	Popup(At, FString::Printf(TEXT("RAUSCH x%.0f!"), UTKEconomySubsystem::RauschMult), TKLook::FishColor, 1.8f);
	Popup(At + FVector(0.f, 0.f, -80.f), TEXT("+") + TKEcon::FormatNumber(Gain), TKLook::FishColor);
}
