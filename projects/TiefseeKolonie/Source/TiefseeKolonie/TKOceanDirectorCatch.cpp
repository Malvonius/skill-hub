// Catch field (hand net, drones, living plankton/jellies/lantern fish) and the realistic heart medusa.
// Same class as TKOceanDirector.cpp, split out to keep that file readable.
#include "TKOceanDirector.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TKCatch.h"
#include "TKEconomySubsystem.h"
#include "TKSynth.h"

namespace TKCatchLook
{
	constexpr int32 SpecksPer = 6;          // plankton puff = 6 glowing specks
	constexpr int32 JellyTentacles = 6;
	constexpr int32 JellySegments = 4;
	constexpr int32 TentaclesPer = JellyTentacles * JellySegments;
	constexpr int32 NumPosts = 14;          // ring of marker posts around the field
	constexpr int32 NumFieldDots = 72;      // glowing floor ring along the field edge
	constexpr int32 NumSafeDots = 90;       // green floor ring of the safe zone
	constexpr int32 NumBossArms = 8;
	constexpr float PathDotStep = 110.f;  // spacing of the lit stones on each side
	constexpr float PathHalfWidth = 150.f;
	constexpr float PathArrowStep = 260.f;
	constexpr float MerfolkScale = 1.1f;  // Blender metres -> about 2.6 m tall
	const FVector DotScale(0.7f, 0.7f, 0.04f); // flat glowing discs on the sand
	constexpr int32 MaxDrones = 5;
	constexpr int32 HeartTentacles = 32;
	constexpr int32 HeartSegments = 8;
	constexpr float HeartSegLen = 22.f;
	constexpr int32 OralArms = 4;
	constexpr int32 OralSegments = 8;
	constexpr float PullSeconds = 0.3f;     // caught animal shrinks into the net
	const FLinearColor Plankton(0.35f, 1.f, 0.95f);
	const FLinearColor MoonJelly(0.62f, 0.78f, 1.f);
	const FLinearColor Gold(1.f, 0.72f, 0.2f);
	const FLinearColor Tentacle(0.75f, 0.82f, 1.f);
	const FLinearColor FishSkin(0.05f, 0.06f, 0.09f);
	const FLinearColor Lure(1.f, 0.85f, 0.35f);
	const FLinearColor Steel(0.22f, 0.25f, 0.28f);
	const FLinearColor HeartBell(0.8f, 0.62f, 1.f);
	const FLinearColor HeartOrgans(1.f, 0.35f, 0.75f);
	const FLinearColor Marble(0.17f, 0.2f, 0.21f);

	// Catchable floor and reef animals use the Blender sea props (fallback: tinted engine spheres).
	struct FPropSpecies { int32 Species; const TCHAR* Path; float MeshScale; FVector FallbackScale; FLinearColor FallbackColor; };
	const FPropSpecies PropSpecies[3] = {
		{ TKCatch::Sp_Starfish, TEXT("/Game/Props/SM_Starfish.SM_Starfish"), 1.6f, FVector(1.2f, 1.2f, 0.25f), FLinearColor(1.f, 0.45f, 0.12f) },
		{ TKCatch::Sp_Crab, TEXT("/Game/Props/SM_Crab.SM_Crab"), 1.f, FVector(1.f, 1.4f, 0.5f), FLinearColor(0.85f, 0.3f, 0.1f) },
		{ TKCatch::Sp_ReefFish, TEXT("/Game/Props/SM_ReefFish.SM_ReefFish"), 1.f, FVector(1.f, 0.3f, 0.45f), FLinearColor(0.2f, 0.45f, 0.8f) },
	};

	static FTransform Hidden(const FVector& At) { return FTransform(FQuat::Identity, At, FVector::ZeroVector); }

	/** Thin cylinder from P along Dir (engine cylinder: 100 cm tall, pivot in the middle). */
	static FTransform Segment(const FVector& P, const FVector& Dir, float Length, float Thickness)
	{
		return FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), P + Dir * (0.5f * Length), FVector(Thickness, Thickness, Length / 100.f));
	}
}

FVector ATKOceanDirector::CatchFieldCenter(int32 Territory)
{
	// North-west through the free gap in the station ring. The near edge stays at 2900 - 900 = 2000 (past the
	// safe zone, room for the path); the far edge ends at 5000, inside the wall rocks (5400+).
	const FVector Dir = FVector(-2400.f, 1000.f, 0.f).GetSafeNormal2D();
	return Dir * (2900.f + static_cast<float>(TKCatch::FieldShift(Territory)));
}

float ATKOceanDirector::CatchFieldRadius(int32 Territory) { return static_cast<float>(TKCatch::FieldRadius(Territory)); }

int32 ATKOceanDirector::MaxTerritory() { return TKCatch::Gear(TKCatch::Gear_Territory).MaxLevel; }

int32 ATKOceanDirector::CurrentTerritory() const
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	return Econ ? FMath::Clamp(Econ->GetGearLevel(TKCatch::Gear_Territory), 0, MaxTerritory()) : 0;
}

