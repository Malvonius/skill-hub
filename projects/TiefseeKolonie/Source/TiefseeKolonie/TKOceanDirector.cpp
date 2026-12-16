#include "TKOceanDirector.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "TKCatch.h"
#include "TKEconomySubsystem.h"
#include "TKHUD.h"
#include "TKPlayerController.h"
#include "TKSynth.h"
#include "TiefseeKolonie.h"

namespace TKLook
{
	// All visual tuning in one place. Art direction "bioluminescent abyss": a dark teal world, light
	// only from living things; each colony tier owns one neon color, gold = treasure, orange = lava,
	// ice blue = tectonics.
	constexpr float StationRadius = 1500.f;  // ring of colony stations around the heart
	constexpr float SwarmRadius = 520.f;     // creatures swim this far around their station
	constexpr int32 PoolPerTier = 40;        // creatures shown per tier (more owned only add light)
	constexpr int32 SnowCount = 260;
	constexpr int32 BubbleCount = 128;
	constexpr int32 RockCount = 60;
	constexpr int32 WallRockCount = 40;
	constexpr int32 KelpCount = 110;
	constexpr int32 OrbCount = 8;
	constexpr float OrbPickupRadius = 120.f;
	constexpr float ExposureBias = 0.f;      // raise if the scene is too dark on your monitor
	constexpr float SunLuxTop = 6.f;
	constexpr float SunLuxDeep = 0.6f;
	constexpr float TierLightCandela = 600.f;
	constexpr float HeartCandela = 400.f;
	constexpr float FishCandela = 500.f;
	constexpr float FishSwimSeconds = 11.f;
	constexpr float WreckSinkSeconds = 9.f;
	constexpr float WreckRestSeconds = 60.f;
	constexpr float WreckCandela = 900.f;
	constexpr float SignRefresh = 0.25f;
	const FLinearColor WaterTop(0.02f, 0.10f, 0.13f);
	const FLinearColor WaterDeep(0.004f, 0.010f, 0.035f);
	const FLinearColor Sand(0.05f, 0.07f, 0.08f);
	const FLinearColor Basalt(0.035f, 0.03f, 0.04f);
	const FLinearColor KelpColor(0.03f, 0.18f, 0.12f);
	const FLinearColor LavaGlow(1.f, 0.28f, 0.05f);
	const FLinearColor PlateBlue(0.45f, 0.75f, 1.f);
	const FLinearColor HeartColor(1.f, 0.3f, 0.7f);
	const FLinearColor FishColor(1.f, 0.78f, 0.15f);
	const FLinearColor WreckColor(0.35f, 0.22f, 0.10f);
	const FLinearColor RelicGlow(0.55f, 1.f, 0.75f);
	const FLinearColor OrbColor(0.35f, 1.f, 0.95f);
	const FLinearColor Muted(0.45f, 0.52f, 0.58f);
	const FLinearColor Dark(0.05f, 0.06f, 0.07f);
	// Atlantis: pale sea-worn marble, orichalcum (copper gold) domes, cyan runes
	const FLinearColor Marble(0.17f, 0.2f, 0.21f);
	const FLinearColor Orichalcum(0.6f, 0.38f, 0.16f);
	const FLinearColor RuneCyan(0.2f, 0.85f, 1.f);
	const FVector TempleSpot(3000.f, 2900.f, 0.f);      // north-east, free quadrant
	const FVector ColonnadeSpot(-2700.f, -2600.f, 0.f); // south-west, free quadrant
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

	PostFX = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostFX"));
	PostFX->SetupAttachment(Root);
	PostFX->bUnbound = true; // the whole world, wherever the diver walks
	FPostProcessSettings& PP = PostFX->Settings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = TKLook::ExposureBias;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = 1.6f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.75f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.f;

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetRelativeRotation(FRotator(-65.f, 10.f, 0.f));
	Sun->SetIntensity(TKLook::SunLuxTop);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);

	Synth = CreateDefaultSubobject<UTKSynth>(TEXT("Synth"));
	Synth->SetupAttachment(Root);
	Synth->SetAutoActivate(false);

	Floor = MakePart(TEXT("Floor"), CubeMesh, true);
	HeartBase = MakePart(TEXT("HeartBase"), CylinderMesh, true);
	Heart = MakePart(TEXT("Heart"), SphereMesh, true);
	Fish = MakePart(TEXT("Fish"), SphereMesh, true);
	Wreck = MakePart(TEXT("Wreck"), CubeMesh, true);
	Volcano = MakePart(TEXT("Volcano"), ConeMesh, true);
	Vent = MakePart(TEXT("Vent"), CylinderMesh, true);
	Monolith = MakePart(TEXT("Monolith"), CubeMesh, true);
	Merfolk = MakePart(TEXT("Merfolk"), SphereMesh, false);      // looks only: the mesh has no simple collision
	MerfolkHit = MakePart(TEXT("MerfolkHit"), CylinderMesh, true); // invisible body the use-trace hits
	MerfolkHit->SetHiddenInGame(true);

	auto MakeLight = [this](const TCHAR* Name, USceneComponent* Parent, float Radius, const FLinearColor& Color)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetupAttachment(Parent);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetAttenuationRadius(Radius);
		Light->SetCastShadows(false);
		Light->SetLightColor(Color);
		Light->SetIntensity(0.f);
		return Light;
	};
	HeartLight = MakeLight(TEXT("HeartLight"), Heart, 1600.f, TKLook::HeartColor);
	FishLight = MakeLight(TEXT("FishLight"), Fish, 900.f, TKLook::FishColor);
	WreckLight = MakeLight(TEXT("WreckLight"), Wreck, 2200.f, TKLook::RelicGlow);
	VentLight = MakeLight(TEXT("VentLight"), Root, 2200.f, TKLook::LavaGlow);
	CraterLight = MakeLight(TEXT("CraterLight"), Root, 4000.f, TKLook::LavaGlow);
	MonolithLight = MakeLight(TEXT("MonolithLight"), Root, 2400.f, TKLook::PlateBlue);

	auto MakeSign = [this](const TCHAR* Name)
	{
		UTextRenderComponent* Sign = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Sign->SetMobility(EComponentMobility::Movable);
		Sign->SetupAttachment(Root);
		Sign->SetHorizontalAlignment(EHTA_Center);
		Sign->SetVerticalAlignment(EVRTA_TextBottom);
		Sign->SetWorldSize(34.f);
		Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sign->SetCastShadow(false);
		return Sign;
	};
	VentSign = MakeSign(TEXT("VentSign"));
	MonolithSign = MakeSign(TEXT("MonolithSign"));

	auto MakeIsm = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Pool = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Pool->SetMobility(EComponentMobility::Movable);
		Pool->SetupAttachment(Root);
		return Pool;
	};
	SnowPool = MakeIsm(TEXT("Snow"));
	BubblePool = MakeIsm(TEXT("Bubbles"));
	RockPool = MakeIsm(TEXT("Rocks"));
	KelpPool = MakeIsm(TEXT("Kelp"));
	OrbPool = MakeIsm(TEXT("Orbs"));
	StonePool = MakeIsm(TEXT("AtlantisStone"));
	ColumnPool = MakeIsm(TEXT("AtlantisColumns"));
	DomePool = MakeIsm(TEXT("AtlantisDomes"));
	SpirePool = MakeIsm(TEXT("AtlantisSpires"));
	RunePool = MakeIsm(TEXT("AtlantisRunes"));
	TowerPool = MakeIsm(TEXT("AtlantisTowers"));
	HousePool = MakeIsm(TEXT("AtlantisHouses"));
	RelicPool = MakeIsm(TEXT("RelicShrine"));
	TempleLight = MakeLight(TEXT("TempleLight"), Root, 3500.f, TKLook::RuneCyan);
	SpeckPool = MakeIsm(TEXT("CatchPlankton"));
	BellPool = MakeIsm(TEXT("CatchJellyBells"));
	GoldBellPool = MakeIsm(TEXT("CatchGoldBells"));
	TentaclePool = MakeIsm(TEXT("CatchTentacles"));
	FishBodyPool = MakeIsm(TEXT("CatchFishBodies"));
	FishTailPool = MakeIsm(TEXT("CatchFishTails"));
	LurePool = MakeIsm(TEXT("CatchLures"));
	DronePool = MakeIsm(TEXT("CatchDrones"));
	DroneNetPool = MakeIsm(TEXT("CatchDroneNets"));
	FieldPostPool = MakeIsm(TEXT("CatchFieldPosts"));
	FieldDotPool = MakeIsm(TEXT("CatchFieldDots"));
	SafeDotPool = MakeIsm(TEXT("SafeZoneDots"));
	FieldBeamPool = MakeIsm(TEXT("CatchFieldBeam"));
	PathDotPool = MakeIsm(TEXT("PathDots"));
	PathArrowPool = MakeIsm(TEXT("PathArrows"));
	BossPool = MakeIsm(TEXT("BossBody"));
	BossArmPool = MakeIsm(TEXT("BossArms"));
	HeartTentaclePool = MakeIsm(TEXT("HeartTentacles"));
	HeartOrganPool = MakeIsm(TEXT("HeartOrgans"));
	HeartInner = MakePart(TEXT("HeartInner"), SphereMesh, false);
	FieldLight = MakeLight(TEXT("FieldLight"), Root, 2600.f, TKLook::OrbColor);
	FieldSign = MakeSign(TEXT("FieldSign"));
	StarCatchPool = MakeIsm(TEXT("CatchStarfish"));
	CrabCatchPool = MakeIsm(TEXT("CatchCrabs"));
	ReefCatchPool = MakeIsm(TEXT("CatchReefFish"));
	DecoFishPool = MakeIsm(TEXT("DecoFish"));
	CrabPool = MakeIsm(TEXT("DecoCrabs"));
	for (int32 i = 0; i < NumPlantKinds; ++i)
	{
		PlantPools.Add(MakeIsm(*FString::Printf(TEXT("DecoPlants%d"), i)));
	}

	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		TierPools.Add(MakeIsm(*FString::Printf(TEXT("TierPool%d"), Tier)));
		TierLights.Add(MakeLight(*FString::Printf(TEXT("TierLight%d"), Tier), Root, 2200.f, TKEcon::Tier(Tier).Color));
		StationBases.Add(MakePart(*FString::Printf(TEXT("StationBase%d"), Tier), CylinderMesh, true));
		Terminals.Add(MakePart(*FString::Printf(TEXT("Terminal%d"), Tier), CubeMesh, true));
		Signs.Add(MakeSign(*FString::Printf(TEXT("Sign%d"), Tier)));
	}
}