void ATKOceanDirector::LayoutFieldRing()
{
	using namespace TKCatchLook;
	const int32 Territory = CurrentTerritory();
	const bool bGrew = LaidOutTerritory >= 0 && Territory > LaidOutTerritory;
	LaidOutTerritory = Territory;
	const FVector Center = CatchFieldCenter(Territory);
	const float Radius = CatchFieldRadius(Territory);
	const int32 Cap = TKCatch::CreatureCap;
	for (int32 i = 0; i < NumPosts; ++i)
	{
		const float A = 2.f * PI * i / NumPosts;
		const FVector Base = Center + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Radius;
		FieldPostPool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Base + FVector(0.f, 0.f, 110.f), FVector(0.22f, 0.22f, 2.2f)), true, false, true);
		LurePool->UpdateInstanceTransform(Cap + i, FTransform(FQuat::Identity, Base + FVector(0.f, 0.f, 235.f), FVector(0.3f)), true, false, true);
		if (bGrew)
		{
			SpawnBubbles(Base + FVector(0.f, 0.f, 60.f), 3, 40.f);
		}
	}
	for (int32 i = 0; i < NumFieldDots; ++i)
	{
		const float A = 2.f * PI * i / NumFieldDots;
		FieldDotPool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Center + FVector(FMath::Cos(A) * Radius, FMath::Sin(A) * Radius, 3.f), DotScale), true, false, true);
	}
	FieldBeamPool->UpdateInstanceTransform(0, FTransform(FQuat::Identity, Center + FVector(0.f, 0.f, 1500.f), FVector(1.6f, 1.6f, 30.f)), true, false, true);
	FieldPostPool->MarkRenderStateDirty();
	FieldDotPool->MarkRenderStateDirty();
	FieldBeamPool->MarkRenderStateDirty();
	LurePool->MarkRenderStateDirty();
	FieldLight->SetWorldLocation(Center + FVector(0.f, 0.f, 450.f));
	FieldLight->SetAttenuationRadius(2600.f + 200.f * Territory);
	FieldSign->SetWorldLocation(Center + (HeartLocation() - Center).GetSafeNormal2D() * Radius + FVector(0.f, 0.f, 300.f));
	const UTKEconomySubsystem* Econ = GetEconomy();
	FieldSign->SetText(FText::FromString(FString::Printf(TEXT("%s  ·  FANGGRÜNDE  ·  Revier %d/%d\nKescher: Linksklick"),
		UTF8_TO_TCHAR(TKCatch::World(Econ ? Econ->GetWorldIndex() : 0).Name), Territory, MaxTerritory())));
	if (bGrew)
	{
		FString NewSpecies;
		for (int32 i = 0; i < TKCatch::NumSpecies; ++i)
		{
			if (TKCatch::Species(i).MinTerritory == Territory)
			{
				NewSpecies = UTF8_TO_TCHAR(TKCatch::Species(i).Name);
			}
		}
		Popup(Center + FVector(0.f, 0.f, 420.f), NewSpecies.IsEmpty() ? FString(TEXT("Revier wächst!")) : TEXT("Revier wächst!  Neu: ") + NewSpecies, Plankton, 1.4f);
	}
}

void ATKOceanDirector::BuildCatchField()
{
	using namespace TKCatchLook;
	const int32 Cap = TKCatch::CreatureCap;
	JellyMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKJelly.M_TKJelly"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto MakeJelly = [this](const FLinearColor& Color, float Glow) -> UMaterialInstanceDynamic*
	{
		if (!JellyMaterial)
		{
			return MakeColor(Color, Glow); // opaque fallback until the editor script made the material
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(JellyMaterial, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
		return Mid;
	};

	MakePool(SpeckPool, SphereMesh, Cap * SpecksPer, false)->SetMaterial(0, MakeColor(Plankton, 8.f));
	MakePool(BellPool, SphereMesh, Cap, false)->SetMaterial(0, MakeJelly(MoonJelly, 3.f));
	MakePool(GoldBellPool, SphereMesh, Cap, false)->SetMaterial(0, MakeJelly(Gold, 6.f));
	MakePool(TentaclePool, CylinderMesh, Cap * TentaclesPer, false)->SetMaterial(0, MakeJelly(Tentacle, 1.5f));
	MakePool(FishBodyPool, SphereMesh, Cap, true)->SetMaterial(0, MakeColor(FishSkin, 0.f));
	MakePool(FishTailPool, ConeMesh, Cap, false)->SetMaterial(0, MakeColor(FishSkin, 0.f));
	MakePool(LurePool, SphereMesh, Cap + NumPosts, false)->SetMaterial(0, MakeColor(Lure, 20.f)); // + glowing post caps
	MakePool(DronePool, SphereMesh, MaxDrones, true)->SetMaterial(0, MakeColor(Steel, 0.3f));
	MakePool(DroneNetPool, ConeMesh, MaxDrones, false)->SetMaterial(0, MakeJelly(FLinearColor(0.8f, 0.9f, 0.9f), 0.6f));
	MakePool(FieldPostPool, CylinderMesh, NumPosts, true)->SetMaterial(0, MakeColor(Marble, 0.f));
	MakePool(FieldDotPool, SphereMesh, NumFieldDots, false)->SetMaterial(0, MakeColor(Gold, 10.f));
	MakePool(FieldBeamPool, CylinderMesh, 1, false)->SetMaterial(0, MakeJelly(Gold, 1.2f));
	BuildPathAndMerfolk();
	BossMid = MakeJelly(FLinearColor::White, 3.f); // recoloured per world when a boss appears
	MakePool(BossPool, SphereMesh, 1, true)->SetMaterial(0, BossMid);
	MakePool(BossArmPool, ConeMesh, NumBossArms, false)->SetMaterial(0, BossMid);
	MakePool(SafeDotPool, SphereMesh, NumSafeDots, false)->SetMaterial(0, MakeColor(FLinearColor(0.3f, 1.f, 0.55f), 8.f));
	for (int32 i = 0; i < NumSafeDots; ++i) // the safe zone never moves: lay it out once
	{
		const float A = 2.f * PI * i / NumSafeDots;
		const FVector P = HeartLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * SafeZoneRadius;
		SafeDotPool->UpdateInstanceTransform(i, FTransform(FQuat::Identity, FVector(P.X, P.Y, 3.f), DotScale), true, false, true);
	}
	SafeDotPool->MarkRenderStateDirty();

	UMaterialInterface* VertexMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKVertex.M_TKVertex"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UInstancedStaticMeshComponent* PropPools[3] = { StarCatchPool, CrabCatchPool, ReefCatchPool };
	for (int32 k = 0; k < 3; ++k)
	{
		UStaticMesh* Mesh = VertexMat ? LoadObject<UStaticMesh>(nullptr, PropSpecies[k].Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		MakePool(PropPools[k], Mesh ? Mesh : SphereMesh.Get(), Cap, true)->SetMaterial(0, Mesh ? VertexMat : static_cast<UMaterialInterface*>(MakeColor(PropSpecies[k].FallbackColor)));
		CatchLift[k] = Mesh || k == 2 ? 0.f : 50.f; // fish swim at their centre; fallback floor spheres sit on the sand
	}
	FieldLight->SetIntensity(350.f);
	FieldSign->SetTextRenderColor(FColor(90, 255, 240));
	LaidOutTerritory = -1;
	LayoutFieldRing();

	// Heart medusa: translucent bell, inner layer, four glowing gonads, frilly oral arms, a curtain of tentacles.
	Heart->SetMaterial(0, MakeJelly(HeartBell, 2.5f));
	Heart->SetCastShadow(false);
	HeartInner->SetMaterial(0, MakeJelly(HeartOrgans, 1.5f));
	HeartInner->SetCastShadow(false);
	MakePool(HeartTentaclePool, CylinderMesh, HeartTentacles * HeartSegments, false)->SetMaterial(0, MakeJelly(Tentacle, 1.2f));
	MakePool(HeartOrganPool, SphereMesh, 4 + OralArms * OralSegments, false)->SetMaterial(0, MakeColor(HeartOrgans, 4.f));

	Creatures.SetNum(Cap);
	const UTKEconomySubsystem* Econ = GetEconomy();
	const int32 Start = TKCatch::MaxCreatures(Econ ? Econ->GetGearLevel(TKCatch::Gear_Bait) : 0);
	for (int32 i = 0; i < Start; ++i)
	{
		SpawnCreature(Creatures[i], -100.f); // born long ago: fully grown at once
	}
}

void ATKOceanDirector::SpawnCreature(FTKCatchCreature& C, float Time)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	const float A = FMath::FRandRange(0.f, 2.f * PI);
	const int32 Territory = CurrentTerritory();
	const float R = 0.92f * CatchFieldRadius(Territory) * FMath::Sqrt(FMath::FRand()); // uniform over the disc
	C.Species = TKCatch::PickSpecies(FMath::FRand(), Territory, Econ && Econ->HasUpgrade(TKEcon::Up_CurrentNet));
	const bool bFloor = TKCatch::Species(C.Species).bFloor;
	C.Pos = CatchFieldCenter(Territory) + FVector(R * FMath::Cos(A), R * FMath::Sin(A), bFloor ? 0.f : FMath::FRandRange(70.f, 260.f));
	C.Heading = FVector(FMath::Cos(-A), FMath::Sin(-A), 0.f);
	C.Phase = FMath::FRandRange(0.f, 2.f * PI);
	C.Born = Time;
	C.CaughtT = -1.f;
	C.StunnedUntil = -1.f;
	C.bAlive = true;
}

double ATKOceanDirector::CatchAt(int32 Index, const FVector& Into, int32 Streak, double Mult)
{
	FTKCatchCreature& C = Creatures[Index];
	C.bAlive = false;
	C.CaughtT = 0.f;
	C.CatchTarget = Into;
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return 0.0;
	}
	if (C.Species == TKCatch::Sp_GoldJelly)
	{
		Synth->PlaySwarm();
		Popup(C.Pos + FVector(0.f, 0.f, 80.f), TEXT("RAUSCH!"), TKCatchLook::Gold, 1.5f);
	}
	return Econ->CatchCreature(C.Species, Streak, Mult);
}

int32 ATKOceanDirector::BumpStreak()
{
	const double Now = FPlatformTime::Seconds();
	CatchStreak = (Now - LastCatchTime < TKCatch::ComboWindow) ? CatchStreak + 1 : 0;
	LastCatchTime = Now;
	return CatchStreak;
}

void ATKOceanDirector::CatchFeedback(const FVector& At, double Sum, int32 Caught)
{
	if (Caught <= 0)
	{
		return;
	}
	Synth->PlayBuy(0, CatchStreak); // pitch climbs with the streak
	const FString Text = Caught > 1 ? FString::Printf(TEXT("+%s  (%d)"), *TKEcon::FormatNumber(Sum), Caught) : TEXT("+") + TKEcon::FormatNumber(Sum);
	Popup(At + FVector(0.f, 0.f, 40.f), Text, TKCatchLook::Plankton, 1.f + 0.1f * FMath::Min(Caught, 5));
	AddTrauma(FMath::Min(0.25f, 0.05f * Caught));
}

bool ATKOceanDirector::FireHarpoon(const FVector& Eye, const FVector& Forward)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return false;
	}
	const FVector Dir = Forward.GetSafeNormal();
	float BestT = static_cast<float>(TKCatch::HarpoonRange(Econ->GetGearLevel(TKCatch::Gear_Harpoon)));
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < Creatures.Num(); ++i)
	{
		const FTKCatchCreature& C = Creatures[i];
		if (!C.bAlive)
		{
			continue;
		}
		const FVector D = C.Pos - Eye;
		const float T = FVector::DotProduct(D, Dir);
		const float HitRadius = 45.f + 80.f * TKCatch::Species(C.Species).Size; // forgiving aim
		if (T > 0.f && T < BestT && (D - Dir * T).SizeSquared() < FMath::Square(HitRadius))
		{
			Best = i;
			BestT = T;
		}
	}
	const float Now = GetWorld()->GetTimeSeconds();
	bool bBossHit = false;
	if (bBossShown && Now > BossBorn + 0.5f) // the boss blocks shots at animals behind it
	{
		const FVector D = BossPos - Eye;
		const float T = FVector::DotProduct(D, Dir);
		if (T > 0.f && T < BestT && (D - Dir * T).SizeSquared() < FMath::Square(BossRadius))
		{
			bBossHit = true;
			BestT = T;
		}
	}
	const FVector Hit = Eye + Dir * BestT;
	for (int32 k = 1; k <= 6; ++k)
	{
		SpawnBubbles(Eye + Dir * (BestT * k / 6.f), 1, 10.f); // the shot's trail
	}
	if (bBossHit)
	{
		const int32 WorldIndex = Econ->GetWorldIndex();
		const double Damage = TKCatch::HarpoonDamage(Econ->GetGearLevel(TKCatch::Gear_Barbs));
		const double Reward = Econ->HitBoss(Damage);
		BossHitTime = Now;
		SpawnBubbles(Hit, 6, 40.f);
		AddTrauma(0.12f);
		Popup(Hit, FString::Printf(TEXT("-%.1f"), Damage), FLinearColor(1.f, 0.3f, 0.25f), 1.2f);
		if (Reward > 0.0)
		{
			const int32 Next = WorldIndex + 1;
			const FString NextText = Next >= TKCatch::NumWorlds ? FString(TEXT("Alle Welten bezwungen!"))
				: Econ->IsWorldOpen(Next) ? FString::Printf(TEXT("Neue Welt offen: %s (Logbuch)"), UTF8_TO_TCHAR(TKCatch::World(Next).Name))
				: FString::Printf(TEXT("%s braucht %d Ausbrüche"), UTF8_TO_TCHAR(TKCatch::World(Next).Name), TKCatch::World(Next).MinEruptions);
			Popup(BossPos + FVector(0.f, 0.f, 320.f), FString::Printf(TEXT("%s BESIEGT!\n+%s  ·  %s"),
				UTF8_TO_TCHAR(TKCatch::World(WorldIndex).BossName), *TKEcon::FormatNumber(Reward), *NextText), TKCatchLook::Gold, 2.2f);
			SpawnBubbles(BossPos, 40, 250.f);
			Synth->PlayUpgrade();
			AddTrauma(0.6f);
			bBossShown = false; // gone at once, no "swam off" bubbles
		}
		return true;
	}
	if (Best == INDEX_NONE)
	{
		return false;
	}
	const double Gain = CatchAt(Best, Hit, BumpStreak(), TKCatch::HarpoonMult(Econ->GetGearLevel(TKCatch::Gear_Barbs)));
	CatchFeedback(Hit, Gain, 1);
	return true;
}