UStaticMeshComponent* ATKOceanDirector::MakePart(const TCHAR* Name, UStaticMesh* Mesh, bool bCollide)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(Root);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	return Part;
}

UMaterialInstanceDynamic* ATKOceanDirector::MakeColor(const FLinearColor& Color, float Glow)
{
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(NeonMaterial ? NeonMaterial.Get() : BaseMaterial.Get(), this);
	if (Mid)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Glow"), Glow); // ignored by the engine's basic material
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

FTransform ATKOceanDirector::PlayerStartTransform()
{
	return FTransform(FRotator::ZeroRotator, FVector(-750.f, 0.f, 110.f));
}

FVector ATKOceanDirector::StationAnchor(int32 Tier)
{
	// Clockwise ring seen from the spawn: krill front-left, the deepest station right behind you.
	const float Angle = FMath::DegreesToRadians(135.f - 45.f * Tier);
	return FVector(TKLook::StationRadius * FMath::Cos(Angle), TKLook::StationRadius * FMath::Sin(Angle), 0.f);
}

FVector ATKOceanDirector::HeartLocation() { return FVector(0.f, 0.f, 240.f); }
bool ATKOceanDirector::IsInSafeZone(const FVector& At) { return FVector::DistSquared2D(At, HeartLocation()) < FMath::Square(SafeZoneRadius); }
FVector ATKOceanDirector::VolcanoLocation() { return FVector(3300.f, -2500.f, 500.f); }
FVector ATKOceanDirector::VentLocation() { return FVector(2550.f, -1930.f, 90.f); }
FVector ATKOceanDirector::MonolithLocation() { return FVector(-3200.f, 2500.f, 400.f); }

bool ATKOceanDirector::IsOpenFloor(const FVector& P)
{
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		if (FVector::Dist2D(P, StationAnchor(Tier)) < 800.f)
		{
			return false;
		}
	}
	return FVector::Dist2D(P, VolcanoLocation()) > 1500.f && FVector::Dist2D(P, MonolithLocation()) > 700.f
		&& FVector::Dist2D(P, TKLook::TempleSpot) > 1500.f && FVector::Dist2D(P, TKLook::ColonnadeSpot) > 1500.f
		&& FMath::Abs(P.Size2D() - 1050.f) > 120.f // keep the plaza's rune column ring clear
		&& FVector::Dist2D(P, PlayerStartTransform().GetLocation()) > 500.f && P.Size2D() > 700.f
		&& FVector::Dist2D(P, CatchFieldCenter(MaxTerritory())) > CatchFieldRadius(MaxTerritory()) + 200.f // room for the net to grow
		&& FMath::PointDistToSegment(FVector(P.X, P.Y, 0.f), PathStart(), PathEnd()) > 350.f // the path to the field stays clear
		&& FVector::Dist2D(P, MerfolkLocation()) > 300.f;
}

void ATKOceanDirector::BuildGround()
{
	Floor->SetWorldLocation(FVector(0.f, 0.f, -50.f));
	Floor->SetWorldScale3D(FVector(140.f, 140.f, 1.f));
	FloorMid = MakeColor(TKLook::Sand); // tinted per world in UpdateWorldLook
	Floor->SetMaterial(0, FloorMid);

	HeartBase->SetWorldLocation(FVector(0.f, 0.f, 30.f));
	HeartBase->SetWorldScale3D(FVector(2.6f, 2.6f, 0.6f));
	HeartBase->SetMaterial(0, MakeColor(TKLook::Basalt));

	// Rocks: scattered boulders, then a ring of cliffs that closes the arena in the fog.
	MakePool(RockPool, SphereMesh, TKLook::RockCount + TKLook::WallRockCount, true);
	RockPool->SetMaterial(0, MakeColor(TKLook::Basalt));
	FRandomStream Rng(42);
	for (int32 i = 0; i < TKLook::RockCount + TKLook::WallRockCount; ++i)
	{
		const bool bWall = i >= TKLook::RockCount;
		FVector P;
		int32 Tries = 0;
		do
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float R = bWall ? Rng.FRandRange(5400.f, 6000.f) : Rng.FRandRange(1000.f, 4800.f);
			P = FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.f);
		} while (!bWall && !IsOpenFloor(P) && ++Tries < 20);
		const FVector Scale = bWall
			? FVector(Rng.FRandRange(8.f, 14.f), Rng.FRandRange(8.f, 14.f), Rng.FRandRange(6.f, 12.f))
			: FVector(Rng.FRandRange(1.2f, 4.f), Rng.FRandRange(1.2f, 4.f), Rng.FRandRange(0.6f, 2.5f));
		RockPool->UpdateInstanceTransform(i, FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), P, Scale), true, false, true);
	}
	RockPool->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	RockPool->MarkRenderStateDirty();

	MakePool(KelpPool, CylinderMesh, TKLook::KelpCount, false)->SetMaterial(0, MakeColor(TKLook::KelpColor, 0.4f));
	Kelp.SetNum(TKLook::KelpCount);
	for (FTKKelp& K : Kelp)
	{
		int32 Tries = 0;
		do
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float R = Rng.FRandRange(600.f, 5200.f);
			K.Base = FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.f);
		} while (!IsOpenFloor(K.Base) && ++Tries < 20);
		K.Height = Rng.FRandRange(2.f, 7.f);
		K.Phase = Rng.FRandRange(0.f, 2.f * PI);
	}
}