int32 ATKOceanDirector::Suck(const FVector& Eye, const FVector& Forward, float Dt)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || Dt <= 0.f)
	{
		return 0;
	}
	const int32 Level = Econ->GetGearLevel(TKCatch::Gear_Suction);
	const float Range = static_cast<float>(TKCatch::SuctionRange(Level));
	const float Pull = static_cast<float>(TKCatch::SuctionPull(Level));
	const FVector Dir = Forward.GetSafeNormal();
	const FVector Mouth = Eye + Dir * 60.f;
	int32 Caught = 0;
	double Sum = 0.0;
	for (int32 i = 0; i < Creatures.Num(); ++i)
	{
		FTKCatchCreature& C = Creatures[i];
		if (!C.bAlive || TKCatch::IsShy(C.Species))
		{
			continue;
		}
		const FVector D = C.Pos - Eye;
		const float Dist = D.Size();
		if (Dist > Range || Dist < UE_KINDA_SMALL_NUMBER || FVector::DotProduct(D / Dist, Dir) < 0.85f)
		{
			continue;
		}
		if (D.Size2D() < 90.f && FMath::Abs(D.Z) < 250.f) // floor animals only come close in the plane
		{
			Sum += CatchAt(i, Mouth, BumpStreak(), TKCatch::SuctionMult);
			++Caught;
		}
		else
		{
			C.Pos -= D / Dist * Pull * Dt;
		}
	}
	if (FMath::FRand() < Dt * 12.f)
	{
		SpawnBubbles(Mouth + Dir * FMath::FRandRange(0.f, Range), 1, 20.f); // the current you suck in
	}
	CatchFeedback(Mouth, Sum, Caught);
	return Caught;
}

int32 ATKOceanDirector::SonarPulse(const FVector& At)
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return 0;
	}
	const int32 Level = Econ->GetGearLevel(TKCatch::Gear_Sonar);
	const float Radius = static_cast<float>(TKCatch::SonarRadius(Level));
	const float Until = GetWorld()->GetTimeSeconds() + static_cast<float>(TKCatch::SonarStun(Level));
	int32 Stunned = 0;
	for (FTKCatchCreature& C : Creatures)
	{
		if (C.bAlive && FVector::DistSquared(C.Pos, At) < FMath::Square(Radius))
		{
			C.StunnedUntil = Until;
			++Stunned;
		}
	}
	if (bBossShown && FVector::DistSquared(BossPos, At) < FMath::Square(Radius + BossRadius))
	{
		BossStunnedUntil = GetWorld()->GetTimeSeconds() + 0.5f * static_cast<float>(TKCatch::SonarStun(Level)); // big: shakes it off sooner
		++Stunned;
	}
	SpawnBubbles(At, 20, 0.5f * Radius);
	Synth->PlayHeart();
	Popup(At + FVector(0.f, 0.f, 120.f), Stunned > 0 ? FString::Printf(TEXT("BETÄUBT x%d"), Stunned) : FString(TEXT("Sonar: nichts in Reichweite")), FLinearColor(0.4f, 0.85f, 1.f), 1.2f);
	AddTrauma(0.15f);
	return Stunned;
}

int32 ATKOceanDirector::SwingNet(const FVector& Eye, const FVector& Forward)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || Creatures.Num() == 0)
	{
		return 0;
	}
	const int32 NetLevel = Econ->GetGearLevel(TKCatch::Gear_NetSize);
	const float Radius = static_cast<float>(TKCatch::NetRadius(NetLevel));
	const FVector Center = Eye + Forward.GetSafeNormal() * TKCatch::NetReach(NetLevel);
	int32 Caught = 0;
	double Sum = 0.0;
	for (int32 i = 0; i < Creatures.Num(); ++i)
	{
		const FTKCatchCreature& C = Creatures[i];
		const FVector D = C.Pos - Center;
		if (C.bAlive && TKCatch::InNet(D.X, D.Y, D.Z, Radius, 50.0 * TKCatch::Species(C.Species).Size))
		{
			Sum += CatchAt(i, Center, BumpStreak());
			++Caught;
		}
	}
	SpawnBubbles(Center, Caught > 0 ? 8 : 3, 0.5f * Radius);
	CatchFeedback(Center, Sum, Caught);
	return Caught;
}