void ATKOceanDirector::BuildStations()
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	// Creature shapes per tier, chosen to read differently at a glance.
	UStaticMesh* TierMesh[TKEcon::NumTiers] = { ConeMesh.Get(), SphereMesh.Get(), CylinderMesh.Get(), ConeMesh.Get(), CubeMesh.Get(), SphereMesh.Get(), CylinderMesh.Get(), SphereMesh.Get() };
	TierVisuals.SetNum(TKEcon::NumTiers);
	TerminalMids.SetNum(TKEcon::NumTiers);
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		const FVector Anchor = StationAnchor(Tier);
		const FLinearColor Color = TKEcon::Tier(Tier).Color;
		const float FaceHeart = (FVector::ZeroVector - Anchor).Rotation().Yaw;

		StationBases[Tier]->SetWorldLocation(Anchor + FVector(0.f, 0.f, 20.f));
		StationBases[Tier]->SetWorldScale3D(FVector(3.2f, 3.2f, 0.4f));
		StationBases[Tier]->SetMaterial(0, MakeColor(TKLook::Basalt));

		// The terminal: a slanted console facing the heart, glowing in the tier's color.
		Terminals[Tier]->SetWorldLocationAndRotation(Anchor + FVector(0.f, 0.f, 90.f), FRotator(-15.f, FaceHeart, 0.f));
		TerminalMids[Tier] = MakeColor(Color, 0.f);
		Terminals[Tier]->SetMaterial(0, TerminalMids[Tier]);

		Signs[Tier]->SetWorldLocation(Anchor + FVector(0.f, 0.f, 260.f));

		UInstancedStaticMeshComponent* Pool = TierPools[Tier];
		Pool->SetStaticMesh(TierMesh[Tier]);
		Pool->SetMaterial(0, MakeColor(Color * 0.6f, 1.5f));
		Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pool->ClearInstances();
		FTKTierVisual& Vis = TierVisuals[Tier];
		FRandomStream Rng(1000 + Tier);
		const bool bOnFloor = Tier == 2 || Tier == 4;
		for (int32 i = 0; i < TKLook::PoolPerTier; ++i)
		{
			// Around the station, kept off the console so the player can always reach it.
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float R = Rng.FRandRange(200.f, TKLook::SwarmRadius);
			const float Z = bOnFloor ? 30.f : Rng.FRandRange(160.f, 520.f);
			Vis.Base.Add(Anchor + FVector(R * FMath::Cos(A), R * FMath::Sin(A), Z));
			Vis.Phase.Add(Rng.FRandRange(0.f, 2.f * PI));
			Vis.BornTime.Add(-100.f);
			Pool->AddInstance(FTransform(FQuat::Identity, Vis.Base.Last(), FVector::ZeroVector));
		}
		Vis.Shown = Econ ? FMath::Min(Econ->GetState().Owned[Tier], TKLook::PoolPerTier) : 0; // loaded save: no pop-in storm
		TierLights[Tier]->SetWorldLocation(Anchor + FVector(0.f, 0.f, 380.f));
	}
}

void ATKOceanDirector::BuildLandmarks()
{
	Heart->SetMaterial(0, MakeColor(TKLook::HeartColor, 3.f));

	Fish->SetMaterial(0, MakeColor(TKLook::FishColor, 4.f));
	SetFishActive(false);

	Wreck->SetMaterial(0, MakeColor(TKLook::WreckColor, 0.3f));
	SetWreckActive(false);

	Volcano->SetWorldLocation(VolcanoLocation());
	Volcano->SetWorldScale3D(FVector(18.f, 18.f, 10.f));
	Volcano->SetMaterial(0, MakeColor(TKLook::Basalt));
	Vent->SetWorldLocation(VentLocation());
	VentMid = MakeColor(TKLook::LavaGlow * 0.4f, 0.f);
	Vent->SetMaterial(0, VentMid);
	VentLight->SetWorldLocation(VentLocation() + FVector(0.f, 0.f, 220.f));
	CraterLight->SetWorldLocation(VolcanoLocation() + FVector(0.f, 0.f, 560.f));
	VentSign->SetWorldLocation(VentLocation() + FVector(0.f, 0.f, 220.f));

	Monolith->SetWorldLocation(MonolithLocation());
	MonolithMid = MakeColor(TKLook::PlateBlue * 0.3f, 0.f);
	Monolith->SetMaterial(0, MonolithMid);
	MonolithLight->SetWorldLocation(MonolithLocation() + FVector(-300.f, 300.f, 200.f));
	MonolithSign->SetWorldLocation(MonolithLocation() + FVector(-260.f, 260.f, 480.f));

	MakePool(SnowPool, SphereMesh, TKLook::SnowCount, false)->SetMaterial(0, MakeColor(FLinearColor(0.55f, 0.85f, 1.f), 2.f));
	MakePool(BubblePool, SphereMesh, TKLook::BubbleCount, false)->SetMaterial(0, MakeColor(FLinearColor(0.7f, 0.95f, 1.f), 0.5f));
	MakePool(OrbPool, SphereMesh, TKLook::OrbCount, false)->SetMaterial(0, MakeColor(TKLook::OrbColor, 6.f));
	FRandomStream SnowRng(7);
	Snow.SetNum(TKLook::SnowCount);
	for (FTKMote& M : Snow)
	{
		M.Offset = FVector(SnowRng.FRandRange(-1600.f, 1600.f), SnowRng.FRandRange(-1600.f, 1600.f), SnowRng.FRandRange(0.f, 1400.f));
		M.Speed = SnowRng.FRandRange(15.f, 45.f);
		M.Phase = SnowRng.FRandRange(0.f, 2.f * PI);
		M.Scale = SnowRng.FRandRange(0.02f, 0.05f);
	}
	Bubbles.SetNum(TKLook::BubbleCount);
	Orbs.SetNum(TKLook::OrbCount);
}

void ATKOceanDirector::BuildAtlantis()
{
	// The colony grows in the ruins of a sunken city. All static: built once, only the runes pulse.
	auto Prep = [](UInstancedStaticMeshComponent* Pool, UStaticMesh* Mesh, bool bCollide, UMaterialInstanceDynamic* Mid)
	{
		Pool->SetStaticMesh(Mesh);
		Pool->ClearInstances();
		Pool->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		Pool->SetCastShadow(bCollide);
		Pool->SetMaterial(0, Mid);
	};
	// Blender kit (Tools/Blender/make_atlantis_kit.py): same 1 m centred box as the basic shapes, so every Put below
	// fits either. Missing kit assets fall back to the basic shapes.
	UMaterialInterface* VertexMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKVertex.M_TKVertex"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto Kit = [VertexMat](const TCHAR* Path) { return VertexMat ? LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr; };
	auto Tint = [this, VertexMat](UStaticMesh* KitMesh, const FLinearColor& Color, float Glow = 0.f)
	{
		if (!KitMesh)
		{
			return MakeColor(Color, Glow);
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(VertexMat, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
		return Mid;
	};
	UStaticMesh* KitStone = Kit(TEXT("/Game/Props/SM_StoneBlock.SM_StoneBlock"));
	UStaticMesh* KitColumn = Kit(TEXT("/Game/Props/SM_FlutedColumn.SM_FlutedColumn"));
	UStaticMesh* KitDome = Kit(TEXT("/Game/Props/SM_Dome.SM_Dome"));
	UStaticMesh* KitSpire = Kit(TEXT("/Game/Props/SM_Spire.SM_Spire"));
	UStaticMesh* KitTower = Kit(TEXT("/Game/Props/SM_Tower.SM_Tower"));
	UStaticMesh* KitHouse = Kit(TEXT("/Game/Props/SM_House.SM_House"));
	Prep(StonePool, KitStone ? KitStone : CubeMesh.Get(), true, Tint(KitStone, TKLook::Marble));
	Prep(ColumnPool, KitColumn ? KitColumn : CylinderMesh.Get(), true, Tint(KitColumn, TKLook::Marble));
	Prep(DomePool, KitDome ? KitDome : SphereMesh.Get(), true, Tint(KitDome, TKLook::Orichalcum, 0.3f));
	Prep(SpirePool, KitSpire ? KitSpire : ConeMesh.Get(), false, Tint(KitSpire, TKLook::Marble * 0.8f));
	Prep(TowerPool, KitTower ? KitTower : CylinderMesh.Get(), true, Tint(KitTower, TKLook::Marble));
	Prep(HousePool, KitHouse ? KitHouse : CubeMesh.Get(), true, Tint(KitHouse, TKLook::Marble));
	const float DomeLift = KitDome ? 135.f : 0.f; // the kit dome stands on its drum; the sphere sank half into the roof
	RuneMid = MakeColor(TKLook::RuneCyan, 3.f);
	Prep(RunePool, CubeMesh, false, RuneMid);

	// Basic shapes are 100 cm and centered: Size is in cm, Center is the middle of the part.
	auto Put = [](UInstancedStaticMeshComponent* Pool, const FVector& Center, const FVector& Size, float Yaw = 0.f, float Pitch = 0.f)
	{
		Pool->AddInstance(FTransform(FRotator(Pitch, Yaw, 0.f), Center, Size / 100.f));
	};
	auto Column = [&](const FVector& Foot, float Height, float Radius, bool bRune)
	{
		Put(StonePool, Foot + FVector(0.f, 0.f, 10.f), FVector(Radius * 2.6f, Radius * 2.6f, 20.f));
		Put(ColumnPool, Foot + FVector(0.f, 0.f, 20.f + Height * 0.5f), FVector(Radius * 2.f, Radius * 2.f, Height));
		Put(StonePool, Foot + FVector(0.f, 0.f, 30.f + Height), FVector(Radius * 2.8f, Radius * 2.8f, 20.f));
		if (bRune)
		{
			Put(RunePool, Foot + FVector(0.f, 0.f, 20.f + Height * 0.62f), FVector(Radius * 2.15f, Radius * 2.15f, 8.f)); // glowing band
		}
	};
	FRandomStream Rng(77);

	// 1. Heart plaza: three rings of worn slabs, then 16 rune columns (never in line with a station).
	for (int32 Ring = 0; Ring < 3; ++Ring)
	{
		const int32 Count = 10 + Ring * 8;
		const float R = 300.f + Ring * 260.f;
		for (int32 i = 0; i < Count; ++i)
		{
			const float A = 2.f * PI * i / Count + Ring * 0.2f;
			Put(StonePool, FVector(R * FMath::Cos(A), R * FMath::Sin(A), 2.f), FVector(240.f, 2.f * PI * R / Count * 0.92f, 4.f + Rng.FRandRange(0.f, 2.f)), FMath::RadiansToDegrees(A));
		}
	}
	for (int32 i = 0; i < 16; ++i)
	{
		const float A = FMath::DegreesToRadians(11.25f + 22.5f * i);
		Column(FVector(1050.f * FMath::Cos(A), 1050.f * FMath::Sin(A), 0.f), i % 3 == 0 ? 180.f : 340.f, 28.f, i % 3 != 0);
	}

	// 2. Temple of the deep (north-east): stepped platform, a stair toward the heart, 8 columns, roof, dome, spire.
	const FVector T = TKLook::TempleSpot;
	for (int32 Level = 0; Level < 3; ++Level)
	{
		const float Half = 700.f - 150.f * Level;
		Put(StonePool, T + FVector(0.f, 0.f, 40.f + 80.f * Level), FVector(2.f * Half, 2.f * Half, 80.f));
	}
	const FVector ToHeart = (-T).GetSafeNormal2D();
	const float StairYaw = ToHeart.Rotation().Yaw;
	for (int32 Step = 0; Step < 6; ++Step) // 40 cm steps: walkable without jumping
	{
		const float Outer = 1030.f - 60.f * Step;
		const float Height = 40.f * (Step + 1);
		Put(StonePool, T + ToHeart * (400.f + Outer) * 0.5f + FVector(0.f, 0.f, Height * 0.5f), FVector(Outer - 400.f, 340.f, Height), StairYaw);
	}
	for (int32 i = 0; i < 8; ++i)
	{
		const float A = 2.f * PI * i / 8.f + PI / 8.f;
		Column(T + FVector(300.f * FMath::Cos(A), 300.f * FMath::Sin(A), 240.f), 380.f, 30.f, true);
	}
	Put(RunePool, T + FVector(0.f, 0.f, 652.f), FVector(700.f, 700.f, 6.f)); // glowing ceiling
	Put(StonePool, T + FVector(0.f, 0.f, 680.f), FVector(780.f, 780.f, 50.f));
	Put(DomePool, T + FVector(0.f, 0.f, 760.f + DomeLift), FVector(560.f, 560.f, 380.f));
	Put(SpirePool, T + FVector(0.f, 0.f, 1080.f + DomeLift), FVector(70.f, 70.f, 320.f));
	TempleLight->SetWorldLocation(T + FVector(0.f, 0.f, 450.f));
	// Relic shrine: one pedestal per find inside the colonnade; RelicPool shows the found ones (UpdateAtlantis).
	MakePool(RelicPool, SphereMesh, TKEcon::NumRelics, false)->SetMaterial(0, MakeColor(TKLook::RelicGlow, 5.f));
	for (int32 i = 0; i < TKEcon::NumRelics; ++i)
	{
		const float A = 2.f * PI * i / TKEcon::NumRelics;
		Put(StonePool, T + FVector(150.f * FMath::Cos(A), 150.f * FMath::Sin(A), 285.f), FVector(50.f, 50.f, 90.f), FMath::RadiansToDegrees(A));
	}

	// 3. Avenue of columns (south-west): two rows leading toward the heart, half of them broken or fallen,
	//    a gate at the far end and a statue of the old sea king.
	const FVector C = TKLook::ColonnadeSpot;
	const FVector Axis = (-C).GetSafeNormal2D();
	const FVector Side(-Axis.Y, Axis.X, 0.f);
	const float AxisYaw = Axis.Rotation().Yaw;
	for (int32 Row = -1; Row <= 1; Row += 2)
	{
		for (int32 i = 0; i < 6; ++i)
		{
			const FVector Foot = C + Axis * (-900.f + 360.f * i) + Side * (260.f * Row);
			const int32 Kind = Rng.RandRange(0, 5);
			if (Kind == 0) // fallen: shaft lies next to its base
			{
				Put(StonePool, Foot + FVector(0.f, 0.f, 10.f), FVector(70.f, 70.f, 20.f));
				Put(ColumnPool, Foot + Side * (Row * 90.f) + Axis * 140.f + FVector(0.f, 0.f, 26.f), FVector(52.f, 52.f, 300.f), AxisYaw + Rng.FRandRange(-25.f, 25.f), 90.f);
			}
			else
			{
				Column(Foot, Kind <= 2 ? Rng.FRandRange(100.f, 220.f) : 400.f, 26.f, Kind == 5);
			}
		}
	}
	const FVector Gate = C + Axis * -1150.f;
	for (int32 Row = -1; Row <= 1; Row += 2)
	{
		Column(Gate + Side * (230.f * Row), 520.f, 36.f, true);
	}
	Put(StonePool, Gate + FVector(0.f, 0.f, 590.f), FVector(80.f, 600.f, 60.f), AxisYaw);
	Put(RunePool, Gate + FVector(0.f, 0.f, 560.f), FVector(84.f, 420.f, 8.f), AxisYaw);
	const FVector Statue = C + Axis * 1250.f;
	Put(StonePool, Statue + FVector(0.f, 0.f, 60.f), FVector(160.f, 160.f, 120.f), AxisYaw);
	Put(ColumnPool, Statue + FVector(0.f, 0.f, 260.f), FVector(80.f, 80.f, 280.f));
	Put(DomePool, Statue + FVector(0.f, 0.f, 440.f), FVector(70.f, 70.f, 80.f)); // crowned head
	Put(SpirePool, Statue + FVector(0.f, 0.f, 560.f), FVector(30.f, 30.f, 160.f)); // trident tip
	Put(RunePool, Statue + Axis * 82.f + FVector(0.f, 0.f, 60.f), FVector(4.f, 90.f, 50.f), AxisYaw); // glyph on the pedestal

	// 4. Sunken city skyline behind the cliffs: towers with lit windows, domes and spires in the fog.
	for (int32 i = 0; i < 36; ++i)
	{
		const float A = 2.f * PI * i / 36.f + Rng.FRandRange(-0.05f, 0.05f);
		const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
		const FVector Base = Dir * Rng.FRandRange(6300.f, 6900.f);
		const float Width = Rng.FRandRange(300.f, 700.f);
		const float Height = Rng.FRandRange(1300.f, 3800.f);
		Put(TowerPool, Base + FVector(0.f, 0.f, Height * 0.5f), FVector(Width, Width, Height), FMath::RadiansToDegrees(A)); // a face toward the plaza
		if (i % 3 == 0)
		{
			Put(DomePool, Base + FVector(0.f, 0.f, Height), FVector(Width * 1.1f, Width * 1.1f, Width * 0.8f));
		}
		else
		{
			Put(SpirePool, Base + FVector(0.f, 0.f, Height + Width * 0.6f), FVector(Width * 0.8f, Width * 0.8f, Width * 1.2f));
		}
		const int32 Windows = Rng.RandRange(1, 4);
		for (int32 w = 0; w < Windows; ++w) // window slits facing the plaza, so they glow through the fog
		{
			const float Z = Height * Rng.FRandRange(0.35f, 0.9f);
			Put(RunePool, Base - Dir * (Width * 0.5f) + FVector(0.f, 0.f, Z), FVector(20.f, Width * 0.25f, 60.f), FMath::RadiansToDegrees(A));
		}
	}
	for (int32 i = 0; i < 6; ++i) // giant half-buried domes far away
	{
		const float A = 2.f * PI * (i + 0.5f) / 6.f;
		Put(DomePool, FVector(7600.f * FMath::Cos(A), 7600.f * FMath::Sin(A), 0.f), FVector(2600.f, 2600.f, 1800.f));
	}
	// 5. Temple houses: a small quarter of the old city between the temple and the avenue, facing the heart.
	if (KitHouse)
	{
		TArray<FVector> Houses;
		for (int32 Tries = 0; Houses.Num() < 8 && Tries < 400; ++Tries)
		{
			const FVector Near = Tries % 2 ? T : C;
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const FVector P = Near + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Rng.FRandRange(1700.f, 2500.f);
			bool bFree = P.Size2D() > 1900.f && P.Size2D() < 5000.f && FVector::Dist2D(P, CatchFieldCenter(MaxTerritory())) > CatchFieldRadius(MaxTerritory()) + 700.f
				&& FVector::Dist2D(P, PlayerStartTransform().GetLocation()) > 1200.f;
			for (int32 Tier = 0; bFree && Tier < TKEcon::NumTiers; ++Tier)
			{
				bFree = FVector::Dist2D(P, StationAnchor(Tier)) > 1100.f;
			}
			for (const FVector& Other : Houses)
			{
				bFree = bFree && FVector::Dist2D(P, Other) > 1000.f;
			}
			if (bFree)
			{
				Houses.Add(P);
				const FVector Size(Rng.FRandRange(700.f, 1000.f), Rng.FRandRange(500.f, 700.f), Rng.FRandRange(450.f, 600.f));
				Put(HousePool, P + FVector(0.f, 0.f, Size.Z * 0.5f), Size, (-P).Rotation().Yaw);
			}
		}
	}
	StonePool->MarkRenderStateDirty();
}

void ATKOceanDirector::UpdateAtlantis(float Time)
{
	// The old runes wake as the colony grows deeper.
	const UTKEconomySubsystem* Econ = GetEconomy();
	const float Wake = 1.f + 0.6f * (Econ ? FMath::Max(0, Econ->GetDeepestTier() + 1) : 0);
	const float Pulse = 0.8f + 0.2f * FMath::Sin(Time * 1.2f);
	if (RuneMid)
	{
		RuneMid->SetScalarParameterValue(TEXT("Glow"), Wake * Pulse * 1.5f);
	}
	TempleLight->SetIntensity(250.f * Wake * Pulse);

	for (int32 i = 0; i < TKEcon::NumRelics; ++i)
	{
		const float A = 2.f * PI * i / TKEcon::NumRelics;
		const FVector Pos = TKLook::TempleSpot + FVector(150.f * FMath::Cos(A), 150.f * FMath::Sin(A), 360.f + 8.f * FMath::Sin(Time * 1.5f + i));
		const float Scale = Econ && Econ->HasRelic(i) ? 0.3f : 0.f;
		RelicPool->UpdateInstanceTransform(i, FTransform(FRotator(0.f, Time * 40.f, 0.f), Pos, FVector(Scale)), true, false, true);
	}
	RelicPool->MarkRenderStateDirty();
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

	// Optional glowing material from Content/Python/init_unreal.py; the basic material works too.
	NeonMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKNeon.M_TKNeon"), nullptr, LOAD_NoWarn | LOAD_Quiet);

	BuildGround();
	BuildStations();
	BuildLandmarks();
	BuildAtlantis();
	BuildCatchField();
	BuildDecor();

	Fog->SetVolumetricFog(true);
	Fog->SetFogHeightFalloff(0.0004f);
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

float ATKOceanDirector::GetShake() const
{
	return IntenseEffects() ? Trauma * Trauma : 0.f;
}

FVector ATKOceanDirector::PlayerLocation() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	return Pawn ? Pawn->GetActorLocation() : PlayerStartTransform().GetLocation();
}

int32 ATKOceanDirector::TerminalIndex(const UPrimitiveComponent* Comp) const
{
	for (int32 Tier = 0; Tier < Terminals.Num(); ++Tier)
	{
		if (Terminals[Tier].Get() == Comp)
		{
			return Tier;
		}
	}
	return INDEX_NONE;
}

bool ATKOceanDirector::IsTerminalVisible(int32 Tier) const
{
	// Unlock gradually: a station wakes once the tier before it has a creature.
	const UTKEconomySubsystem* Econ = GetEconomy();
	return Econ && Econ->IsTierOpen(Tier)
		&& (Tier == 0 || Econ->GetState().Owned[Tier - 1] > 0 || Econ->GetState().Owned[Tier] > 0);
}

float ATKOceanDirector::HighlightScale(const UPrimitiveComponent* Comp) const
{
	return Highlighted.Get() == Comp ? 1.08f + 0.03f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.f) : 1.f;
}

bool ATKOceanDirector::DescribeTarget(const UPrimitiveComponent* Comp, int32 BuyMode, FString& OutPrompt, FLinearColor& OutColor) const
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (!Comp || !Econ)
	{
		return false;
	}
	const FTKEconomyState& S = Econ->GetState();
	if (Comp == MerfolkHit.Get())
	{
		int32 Ready = 0;
		for (int32 Gear = 0; Gear < TKCatch::NumGear; ++Gear)
		{
			Ready += Econ->IsGearOpen(Gear) && !TKCatch::IsMaxed(Gear, Econ->GetGearLevel(Gear)) && S.Cash >= Econ->GetGearCost(Gear) ? 1 : 0;
		}
		OutPrompt = Ready > 0 ? FString::Printf(TEXT("Meermensch Nerea  ·  Ausrüstungsbaum  ·  %d Upgrade%s bereit!"), Ready, Ready == 1 ? TEXT("") : TEXT("s"))
			: FString(TEXT("Meermensch Nerea  ·  Ausrüstungsbaum ansehen"));
		OutColor = FLinearColor(0.35f, 1.f, 0.85f);
		return true;
	}
	if (Comp == Heart.Get())
	{
		OutPrompt = TEXT("Herz-Qualle streicheln  ·  hier in der Safe-Zone füllt sich deine Luft");
		OutColor = TKLook::HeartColor;
		return true;
	}
	if (Comp == Fish.Get() && FishT >= 0.f)
	{
		OutPrompt = FString::Printf(TEXT("Goldschwarm fangen!  ·  RAUSCH x%.0f"), UTKEconomySubsystem::RauschMult);
		OutColor = TKLook::FishColor;
		return true;
	}
	if (Comp == Wreck.Get() && WreckT >= 0.f)
	{
		OutPrompt = TEXT("Wrack öffnen  ·  Fundstück bergen");
		OutColor = TKLook::RelicGlow;
		return true;
	}
	if (Comp == Vent.Get())
	{
		if (Econ->CanErupt())
		{
			OutPrompt = FString::Printf(TEXT("VULKAN AUSBRECHEN  ·  +%d Lava  ·  Kolonie weg, Lava bleibt"), Econ->GetLavaGainNow());
			OutColor = TKLook::LavaGlow;
		}
		else
		{
			OutPrompt = FString::Printf(TEXT("Der Vulkan schläft  ·  erwacht bei %s Plankton (jetzt %s)"),
				*TKEcon::FormatNumber(Econ->GetPlanktonForEruption()), *TKEcon::FormatNumber(S.LifetimeRun));
			OutColor = TKLook::Muted;
		}
		return true;
	}
	if (Comp == Monolith.Get() && S.Eruptions > 0)
	{
		if (Econ->CanDrift())
		{
			OutPrompt = FString::Printf(TEXT("KONTINENTE VERSCHIEBEN  ·  +%d Platten  ·  Lava und Adern starten neu"), Econ->GetPlateGainNow());
			OutColor = TKLook::PlateBlue;
		}
		else
		{
			OutPrompt = FString::Printf(TEXT("Der Monolith ruht  ·  braucht %s Lava (jetzt %s)"),
				*TKEcon::FormatNumber(TKEcon::LavaPerPlate), *TKEcon::FormatNumber(S.Lava));
			OutColor = TKLook::Muted;
		}
		return true;
	}
	const int32 Index = TerminalIndex(Comp);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	if (!IsTerminalVisible(Index))
	{
		OutPrompt = Econ->IsTierOpen(Index) ? FString(TEXT("Unbekannte Station  ·  besiedle erst die Tiefe davor")) : TKEcon::TierGateText(Index);
		OutColor = TKLook::Muted;
		return true;
	}
	const TKEcon::FTierDef& Def = TKEcon::Tier(Index);
	const int32 Owned = S.Owned[Index];
	const int32 Units = BuyMode > 0 ? BuyMode : FMath::Max(1, TKEcon::MaxAffordable(Index, Owned, S.Cash));
	const double Cost = TKEcon::BulkCost(Index, Owned, Units);
	OutPrompt = FString::Printf(TEXT("%s kaufen  x%d  ·  %s Plankton"), Def.Name, Units, *TKEcon::FormatNumber(Cost));
	if (Cost > S.Cash)
	{
		OutPrompt += FString::Printf(TEXT("  ·  noch %s"), *TKEcon::FormatNumber(Cost - S.Cash));
	}
	OutColor = Cost <= S.Cash ? Def.Color : TKLook::Muted;
	return true;
}