void ATKOceanDirector::UpdateCatchField(float Dt, float Time)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ || Creatures.Num() == 0)
	{
		return;
	}
	const int32 Bait = Econ->GetGearLevel(TKCatch::Gear_Bait);
	int32 Alive = 0;
	int32 FreeSlot = INDEX_NONE;
	for (int32 i = 0; i < Creatures.Num(); ++i)
	{
		Alive += Creatures[i].bAlive ? 1 : 0;
		if (FreeSlot == INDEX_NONE && !Creatures[i].bAlive && Creatures[i].CaughtT < 0.f)
		{
			FreeSlot = i;
		}
	}
	CatchSpawnTimer -= Dt;
	if (Alive < TKCatch::MaxCreatures(Bait) && FreeSlot != INDEX_NONE && CatchSpawnTimer <= 0.f)
	{
		SpawnCreature(Creatures[FreeSlot], Time);
		CatchSpawnTimer = TKCatch::SpawnInterval(Bait);
	}

	if (Econ->GetWorldIndex() != ShownWorld)
	{
		UpdateWorldLook(); // travelled (or a save loaded): also forces the ring layout below
	}
	if (CurrentTerritory() != LaidOutTerritory)
	{
		LayoutFieldRing(); // Revier bought (or a fresh save loaded)
	}
	const FVector Center = CatchFieldCenter(LaidOutTerritory);
	const float FieldR = CatchFieldRadius(LaidOutTerritory);
	const FVector Player = PlayerLocation();
	const float WorldSpeed = TKCatch::World(Econ->GetWorldIndex()).SpeedMult;
	for (FTKCatchCreature& C : Creatures)
	{
		if (C.CaughtT >= 0.f)
		{
			C.CaughtT += Dt / TKCatchLook::PullSeconds;
			if (C.CaughtT >= 1.f)
			{
				C.CaughtT = -1.f; // slot free again
			}
			continue;
		}
		if (!C.bAlive || Time < C.StunnedUntil)
		{
			continue; // stunned animals hang still in the water
		}
		const bool bJelly = C.Species == TKCatch::Sp_Jelly || C.Species == TKCatch::Sp_GoldJelly;
		const bool bShy = TKCatch::IsShy(C.Species);
		const bool bFloor = TKCatch::Species(C.Species).bFloor;
		// Jellies move in strokes, fish glide, plankton drifts, starfish creep, crabs scuttle.
		float Speed = bJelly ? 12.f + 70.f * FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * 2.4f + C.Phase)), 3.f)
			: C.Species == TKCatch::Sp_Lantern ? 110.f : C.Species == TKCatch::Sp_ReefFish ? 150.f
			: C.Species == TKCatch::Sp_Starfish ? 4.f : C.Species == TKCatch::Sp_Crab ? 40.f : 30.f;
		const float Yaw = C.Phase * 7.f + PI * FMath::PerlinNoise1D(Time * 0.12f + C.Phase * 13.f);
		FVector Desired(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.35f * FMath::Sin(Time * 0.5f + C.Phase));
		const FVector Away = C.Pos - Player;
		if (bShy && Away.SizeSquared() < FMath::Square(380.f))
		{
			Desired = Away.GetSafeNormal(); // shy species flee: you have to corner them
			Speed *= 2.2f;
		}
		const FVector Off = C.Pos - Center;
		if (Off.Size2D() > FieldR)
		{
			Desired = FVector(-Off.X, -Off.Y, 0.f).GetSafeNormal();
		}
		Desired.Z = bFloor ? 0.f : C.Pos.Z < 60.f ? 0.6f : C.Pos.Z > 300.f ? -0.6f : Desired.Z;
		const float Turn = C.Species == TKCatch::Sp_Lantern || C.Species == TKCatch::Sp_ReefFish ? 3.f : 1.5f;
		C.Heading = FMath::Lerp(C.Heading, Desired.GetSafeNormal(), FMath::Min(1.f, Dt * Turn)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		C.Pos += C.Heading * Speed * WorldSpeed * Dt;
		if (bFloor)
		{
			C.Pos.Z = 0.f; // stays on the sand
		}
	}
	UpdateDrones(Dt, Time);
	UpdateBoss(Dt, Time);
	UpdatePathAndMerfolk(Time);
	UpdateCatchVisuals(Time);
}

FVector ATKOceanDirector::PathStart() { return (CatchFieldCenter(0) - HeartLocation()).GetSafeNormal2D() * 420.f; }
FVector ATKOceanDirector::PathEnd()
{
	const FVector Center = CatchFieldCenter(0); // the near edge never moves: Revier grows the field outward
	return FVector(Center.X, Center.Y, 0.f) - (Center - HeartLocation()).GetSafeNormal2D() * (CatchFieldRadius(0) - 60.f);
}
FVector ATKOceanDirector::MerfolkLocation() { return FVector(-250.f, -420.f, 0.f); } // front-right of the spawn, inside the safe zone

void ATKOceanDirector::BuildPathAndMerfolk()
{
	using namespace TKCatchLook;
	const FVector A = PathStart();
	const FVector B = PathEnd();
	const FVector Along = (B - A).GetSafeNormal2D();
	const FVector Side(-Along.Y, Along.X, 0.f);
	const int32 Steps = FMath::Max(1, FMath::FloorToInt(FVector::Dist2D(A, B) / PathDotStep));
	MakePool(PathDotPool, SphereMesh, 2 * (Steps + 1), false)->SetMaterial(0, MakeColor(FLinearColor(0.35f, 1.f, 0.85f), 10.f));
	for (int32 i = 0; i <= Steps; ++i)
	{
		const FVector P = A + Along * (i * PathDotStep);
		for (int32 k = 0; k < 2; ++k)
		{
			PathDotPool->UpdateInstanceTransform(2 * i + k, FTransform(FQuat::Identity, P + Side * (k ? PathHalfWidth : -PathHalfWidth) + FVector(0.f, 0.f, 4.f), FVector(0.22f, 0.22f, 0.08f)), true, false, true);
		}
	}
	PathDotPool->MarkRenderStateDirty();
	const int32 Arrows = FMath::Max(1, FMath::FloorToInt(FVector::Dist2D(A, B) / PathArrowStep));
	MakePool(PathArrowPool, ConeMesh, Arrows, false)->SetMaterial(0, MakeColor(Gold, 8.f));

	UMaterialInterface* VertexMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKVertex.M_TKVertex"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Mesh = VertexMat ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Props/SM_Merfolk.SM_Merfolk"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	const FVector Spot = MerfolkLocation();
	const float Yaw = (PlayerStartTransform().GetLocation() - Spot).Rotation().Yaw; // looks at the spawn
	if (Mesh)
	{
		Merfolk->SetStaticMesh(Mesh);
		Merfolk->SetMaterial(0, VertexMat);
		Merfolk->SetWorldScale3D(FVector(MerfolkScale));
	}
	else
	{
		Merfolk->SetMaterial(0, MakeColor(FLinearColor(0.2f, 0.85f, 0.7f), 1.f)); // fallback until init_unreal.py imported it
		Merfolk->SetWorldScale3D(FVector(1.f, 1.f, 2.4f));
	}
	Merfolk->SetWorldLocationAndRotation(Spot, FRotator(0.f, Yaw, 0.f));
	MerfolkHit->SetWorldLocation(Spot + FVector(0.f, 0.f, 130.f));
	MerfolkHit->SetWorldScale3D(FVector(1.2f, 1.2f, 2.6f)); // engine cylinder: 100 cm wide and tall
}

void ATKOceanDirector::UpdatePathAndMerfolk(float Time)
{
	const FVector A = PathStart();
	const FVector B = PathEnd();
	const FVector Along = (B - A).GetSafeNormal2D();
	const float Length = FVector::Dist2D(A, B);
	const int32 Arrows = PathArrowPool->GetInstanceCount();
	const FQuat Flat = FRotationMatrix::MakeFromZX(Along, FVector::UpVector).ToQuat(); // tip along the path, local X up
	for (int32 i = 0; i < Arrows; ++i)
	{
		const float T = (i + 0.5f) / Arrows;
		const float Wave = FMath::Max(0.f, FMath::Sin((T * 6.f - Time * 2.f) * PI)); // a glow running toward the field
		const float S = 0.45f + 0.25f * Wave;
		Scratch.Add(FTransform(Flat, A + Along * (T * Length) + FVector(0.f, 0.f, 12.f), FVector(S * 0.25f, S, S * 0.8f))); // flattened on local X = up
	}
	PathArrowPool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
	Scratch.Reset();

	// The merfolk floats a little and sways its tail.
	const FVector Spot = MerfolkLocation();
	const float Yaw = (PlayerStartTransform().GetLocation() - Spot).Rotation().Yaw;
	Merfolk->SetWorldLocationAndRotation(Spot + FVector(0.f, 0.f, 10.f + 8.f * FMath::Sin(Time * 1.1f)), FRotator(2.f * FMath::Sin(Time * 0.8f), Yaw + 6.f * FMath::Sin(Time * 0.5f), 0.f));
}