bool ATKOceanDirector::UseTarget(UPrimitiveComponent* Comp, int32 BuyMode)
{
	if (!Comp)
	{
		return false;
	}
	if (Comp == MerfolkHit.Get())
	{
		if (ATKPlayerController* PC = Cast<ATKPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->OpenTree();
		}
		return false;
	}
	if (Comp == Heart.Get())
	{
		UseHeart();
		return false;
	}
	if (Comp == Fish.Get())
	{
		UseFish();
		return false;
	}
	if (Comp == Wreck.Get())
	{
		UseWreck();
		return false;
	}
	if (Comp == Vent.Get())
	{
		UseVent();
		return false;
	}
	if (Comp == Monolith.Get())
	{
		UseMonolith();
		return false;
	}
	const int32 Index = TerminalIndex(Comp);
	return Index != INDEX_NONE && UseTerminal(Index, BuyMode);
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
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector P = Pawn->GetActorLocation();
		if (P.Size2D() > 5300.f)
		{
			const FVector Clamped = P.GetClampedToMaxSize2D(5300.f);
			Pawn->SetActorLocation(FVector(Clamped.X, Clamped.Y, P.Z));
		}
	}
	const float Time = GetWorld()->GetTimeSeconds();
	Trauma = FMath::Max(0.f, Trauma - DeltaSeconds * 1.5f);
	UpdateCreatures(Time);
	UpdateStations(DeltaSeconds, Time);
	UpdateKelp(Time);
	UpdateSnow(DeltaSeconds, Time);
	UpdateBubbles(DeltaSeconds);
	UpdateOrbs(DeltaSeconds, Time);
	UpdateHeart(DeltaSeconds, Time);
	UpdateCatchField(DeltaSeconds, Time);
	UpdateDecor(DeltaSeconds, Time);
	UpdateFish(DeltaSeconds, Time);
	UpdateWreck(DeltaSeconds, Time);
	UpdateLandmarks(Time);
	UpdateAtmosphere(DeltaSeconds);
	UpdateAtlantis(Time);
	if (const ATKHUD* HUD = GetTKHUD())
	{
		const float Volume = FMath::Clamp(HUD->SoundVolume, 0.f, 1.f);
		if (Volume != AppliedSoundVolume)
		{
			AppliedSoundVolume = Volume;
			Synth->SetVolumeMultiplier(Volume * Volume); // squared: feels linear to the ear
		}
	}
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
					Pos += FVector(40.f * FMath::Cos(Time * 1.3f + Ph), 60.f * FMath::Sin(Time * 1.3f + Ph), 18.f * FMath::Sin(Time * 2.1f + Ph));
					Rot = FRotator(-90.f, Time * 74.f + Ph * 57.f, 0.f);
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
				default: // cathedrals and deeper: tall spires and slow swaying giants
				{
					const float Height = 1.5f + FMath::Fmod(Ph * 7.f, 2.f);
					Pos.Z += Tier == 4 ? Height * 50.f : 30.f * FMath::Sin(Time * 0.4f + Ph);
					Rot = FRotator(0.f, Time * 6.f + Ph * 57.f, 2.f * FMath::Sin(Time * 0.7f + Ph));
					Scale = Tier == 4 ? FVector(0.5f, 0.5f, Height) : FVector(0.6f + 0.1f * Tier);
					break;
				}
				}
				T = FTransform(Rot, Pos, Scale * FMath::Max(0.f, Pop));
			}
			Pool->UpdateInstanceTransform(i, T, true, false, true);
		}
		Pool->MarkRenderStateDirty();

		const float Glow = Vis.Shown > 0 ? TKLook::TierLightCandela * (0.85f + 0.15f * FMath::Sin(Time * 1.7f + Tier)) : 0.f;
		TierLights[Tier]->SetIntensity(Glow * (0.4f + 0.6f * Vis.Shown / static_cast<float>(TKLook::PoolPerTier)));
	}
}

void ATKOceanDirector::UpdateStations(float Dt, float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return;
	}
	const FVector Player = PlayerLocation();
	SignTimer -= Dt;
	const bool bRefreshText = SignTimer <= 0.f;
	bSignsDue = bRefreshText;
	if (bRefreshText)
	{
		SignTimer = TKLook::SignRefresh;
	}
	const FTKEconomyState& S = Econ->GetState();
	for (int32 Index = 0; Index < TKEcon::NumTiers; ++Index)
	{
		const TKEcon::FTierDef& Def = TKEcon::Tier(Index);
		const bool bVisible = IsTerminalVisible(Index);
		const double Cost = TKEcon::NextCost(Index, S.Owned[Index]);
		const bool bAffordable = bVisible && Cost <= S.Cash;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 3.f + Index);
		Terminals[Index]->SetWorldScale3D(FVector(0.45f, 1.1f, 0.9f) * HighlightScale(Terminals[Index]));
		if (UMaterialInstanceDynamic* Mid = TerminalMids[Index])
		{
			Mid->SetVectorParameterValue(TEXT("Color"), bVisible ? Def.Color : TKLook::Dark);
			Mid->SetScalarParameterValue(TEXT("Glow"), !bVisible ? 0.f : bAffordable ? 4.f + 4.f * Pulse : 1.f);
		}

		UTextRenderComponent* Sign = Signs[Index];
		Sign->SetWorldRotation(FRotator(0.f, (Player - Sign->GetComponentLocation()).Rotation().Yaw, 0.f)); // billboard
		if (bRefreshText)
		{
			FString Text;
			FLinearColor Color = TKLook::Muted;
			if (!Econ->IsTierOpen(Index))
			{
				Text = TEXT("GESPERRT");
			}
			else if (!bVisible)
			{
				Text = TEXT("? ? ?");
			}
			else
			{
				Text = FString::Printf(TEXT("%s\n%d  ·  %s"), *FString(Def.Name).ToUpper(), S.Owned[Index], *TKEcon::FormatNumber(Cost));
				Color = bAffordable ? Def.Color : Def.Color * 0.55f;
			}
			Sign->SetText(FText::FromString(Text));
			Sign->SetTextRenderColor(Color.ToFColor(true));
		}
	}
}

void ATKOceanDirector::UpdateKelp(float Time)
{
	for (int32 i = 0; i < Kelp.Num(); ++i)
	{
		const FTKKelp& K = Kelp[i];
		// Cylinder pivot is its center: lift by half the height so the stalk stands on the floor.
		const FRotator Rot(6.f * FMath::Sin(Time * 0.8f + K.Phase), 0.f, 4.f * FMath::Sin(Time * 0.6f + K.Phase * 1.7f));
		const FVector Pos = K.Base + Rot.RotateVector(FVector(0.f, 0.f, K.Height * 50.f));
		KelpPool->UpdateInstanceTransform(i, FTransform(Rot, Pos, FVector(0.12f, 0.12f, K.Height)), true, false, true);
	}
	KelpPool->MarkRenderStateDirty();
}

void ATKOceanDirector::UpdateSnow(float Dt, float Time)
{
	const FVector Center = PlayerLocation();
	for (int32 i = 0; i < Snow.Num(); ++i)
	{
		FTKMote& M = Snow[i];
		M.Offset.Z -= M.Speed * Dt;
		M.Offset.Y += 8.f * FMath::Sin(Time * 0.5f + M.Phase) * Dt;
		if (M.Offset.Z < 0.f)
		{
			M.Offset.Z += 1400.f; // wrap: endless plankton snow around the diver
		}
		const FVector Pos(Center.X + M.Offset.X, Center.Y + M.Offset.Y, M.Offset.Z);
		SnowPool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Pos, FVector(M.Scale)), true, false, true);
	}
	SnowPool->MarkRenderStateDirty();
}

void ATKOceanDirector::SpawnBubbles(const FVector& At, int32 Count, float Spread)
{
	if (Bubbles.Num() == 0)
	{
		return;
	}
	for (int32 n = 0; n < Count; ++n)
	{
		FTKBubble& B = Bubbles[NextBubble];
		NextBubble = (NextBubble + 1) % Bubbles.Num(); // ring buffer: the oldest bubble is recycled
		B.Pos = At + FMath::VRand() * FMath::FRandRange(0.f, Spread);
		B.Vel = FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(80.f, 180.f));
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
		BubblePool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, B.Pos, FVector(Scale)), true, false, true);
	}
	BubblePool->MarkRenderStateDirty();
}