void ATKOceanDirector::UpdateWorldLook()
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	ShownWorld = Econ ? Econ->GetWorldIndex() : 0;
	const TKCatch::FWorldDef& W = TKCatch::World(ShownWorld);
	if (FloorMid)
	{
		FloorMid->SetVectorParameterValue(TEXT("Color"), FLinearColor(W.Floor[0], W.Floor[1], W.Floor[2]));
	}
	LaidOutTerritory = -1; // the field sign names the world
}

void ATKOceanDirector::UpdateBoss(float Dt, float Time)
{
	using namespace TKCatchLook;
	const UTKEconomySubsystem* Econ = GetEconomy();
	const bool bActive = Econ && Econ->IsBossActive();
	const FVector Center = CatchFieldCenter(LaidOutTerritory);
	const float FieldR = CatchFieldRadius(LaidOutTerritory);
	if (bActive != bBossShown)
	{
		bBossShown = bActive;
		if (bActive)
		{
			const TKCatch::FWorldDef& W = TKCatch::World(Econ->GetWorldIndex());
			BossBorn = Time;
			BossStunnedUntil = -1.f;
			BossAngle = FMath::FRandRange(0.f, 2.f * PI);
			BossPos = Center + FVector(FMath::Cos(BossAngle), FMath::Sin(BossAngle), 0.f) * (0.6f * FieldR) + FVector(0.f, 0.f, 300.f);
			if (BossMid)
			{
				BossMid->SetVectorParameterValue(TEXT("Color"), FLinearColor(W.Boss[0], W.Boss[1], W.Boss[2]));
			}
			Synth->PlaySwarm();
			Popup(BossPos + FVector(0.f, 0.f, 320.f), FString::Printf(TEXT("BOSS: %s!\nHarpune (Taste 2) · Sonar (F) betäubt"), UTF8_TO_TCHAR(W.BossName)), FLinearColor(1.f, 0.3f, 0.25f), 2.f);
			AddTrauma(0.4f);
		}
		else
		{
			SpawnBubbles(BossPos, 25, 200.f); // swam off: time up, surfaced or travelled
		}
	}
	if (bActive && Time >= BossStunnedUntil)
	{
		const bool bChased = FVector::Dist2D(PlayerLocation(), BossPos) < 600.f;
		BossAngle += Dt * (bChased ? 0.55f : 0.25f) * TKCatch::World(Econ->GetWorldIndex()).SpeedMult;
		const FVector Target = Center + FVector(FMath::Cos(BossAngle), FMath::Sin(BossAngle), 0.f) * (0.6f * FieldR)
			+ FVector(0.f, 0.f, 300.f + 80.f * FMath::Sin(Time * 0.7f));
		BossPos = FMath::VInterpTo(BossPos, Target, Dt, 2.f);
	}

	// Mantle pulses like a jelly and swells on a hit; arms trail below and sway.
	const float Grow = bBossShown ? FMath::Clamp(Time - BossBorn, 0.f, 1.f) : 0.f;
	const float Flash = 1.f + 0.15f * FMath::Clamp(1.f - (Time - BossHitTime) / 0.2f, 0.f, 1.f);
	const float S = 4.2f * Grow * Flash;
	const float Pulse = FMath::Sin(Time * 2.f);
	const FQuat Facing = FRotator(0.f, FMath::RadiansToDegrees(BossAngle) + 90.f, 0.f).Quaternion();
	BossPool->UpdateInstanceTransform(0, S > 0.f ? FTransform(Facing, BossPos, FVector(S * (1.f - 0.06f * Pulse), S * (1.f - 0.06f * Pulse), S * 0.8f * (1.f + 0.1f * Pulse))) : Hidden(BossPos), true, true, true);
	for (int32 k = 0; k < NumBossArms; ++k)
	{
		const float A = 2.f * PI * k / NumBossArms + 0.3f * FMath::Sin(Time * 1.3f + k);
		const FVector Dir = FVector(0.35f * FMath::Cos(A), 0.35f * FMath::Sin(A), -1.f).GetSafeNormal();
		const FVector ArmRoot = BossPos + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (S * 30.f) - FVector(0.f, 0.f, S * 25.f);
		const float Len = S * 70.f;
		Scratch.Add(S > 0.f ? FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), ArmRoot + Dir * (0.5f * Len), FVector(S * 0.12f, S * 0.12f, Len / 100.f)) : Hidden(ArmRoot));
	}
	BossArmPool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
	Scratch.Reset();
}

void ATKOceanDirector::UpdateDrones(float Dt, float Time)
{
	UTKEconomySubsystem* Econ = GetEconomy();
	const int32 Want = FMath::Min(TKCatch::DroneCount(Econ ? Econ->GetGearLevel(TKCatch::Gear_Drones) : 0), TKCatchLook::MaxDrones);
	const FVector Center = CatchFieldCenter(LaidOutTerritory);
	while (Drones.Num() < Want)
	{
		FTKCatchDrone& D = Drones.AddDefaulted_GetRef();
		D.Pos = Center + FVector(0.f, 0.f, 320.f);
		D.Cooldown = 1.f;
	}
	Drones.SetNum(Want); // a reset takes them away again
	for (int32 d = 0; d < Drones.Num(); ++d)
	{
		FTKCatchDrone& D = Drones[d];
		D.Cooldown -= Dt;
		if (D.Target != INDEX_NONE && !Creatures[D.Target].bAlive)
		{
			D.Target = INDEX_NONE;
		}
		if (D.Target == INDEX_NONE && D.Cooldown <= 0.f)
		{
			double Best = TNumericLimits<double>::Max();
			for (int32 i = 0; i < Creatures.Num(); ++i)
			{
				const bool bTaken = Drones.ContainsByPredicate([i](const FTKCatchDrone& O) { return O.Target == i; });
				const double Dist = FVector::DistSquared(Creatures[i].Pos, D.Pos);
				if (Creatures[i].bAlive && !bTaken && Dist < Best)
				{
					Best = Dist;
					D.Target = i;
				}
			}
		}
		const float A = Time * 0.4f + 2.f * PI * d / FMath::Max(1, Want);
		const FVector Goal = D.Target != INDEX_NONE ? Creatures[D.Target].Pos : Center + FVector(450.f * FMath::Cos(A), 450.f * FMath::Sin(A), 320.f);
		D.Pos += (Goal - D.Pos).GetClampedToMaxSize(380.f * Dt);
		if (D.Target != INDEX_NONE && FVector::Dist(D.Pos, Goal) < TKCatch::DroneRadius)
		{
			DroneCatchSum += CatchAt(D.Target, D.Pos, 0);
			SpawnBubbles(D.Pos, 4, 30.f);
			D.Cooldown = TKCatch::DroneInterval;
			D.Target = INDEX_NONE;
		}
	}
	DronePopupTimer -= Dt;
	if (DronePopupTimer <= 0.f)
	{
		DronePopupTimer = 1.f;
		if (DroneCatchSum > 0.0 && FVector::Dist2D(PlayerLocation(), Center) < 2500.f)
		{
			Popup(Center + FVector(0.f, 0.f, 380.f), TEXT("Drohnen +") + TKEcon::FormatNumber(DroneCatchSum), TKCatchLook::Plankton, 0.9f);
		}
		DroneCatchSum = 0.0;
	}
}