void ATKOceanDirector::UpdateOrbs(float Dt, float Time)
{
	// Plankton clouds: a reason to walk around. Swim through one for a few seconds of production.
	UTKEconomySubsystem* Econ = GetEconomy();
	const FVector Player = PlayerLocation();
	OrbTimer -= Dt;
	for (int32 i = 0; i < Orbs.Num(); ++i)
	{
		FTKOrb& O = Orbs[i];
		if (!O.bActive && OrbTimer <= 0.f)
		{
			OrbTimer = FMath::FRandRange(1.5f, 3.5f);
			const float A = FMath::FRandRange(0.f, 2.f * PI);
			const float R = FMath::FRandRange(500.f, 1400.f);
			const FVector Flat = FVector(Player.X + R * FMath::Cos(A), Player.Y + R * FMath::Sin(A), 0.f).GetClampedToMaxSize2D(5000.f); // inside the cliffs
			O.Pos = FVector(Flat.X, Flat.Y, FMath::FRandRange(70.f, 170.f));
			O.Phase = FMath::FRandRange(0.f, 2.f * PI);
			O.Born = Time;
			O.bActive = true;
		}
		const FVector Pos = O.Pos + FVector(0.f, 0.f, 18.f * FMath::Sin(Time * 1.6f + O.Phase));
		float Scale = 0.f;
		if (O.bActive)
		{
			if (FVector::Dist2D(Pos, Player) > 2600.f)
			{
				O.bActive = false; // left behind: respawns near the diver
			}
			else if (Econ && FVector::Dist(Pos, Player) < TKLook::OrbPickupRadius)
			{
				O.bActive = false;
				const double Now = FPlatformTime::Seconds();
				OrbStreak = (Now - LastOrbTime < 4.0) ? OrbStreak + 1 : 0;
				LastOrbTime = Now;
				const double Gain = Econ->CollectOrb();
				Synth->PlayBuy(1, OrbStreak); // rising pitch for a chain of clouds
				SpawnBubbles(Pos, 10, 50.f);
				Popup(Pos + FVector(0.f, 0.f, 60.f), TEXT("+") + TKEcon::FormatNumber(Gain), TKLook::OrbColor);
			}
			else
			{
				const float Grow = FMath::Clamp((Time - O.Born) / 0.6f, 0.f, 1.f);
				Scale = (0.22f + 0.04f * FMath::Sin(Time * 5.f + O.Phase)) * Grow;
			}
		}
		OrbPool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Pos, FVector(Scale)), true, false, true);
	}
	OrbPool->MarkRenderStateDirty();
}

void ATKOceanDirector::UpdateHeart(float Dt, float Time)
{
	HeartPunch = FMath::Max(0.f, HeartPunch - Dt * 5.f);
	HeartGlow = FMath::Max(0.f, HeartGlow - Dt * 3.f);
	// Medusa swim stroke: a quick contraction, a slow relax. A click forces a full stroke.
	const float Cycle = FMath::Frac(Time * 0.55f);
	const float Contract = Cycle < 0.25f ? FMath::Sin(Cycle / 0.25f * HALF_PI) : FMath::Cos((Cycle - 0.25f) / 0.75f * HALF_PI);
	const float Pulse = FMath::Max(0.8f * Contract, HeartPunch);
	const float S = 1.6f * HighlightScale(Heart);
	Heart->SetWorldLocation(HeartLocation() + FVector(0.f, 0.f, 15.f * FMath::Sin(Time * 0.9f) + 12.f * Pulse));
	Heart->SetWorldScale3D(FVector(S * (1.f - 0.14f * Pulse), S * (1.f - 0.14f * Pulse), S * 0.6f * (1.f + 0.2f * Pulse)));
	HeartLight->SetIntensity(TKLook::HeartCandela * (0.7f + 0.3f * Pulse + 2.f * HeartGlow));
	UpdateJellyHeart(Time, Pulse);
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
	// A wide lap around the plaza at head height, so it passes the diver.
	const float A = FishT * 1.5f * 2.f * PI;
	const FVector Pos(900.f * FMath::Cos(A), 900.f * FMath::Sin(A), 170.f + 60.f * FMath::Sin(FishT * 4.f * PI));
	Fish->SetWorldLocationAndRotation(Pos, FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f + 15.f * FMath::Sin(Time * 12.f), 0.f));
	Fish->SetWorldScale3D(FVector(0.7f, 0.28f, 0.28f) * HighlightScale(Fish));
	if (!Fish->IsVisible())
	{
		Fish->SetVisibility(true, true);
		Fish->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // the crosshair hits it, the diver passes through
	}
	FishLight->SetIntensity(TKLook::FishCandela * (0.8f + 0.2f * FMath::Sin(Time * 9.f)));
	if (FMath::FRand() < Dt * 8.f)
	{
		SpawnBubbles(Pos, 1, 10.f); // trail
	}
}

void ATKOceanDirector::SetWreckActive(bool bActive)
{
	Wreck->SetVisibility(false, true); // shown by UpdateWreck after its first move
	Wreck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WreckT = bActive ? 0.f : -1.f;
	// Lands between two stations, somewhere you have to walk to.
	const float Angle = FMath::DegreesToRadians(135.f - 45.f * FMath::RandRange(0, TKEcon::NumTiers - 1) + 22.5f);
	const float R = FMath::FRandRange(900.f, 2800.f);
	WreckSpot = FVector(R * FMath::Cos(Angle), R * FMath::Sin(Angle), 45.f);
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
				WreckCountdown = FMath::FRandRange(90.f, 150.f);
				SetWreckActive(true);
				Popup(PlayerLocation() + FVector(0.f, 0.f, 200.f), TEXT("Ein Wrack sinkt herab!"), TKLook::RelicGlow, 1.4f);
			}
		}
		return;
	}
	const bool bSinking = WreckT < 1.f;
	WreckT += Dt / (bSinking ? TKLook::WreckSinkSeconds : TKLook::WreckRestSeconds);
	if (WreckT >= 2.f)
	{
		SetWreckActive(false); // buried by the silt
		return;
	}
	// A treasure crate tumbles down from the dark, then rests glowing on the floor.
	const float Sink = FMath::Min(WreckT, 1.f);
	const float Ease = 1.f - FMath::Square(1.f - Sink);
	const FVector Pos = WreckSpot + FVector(0.f, 60.f * (1.f - Sink) * FMath::Sin(Time * 0.9f), FMath::Lerp(1800.f, 0.f, Ease));
	const FRotator Rot = bSinking ? FRotator(12.f * FMath::Sin(Time * 1.3f), Time * 20.f, 18.f * FMath::Sin(Time * 0.7f)) : FRotator(4.f, 30.f, -6.f);
	Wreck->SetWorldLocationAndRotation(Pos, Rot);
	Wreck->SetWorldScale3D(FVector(1.2f, 0.8f, 0.7f) * HighlightScale(Wreck));
	if (!Wreck->IsVisible())
	{
		Wreck->SetVisibility(true, true);
		Wreck->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	WreckLight->SetIntensity(TKLook::WreckCandela * (0.6f + 0.4f * FMath::Sin(Time * 3.f)));
	if (FMath::FRand() < Dt * (bSinking ? 4.f : 2.f))
	{
		SpawnBubbles(Pos, 1, 40.f); // beacon: a column of bubbles shows where it lies
	}
}

void ATKOceanDirector::UpdateLandmarks(float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return;
	}
	const FTKEconomyState& S = Econ->GetState();
	const FVector Player = PlayerLocation();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 2.5f);

	// Volcano: the vent glows brighter as the run nears the eruption, then throbs when ready.
	const bool bCanErupt = Econ->CanErupt();
	const float Ready = bCanErupt ? 1.f : FMath::Clamp(static_cast<float>(S.LifetimeRun / FMath::Max(1.0, Econ->GetPlanktonForEruption())), 0.f, 1.f);
	Vent->SetWorldScale3D(FVector(1.6f, 1.6f, 1.8f) * HighlightScale(Vent));
	if (VentMid)
	{
		VentMid->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(TKLook::Basalt, TKLook::LavaGlow, 0.25f + 0.75f * Ready));
		VentMid->SetScalarParameterValue(TEXT("Glow"), bCanErupt ? 6.f + 6.f * Pulse : 4.f * Ready);
	}
	VentLight->SetIntensity((bCanErupt ? 900.f + 600.f * Pulse : 700.f * Ready) + 40.f);
	CraterLight->SetIntensity(300.f + 1500.f * Ready * (bCanErupt ? 0.7f + 0.3f * Pulse : 1.f));
	VentSign->SetWorldRotation(FRotator(0.f, (Player - VentSign->GetComponentLocation()).Rotation().Yaw, 0.f));
	if (bSignsDue)
	{
	VentSign->SetText(FText::FromString(bCanErupt ? FString::Printf(TEXT("VULKAN\n+%d LAVA"), Econ->GetLavaGainNow()) : FString::Printf(TEXT("VULKAN\n%d%%"), FMath::FloorToInt(Ready * 100.f))));
	VentSign->SetTextRenderColor((bCanErupt ? TKLook::LavaGlow : TKLook::Muted).ToFColor(true));
	}

	// Monolith: wakes after the first eruption, shines ice blue when a drift is possible.
	const bool bMonolithAwake = S.Eruptions > 0;
	const bool bCanDrift = Econ->CanDrift();
	Monolith->SetWorldScale3D(FVector(2.2f, 2.2f, 8.f) * (bMonolithAwake ? HighlightScale(Monolith) : 1.f));
	if (MonolithMid)
	{
		MonolithMid->SetVectorParameterValue(TEXT("Color"), bMonolithAwake ? TKLook::PlateBlue * 0.5f : TKLook::Basalt);
		MonolithMid->SetScalarParameterValue(TEXT("Glow"), bCanDrift ? 5.f + 5.f * Pulse : bMonolithAwake ? 0.6f : 0.f);
	}
	MonolithLight->SetIntensity(bCanDrift ? 900.f + 500.f * Pulse : bMonolithAwake ? 120.f : 0.f);
	MonolithSign->SetVisibility(bMonolithAwake);
	MonolithSign->SetWorldRotation(FRotator(0.f, (Player - MonolithSign->GetComponentLocation()).Rotation().Yaw, 0.f));
	if (bSignsDue)
	{
	MonolithSign->SetText(FText::FromString(bCanDrift ? FString::Printf(TEXT("MONOLITH\n+%d PLATTEN"), Econ->GetPlateGainNow()) : FString(TEXT("MONOLITH"))));
	MonolithSign->SetTextRenderColor((bCanDrift ? TKLook::PlateBlue : TKLook::Muted).ToFColor(true));
	}
}

void ATKOceanDirector::UpdateAtmosphere(float Dt)
{
	FogFlash = FMath::Max(0.f, FogFlash - Dt * 0.6f);
	const UTKEconomySubsystem* Econ = GetEconomy();
	const int32 Deepest = Econ ? FMath::Max(0, Econ->GetDeepestTier()) : 0;
	const float Depth01 = Deepest / static_cast<float>(TKEcon::NumTiers - 1); // the colony grows deeper, the water darker
	FLinearColor Water = FMath::Lerp(TKLook::WaterTop, TKLook::WaterDeep, Depth01);
	Water = FMath::Lerp(Water, TKLook::LavaGlow, FogFlash * 0.6f);
	Fog->SetFogInscatteringColor(Water);
	Fog->SetFogDensity(FMath::Lerp(0.03f, 0.05f, Depth01));
	Sun->SetIntensity(FMath::Lerp(TKLook::SunLuxTop, TKLook::SunLuxDeep, Depth01));
	Sun->SetLightColor(FMath::Lerp(FLinearColor(0.5f, 0.9f, 1.f), FLinearColor(0.2f, 0.3f, 0.8f), Depth01));
	PostFX->Settings.SceneFringeIntensity = IntenseEffects() ? 4.f * FogFlash : 0.f;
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

void ATKOceanDirector::UseHeart()
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return;
	}
	Econ->ClickHeart();
	Synth->PlayHeart();
	HeartPunch = 1.f;
	HeartGlow = 1.f;
	SpawnBubbles(Heart->GetComponentLocation(), 5, 80.f);

}

bool ATKOceanDirector::UseTerminal(int32 Tier, int32 BuyMode)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || !IsTerminalVisible(Tier))
	{
		return false;
	}
	if (Econ->Buy(Tier, BuyMode) <= 0)
	{
		Popup(Terminals[Tier]->GetComponentLocation() + FVector(0.f, 0.f, 90.f), TEXT("Zu wenig Plankton"), TKLook::Muted, 0.8f);
		return false; // holding the button would only repeat the complaint
	}
	return true; // effects run in HandlePurchased
}

void ATKOceanDirector::UseFish()
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || FishT < 0.f)
	{
		return;
	}
	const FVector At = Fish->GetComponentLocation();
	const double Gain = Econ->CatchSwarm();
	SetFishActive(false);
	if (Gain <= 0.0)
	{
		return;
	}
	Synth->PlaySwarm();
	AddTrauma(0.2f);
	SpawnBubbles(At, 20, 120.f);
	Popup(At, FString::Printf(TEXT("RAUSCH x%.0f!"), UTKEconomySubsystem::RauschMult), TKLook::FishColor, 1.8f);
	Popup(At + FVector(0.f, 0.f, -80.f), TEXT("+") + TKEcon::FormatNumber(Gain), TKLook::FishColor);
}

void ATKOceanDirector::UseWreck()
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || WreckT < 0.f)
	{
		return;
	}
	Econ->OpenWreck(); // effects run in HandleRelicFound, which reads the wreck's position: hide it after
	SetWreckActive(false);
}

void ATKOceanDirector::UseVent()
{
	if (UTKEconomySubsystem* Econ = GetEconomy(); Econ && Econ->CanErupt())
	{
		Econ->Erupt(); // effects run in HandleEruption
	}
}

void ATKOceanDirector::UseMonolith()
{
	if (UTKEconomySubsystem* Econ = GetEconomy(); Econ && Econ->GetState().Eruptions > 0 && Econ->CanDrift())
	{
		Econ->Drift(); // effects run in HandleDrift
	}
}

void ATKOceanDirector::HandlePurchased(int32 Tier, int32 Count, bool bFirstOfTier)
{
	const double Now = FPlatformTime::Seconds();
	BuyStreak = (Now - LastBuyTime < 1.2) ? BuyStreak + 1 : 0;
	LastBuyTime = Now;
	Synth->PlayBuy(Tier, BuyStreak);

	// The newest creatures are not born yet this frame; aim at the slot they will fill.
	const FTKTierVisual& Vis = TierVisuals[Tier];
	const int32 Slot = FMath::Clamp(FMath::Min(Vis.Shown + Count, TKLook::PoolPerTier) - 1, 0, TKLook::PoolPerTier - 1);
	SpawnBubbles(Vis.Base[Slot], FMath::Clamp(3 + Count, 4, 14), 40.f);
	const FVector Console = Terminals[Tier]->GetComponentLocation();
	SpawnBubbles(Console, 4, 30.f);
	Popup(Console + FVector(0.f, 0.f, 110.f), FString::Printf(TEXT("+%d %s"), Count, TKEcon::Tier(Tier).Name), TKEcon::Tier(Tier).Color);

	if (bFirstOfTier)
	{
		Synth->PlayWhalePing();
		AddTrauma(0.3f);
		Popup(StationAnchor(Tier) + FVector(0.f, 0.f, 420.f), FString::Printf(TEXT("Neue Tiefe: %s"), TKEcon::Tier(Tier).Name), TKEcon::Tier(Tier).Color, 1.6f);
		RefreshDrone();
	}
}

void ATKOceanDirector::HandleUpgrade(int32 UpgradeId)
{
	Synth->PlayUpgrade();
	Popup(PlayerLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("%s!"), UpgradeId >= 0 ? TKEcon::Upgrade(UpgradeId).Name : UpgradeId == -1 ? TEXT("Lava-Ader") : UTF8_TO_TCHAR(TKCatch::Gear(-2 - UpgradeId).Name)), FLinearColor(0.5f, 1.f, 1.f), 1.3f);
	SpawnBubbles(Heart->GetComponentLocation(), 12, 80.f);
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->Flash(FLinearColor(0.3f, 0.9f, 1.f), 0.15f);
	}
}

void ATKOceanDirector::HandleEruption(int32 LavaGained)
{
	Synth->PlayEruption();
	WreckCountdown = FMath::FRandRange(120.f, 240.f); // the new run's wreck comes a few minutes in
	SetWreckActive(false);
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
	SpawnBubbles(VentLocation() + FVector(0.f, 0.f, 200.f), 40, 300.f);
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		if (TierVisuals[Tier].Shown > 0)
		{
			SpawnBubbles(StationAnchor(Tier) + FVector(0.f, 0.f, 200.f), 10, 400.f);
		}
	}
	if (LavaGained > 0) // 0 = called by HandleDrift, which shows its own text
	{
		Popup(PlayerLocation() + FVector(0.f, 0.f, 160.f), FString::Printf(TEXT("VULKAN! +%d Lava"), LavaGained), TKLook::LavaGlow, 2.2f);
	}
	RefreshDrone();
}

void ATKOceanDirector::HandleDrift(int32 PlatesGained)
{
	HandleEruption(0); // same quake, bubbles, fog flash and swarm/wreck handling
	Synth->PlayWhalePing();
	if (ATKHUD* HUD = GetTKHUD())
	{
		HUD->Flash(FLinearColor(0.4f, 0.8f, 1.f), 0.9f);
	}
	Popup(PlayerLocation() + FVector(0.f, 0.f, 100.f), FString::Printf(TEXT("KONTINENTALDRIFT! +%d Platten"), PlatesGained), TKLook::PlateBlue, 2.4f);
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
	Popup(At + FVector(0.f, 0.f, 150.f), FString::Printf(TEXT("FUND: %s"), Def.Name), TKLook::RelicGlow, 1.8f);
	Popup(At + FVector(0.f, 0.f, 60.f), Def.Desc, TKLook::RelicGlow);
	Popup(At + FVector(0.f, 0.f, -20.f), TEXT("Jetzt im Tempel im Nordosten ausgestellt"), TKLook::Muted, 0.8f);
}