void ATKOceanDirector::UpdateCatchVisuals(float Time)
{
	using namespace TKCatchLook;
	auto Flush = [this](UInstancedStaticMeshComponent* Pool)
	{
		Pool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
		Scratch.Reset();
	};
	// Where and how big each animal is drawn: grows in at birth, shrinks into the net when caught.
	auto Visual = [Time](const FTKCatchCreature& C, FVector& OutPos) -> float
	{
		const bool bPulled = C.CaughtT >= 0.f;
		OutPos = bPulled ? FMath::Lerp(C.Pos, C.CatchTarget, C.CaughtT) : C.Pos;
		if (!C.bAlive && !bPulled)
		{
			return 0.f;
		}
		const float Grow = FMath::Clamp((Time - C.Born) / 0.5f, 0.f, 1.f);
		return TKCatch::Species(C.Species).Size * Grow * (bPulled ? 1.f - C.CaughtT : 1.f);
	};

	for (const FTKCatchCreature& C : Creatures)
	{
		FVector P = C.Pos;
		const float S = C.Species == TKCatch::Sp_Plankton ? Visual(C, P) : 0.f;
		for (int32 k = 0; k < SpecksPer; ++k)
		{
			const float A = C.Phase + k * (2.f * PI / SpecksPer) + Time * 0.8f;
			const FVector Orbit(28.f * FMath::Cos(A), 28.f * FMath::Sin(A), 14.f * FMath::Sin(A * 2.f + Time));
			Scratch.Add(S > 0.f ? FTransform(FQuat::Identity, P + Orbit * (S * 10.f), FVector(S * (0.5f + 0.15f * (k % 3)))) : Hidden(P));
		}
	}
	Flush(SpeckPool);

	for (const bool bGold : { false, true })
	{
		for (const FTKCatchCreature& C : Creatures)
		{
			FVector P = C.Pos;
			const bool bMine = bGold ? C.Species == TKCatch::Sp_GoldJelly : C.Species == TKCatch::Sp_Jelly;
			const float S = bMine ? Visual(C, P) : 0.f;
			const float Pulse = FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * 2.4f + C.Phase)), 3.f);
			Scratch.Add(S > 0.f ? FTransform(FQuat::Identity, P, FVector(S * (1.f - 0.15f * Pulse), S * (1.f - 0.15f * Pulse), S * 0.6f * (1.f + 0.2f * Pulse))) : Hidden(P));
		}
		Flush(bGold ? GoldBellPool.Get() : BellPool.Get());
	}

	for (const FTKCatchCreature& C : Creatures)
	{
		FVector P = C.Pos;
		const bool bJelly = C.Species == TKCatch::Sp_Jelly || C.Species == TKCatch::Sp_GoldJelly;
		const float S = bJelly ? Visual(C, P) : 0.f;
		const float RimR = 45.f * S;
		const float SegLen = 40.f * S;
		for (int32 t = 0; t < JellyTentacles; ++t)
		{
			const float A = 2.f * PI * t / JellyTentacles + C.Phase;
			const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector Side(-Out.Y, Out.X, 0.f);
			FVector Seg = P + Out * RimR - FVector(0.f, 0.f, 12.f * S);
			for (int32 k = 0; k < JellySegments; ++k)
			{
				if (S <= 0.f)
				{
					Scratch.Add(Hidden(P));
					continue;
				}
				const float Wave = FMath::Sin(Time * 2.f - k * 0.7f + t + C.Phase);
				const FVector Dir = (FVector(0.f, 0.f, -1.f) - 0.5f * C.Heading + 0.35f * Wave * Side + 0.15f * Out).GetSafeNormal();
				Scratch.Add(Segment(Seg, Dir, SegLen, 0.012f));
				Seg += Dir * SegLen;
			}
		}
	}
	Flush(TentaclePool);

	for (const FTKCatchCreature& C : Creatures)
	{
		FVector P = C.Pos;
		const float S = C.Species == TKCatch::Sp_Lantern ? Visual(C, P) : 0.f;
		const FQuat Rot = FRotationMatrix::MakeFromX(C.Heading).ToQuat();
		Scratch.Add(S > 0.f ? FTransform(Rot, P, FVector(S, S * 0.45f, S * 0.55f)) : Hidden(P));
	}
	Flush(FishBodyPool);
	for (const FTKCatchCreature& C : Creatures)
	{
		FVector P = C.Pos;
		const float S = C.Species == TKCatch::Sp_Lantern ? Visual(C, P) : 0.f;
		const FVector Back = (-C.Heading + 0.25f * FMath::Sin(Time * 9.f + C.Phase) * FVector::CrossProduct(C.Heading, FVector::UpVector)).GetSafeNormal();
		// Cone apex points along its +Z: lay it on its side, apex into the body, fin spreading backwards.
		Scratch.Add(S > 0.f ? FTransform(FRotationMatrix::MakeFromZ(-Back).ToQuat(), P + Back * (55.f * S), FVector(S * 0.5f, S * 0.12f, S * 0.45f)) : Hidden(P));
	}
	Flush(FishTailPool);
	for (const FTKCatchCreature& C : Creatures)
	{
		FVector P = C.Pos;
		const float S = C.Species == TKCatch::Sp_Lantern ? Visual(C, P) : 0.f;
		const float Flicker = 0.85f + 0.15f * FMath::Sin(Time * 13.f + C.Phase);
		Scratch.Add(S > 0.f ? FTransform(FQuat::Identity, P + C.Heading * (70.f * S) + FVector(0.f, 0.f, 45.f * S), FVector(0.18f * S * Flicker)) : Hidden(P));
	}
	Flush(LurePool); // only the first Cap instances: the post caps behind them stay put

	UInstancedStaticMeshComponent* PropPools[3] = { StarCatchPool, CrabCatchPool, ReefCatchPool };
	for (int32 k = 0; k < 3; ++k)
	{
		const FPropSpecies& Def = PropSpecies[k];
		const bool bFallback = PropPools[k]->GetStaticMesh() == SphereMesh;
		for (const FTKCatchCreature& C : Creatures)
		{
			FVector P = C.Pos;
			const float S = C.Species == Def.Species ? Visual(C, P) : 0.f;
			if (S <= 0.f)
			{
				Scratch.Add(Hidden(P));
				continue;
			}
			// Crabs walk sideways (the mesh's +Y leads); fish wiggle their tail; starfish lie still.
			const float Yaw = C.Heading.Rotation().Yaw + (Def.Species == TKCatch::Sp_Crab ? -90.f : 0.f)
				+ (Def.Species == TKCatch::Sp_ReefFish ? 10.f * FMath::Sin(Time * 9.f + C.Phase) : Def.Species == TKCatch::Sp_Starfish ? C.Phase * 57.f : 0.f);
			const FVector Scale = bFallback ? Def.FallbackScale * S : FVector(S * Def.MeshScale);
			Scratch.Add(FTransform(FRotator(0.f, Yaw, 0.f), P + FVector(0.f, 0.f, CatchLift[k] * static_cast<float>(Scale.Z)), Scale));
		}
		Flush(PropPools[k]);
	}

	for (int32 d = 0; d < MaxDrones; ++d)
	{
		const bool bOn = Drones.IsValidIndex(d);
		const FVector P = bOn ? Drones[d].Pos + FVector(0.f, 0.f, 8.f * FMath::Sin(Time * 3.f + d)) : CatchFieldCenter();
		Scratch.Add(bOn ? FTransform(FQuat::Identity, P, FVector(0.35f, 0.35f, 0.22f)) : Hidden(P));
	}
	Flush(DronePool);
	for (int32 d = 0; d < MaxDrones; ++d)
	{
		const bool bOn = Drones.IsValidIndex(d);
		const FVector P = bOn ? Drones[d].Pos + FVector(0.f, 0.f, 8.f * FMath::Sin(Time * 3.f + d) - 30.f) : CatchFieldCenter();
		Scratch.Add(bOn ? FTransform(FRotator(180.f, 0.f, 0.f).Quaternion(), P, FVector(0.45f, 0.45f, 0.5f)) : Hidden(P)); // bag hangs apex-down
	}
	Flush(DroneNetPool);

	if (bSignsDue)
	{
		FieldSign->SetWorldRotation(FRotator(0.f, (PlayerLocation() - FieldSign->GetComponentLocation()).Rotation().Yaw, 0.f));
	}
}

void ATKOceanDirector::UpdateJellyHeart(float Time, float Pulse)
{
	using namespace TKCatchLook;
	if (!HeartTentaclePool || HeartTentaclePool->GetInstanceCount() != HeartTentacles * HeartSegments)
	{
		return; // BuildCatchField has not run
	}
	const FVector C = Heart->GetComponentLocation();
	const FVector S3 = Heart->GetComponentScale();
	HeartInner->SetWorldLocation(C - FVector(0.f, 0.f, 6.f * S3.Z));
	HeartInner->SetWorldScale3D(S3 * FVector(0.8f, 0.8f, 0.55f));

	const float RimR = 48.f * static_cast<float>(S3.X);         // engine sphere radius is 50
	const float RimZ = static_cast<float>(C.Z - 20.0 * S3.Z);   // tentacles hang from the bell margin
	for (int32 t = 0; t < HeartTentacles; ++t)
	{
		const float A = 2.f * PI * t / HeartTentacles;
		const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.f);
		const FVector Side(-Out.Y, Out.X, 0.f);
		FVector P(C.X + Out.X * RimR, C.Y + Out.Y * RimR, RimZ);
		for (int32 k = 0; k < HeartSegments; ++k)
		{
			// A wave runs down each tentacle; a stroke flares them outwards.
			const float Wave = FMath::Sin(Time * 1.7f - k * 0.55f + t * 0.9f);
			const FVector Dir = (FVector(0.f, 0.f, -1.f) + Out * (0.12f + 0.4f * Pulse) + Side * (0.3f * Wave)).GetSafeNormal();
			const float Thick = 0.02f * (1.f - k / float(HeartSegments + 2));
			Scratch.Add(Segment(P, Dir, HeartSegLen, Thick));
			P += Dir * HeartSegLen;
		}
	}
	HeartTentaclePool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
	Scratch.Reset();

	// Four horseshoe gonads seen through the bell (moon jelly), then four frilly oral arms.
	for (int32 g = 0; g < 4; ++g)
	{
		const float A = HALF_PI * g + PI / 4.f;
		const FVector At = C + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (16.f * S3.X) + FVector(0.f, 0.f, 4.f * S3.Z);
		Scratch.Add(FTransform(FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f).Quaternion(), At, FVector(0.22f, 0.1f, 0.06f) * S3.X));
	}
	for (int32 Arm = 0; Arm < OralArms; ++Arm)
	{
		const float A = HALF_PI * Arm;
		const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.f);
		FVector P = C - FVector(0.f, 0.f, 25.f * S3.Z);
		for (int32 k = 0; k < OralSegments; ++k)
		{
			const float Wave = FMath::Sin(Time * 1.2f - k * 0.6f + Arm * 1.7f);
			const FVector Dir = (FVector(0.f, 0.f, -1.f) + Out * (0.15f + 0.2f * Wave)).GetSafeNormal();
			const float Frill = 1.f + 0.25f * FMath::Sin(k * 2.1f + Time * 2.f);
			Scratch.Add(FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), P + Dir * 9.f, FVector(0.16f * Frill, 0.05f, 0.2f) * (1.f - k / 12.f)));
			P += Dir * 17.f;
		}
	}
	HeartOrganPool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
	Scratch.Reset();
}
