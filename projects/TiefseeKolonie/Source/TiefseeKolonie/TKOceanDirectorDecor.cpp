// Decorative sea life: fish schools in the distance, crabs on the floor, corals, anemones, sea grass, starfish.
// Pure scenery: nothing here touches the economy, collides or can be clicked.

#include "TKOceanDirector.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace TKDecorLook
{
	constexpr int32 SchoolCount = 6;
	constexpr int32 FishPerSchool = 12;
	constexpr int32 CrabCount = 14;
	constexpr float CrabSpeed = 45.f;       // cm/s, sideways
	constexpr float CrabRange = 5000.f;     // crabs stay inside this radius
	constexpr int32 ReefCount = 14;         // coral patches the plants cluster around
	const FVector FallbackFishScale(1.f, 0.3f, 0.45f); // engine sphere shaped like a fish
	const FLinearColor FallbackFishColor(0.2f, 0.45f, 0.8f);
	const FLinearColor FallbackCrabColor(0.85f, 0.3f, 0.1f);

	struct FPlant
	{
		const TCHAR* Path;
		int32 Count;
		float MinScale, MaxScale;
		float Spread;     // cm around a reef centre; 0 = anywhere on the open floor
		float SwayDeg;    // 0 = rigid
	};
	// Order matches ATKOceanDirector::NumPlantKinds.
	const FPlant Plants[] = {
		{ TEXT("/Game/Props/SM_Coral.SM_Coral"),           45, 0.8f, 1.8f, 420.f, 0.f },
		{ TEXT("/Game/Props/SM_FanCoral.SM_FanCoral"),     25, 1.0f, 2.2f, 420.f, 3.f },
		{ TEXT("/Game/Props/SM_BrainCoral.SM_BrainCoral"), 30, 0.6f, 1.6f, 420.f, 0.f },
		{ TEXT("/Game/Props/SM_Anemone.SM_Anemone"),       40, 0.6f, 1.3f, 420.f, 5.f },
		{ TEXT("/Game/Props/SM_SeaGrass.SM_SeaGrass"),    220, 0.7f, 1.5f, 0.f,   7.f },
		{ TEXT("/Game/Props/SM_Starfish.SM_Starfish"),     35, 0.4f, 0.8f, 0.f,   0.f },
	};

	UStaticMesh* LoadMesh(const TCHAR* Path)
	{
		return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void ATKOceanDirector::BuildDecor()
{
	using namespace TKDecorLook;
	static_assert(UE_ARRAY_COUNT(Plants) == NumPlantKinds, "one pool per plant kind");
	UMaterialInterface* VertexMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKVertex.M_TKVertex"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	FRandomStream Rng(77);

	// Plants: corals and anemones cluster in reef patches, grass and starfish spread over the open floor.
	TArray<FVector> Reefs;
	for (int32 Tries = 0; Reefs.Num() < ReefCount && Tries < 500; ++Tries)
	{
		const float A = Rng.FRandRange(0.f, 2.f * PI);
		const float R = Rng.FRandRange(1200.f, 4800.f);
		const FVector P(R * FMath::Cos(A), R * FMath::Sin(A), 0.f);
		if (IsOpenFloor(P))
		{
			Reefs.Add(P);
		}
	}
	if (Reefs.IsEmpty())
	{
		Reefs.Add(FVector(0.f, -3000.f, 0.f));
	}
	PlantSway.SetNum(NumPlantKinds);
	for (int32 Kind = 0; Kind < NumPlantKinds; ++Kind)
	{
		const FPlant& Def = Plants[Kind];
		UStaticMesh* Mesh = LoadMesh(Def.Path);
		if (!Mesh || !VertexMat)
		{
			UE_LOG(LogTemp, Warning, TEXT("Tiefsee: %s or M_TKVertex missing (the editor start imports them), plant skipped"), Def.Path);
			continue;
		}
		UInstancedStaticMeshComponent* Pool = PlantPools[Kind];
		MakePool(Pool, Mesh, 0, Def.SwayDeg < 6.f); // grass casts no shadow: cheaper and softer
		Pool->SetMaterial(0, VertexMat);
		Scratch.Reset();
		for (int32 i = 0; i < Def.Count; ++i)
		{
			FVector P;
			int32 Tries = 0;
			do
			{
				const FVector Around = Def.Spread > 0.f ? Reefs[Rng.RandRange(0, Reefs.Num() - 1)] : FVector::ZeroVector;
				const float A = Rng.FRandRange(0.f, 2.f * PI);
				const float R = Def.Spread > 0.f ? Rng.FRandRange(0.f, Def.Spread) : Rng.FRandRange(900.f, 5000.f);
				P = Around + FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.f);
			} while (!IsOpenFloor(P) && ++Tries < 20);
			Scratch.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), P, FVector(Rng.FRandRange(Def.MinScale, Def.MaxScale))));
		}
		Pool->AddInstances(Scratch, false, true, false);
		if (Def.SwayDeg > 0.f)
		{
			PlantSway[Kind] = Scratch;
		}
		Scratch.Reset();
	}

	// Fish schools: each circles its own ellipse far from the player, at a different depth and pace.
	UStaticMesh* FishMesh = LoadMesh(TEXT("/Game/Props/SM_ReefFish.SM_ReefFish"));
	MakePool(DecoFishPool, FishMesh ? FishMesh : SphereMesh.Get(), SchoolCount * FishPerSchool, false);
	DecoFishPool->SetMaterial(0, FishMesh && VertexMat ? VertexMat : static_cast<UMaterialInterface*>(MakeColor(FallbackFishColor)));
	Schools.SetNum(SchoolCount);
	DecoFishOffset.SetNum(SchoolCount * FishPerSchool);
	DecoFishLook.SetNum(SchoolCount * FishPerSchool);
	for (int32 s = 0; s < SchoolCount; ++s)
	{
		FTKDecoSchool& School = Schools[s];
		School.Center = FVector(Rng.FRandRange(-1500.f, 1500.f), Rng.FRandRange(-1500.f, 1500.f), 0.f);
		School.Radius = FVector2D(Rng.FRandRange(2200.f, 4200.f), Rng.FRandRange(2200.f, 4200.f));
		School.Height = Rng.FRandRange(350.f, 1000.f);
		School.Speed = Rng.FRandRange(0.035f, 0.06f) * (Rng.FRand() < 0.5f ? -1.f : 1.f);
		School.Phase = Rng.FRandRange(0.f, 2.f * PI);
		const float Size = Rng.FRandRange(0.22f, 0.4f);
		for (int32 f = 0; f < FishPerSchool; ++f)
		{
			const int32 i = s * FishPerSchool + f;
			DecoFishOffset[i] = FVector(Rng.FRandRange(-180.f, 180.f), Rng.FRandRange(-140.f, 140.f), Rng.FRandRange(-70.f, 70.f));
			DecoFishLook[i] = FVector2D(Size * Rng.FRandRange(0.85f, 1.15f), Rng.FRandRange(0.f, 2.f * PI));
		}
	}

	// Crabs: on open sand, each with its own walk rhythm.
	UStaticMesh* CrabMesh = LoadMesh(TEXT("/Game/Props/SM_Crab.SM_Crab"));
	MakePool(CrabPool, CrabMesh ? CrabMesh : SphereMesh.Get(), CrabCount, true);
	CrabPool->SetMaterial(0, CrabMesh && VertexMat ? VertexMat : static_cast<UMaterialInterface*>(MakeColor(FallbackCrabColor)));
	CrabLift = CrabMesh ? 0.f : 50.f; // the engine sphere has its pivot in the middle
	Crabs.SetNum(CrabCount);
	for (FTKCrab& C : Crabs)
	{
		int32 Tries = 0;
		do
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float R = Rng.FRandRange(900.f, CrabRange - 200.f);
			C.Pos = FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.f);
		} while (!IsOpenFloor(C.Pos) && ++Tries < 50);
		C.Yaw = Rng.FRandRange(0.f, 360.f);
		C.Phase = Rng.FRandRange(0.f, 2.f * PI);
		C.Timer = Rng.FRandRange(0.f, 3.f);
		C.Scale = Rng.FRandRange(0.22f, 0.36f);
	}
}

void ATKOceanDirector::UpdateDecor(float Dt, float Time)
{
	using namespace TKDecorLook;
	if (Schools.IsEmpty())
	{
		return; // BuildDecor not run yet
	}

	// Fish: the school follows its ellipse; each fish keeps its slot, wiggles and drifts a little.
	const bool bFallbackFish = DecoFishPool->GetStaticMesh() == SphereMesh;
	Scratch.Reset();
	for (int32 s = 0; s < Schools.Num(); ++s)
	{
		const FTKDecoSchool& School = Schools[s];
		const float A = School.Phase + School.Speed * Time;
		const FVector Lead = School.Center + FVector(School.Radius.X * FMath::Cos(A), School.Radius.Y * FMath::Sin(A), School.Height + 80.f * FMath::Sin(0.23f * Time + School.Phase));
		const FVector Tangent = FVector(-School.Radius.X * FMath::Sin(A), School.Radius.Y * FMath::Cos(A), 0.f).GetSafeNormal() * FMath::Sign(School.Speed);
		const FRotator Facing = Tangent.Rotation();
		for (int32 f = 0; f < FishPerSchool; ++f)
		{
			const int32 i = s * FishPerSchool + f;
			const FVector2D Look = DecoFishLook[i];
			const float Phase = static_cast<float>(Look.Y);
			const FVector Drift(0.f, 25.f * FMath::Sin(0.7f * Time + Phase), 15.f * FMath::Sin(0.5f * Time + 2.f * Phase));
			const FVector Pos = Lead + Facing.RotateVector(DecoFishOffset[i] + Drift);
			const FRotator Rot(0.f, Facing.Yaw + 9.f * FMath::Sin(7.f * Time + Phase), 0.f); // swimming wiggle
			Scratch.Add(FTransform(Rot, Pos, bFallbackFish ? FallbackFishScale * Look.X : FVector(Look.X)));
		}
	}
	DecoFishPool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
	Scratch.Reset();

	// Crabs: walk sideways for a moment, stop, maybe turn; turn back at landmarks and the arena edge.
	for (FTKCrab& C : Crabs)
	{
		C.Timer -= Dt;
		if (C.Timer <= 0.f)
		{
			C.bWalking = !C.bWalking;
			C.Timer = C.bWalking ? FMath::FRandRange(0.8f, 2.5f) : FMath::FRandRange(1.f, 4.f);
			if (C.bWalking)
			{
				C.Dir = FMath::RandBool() ? 1.f : -1.f;
				C.Yaw += FMath::FRandRange(-40.f, 40.f);
			}
		}
		float Step = 0.f;
		if (C.bWalking)
		{
			const FVector Next = C.Pos + FRotator(0.f, C.Yaw, 0.f).RotateVector(FVector::RightVector) * (C.Dir * CrabSpeed * Dt);
			if (Next.Size2D() < CrabRange && IsOpenFloor(Next))
			{
				C.Pos = Next;
			}
			else
			{
				C.Dir = -C.Dir; // blocked: stop now and pick a new way on the next walk
				C.bWalking = false;
				C.Timer = FMath::FRandRange(0.5f, 2.f);
			}
			Step = FMath::Sin(18.f * Time + C.Phase);
		}
		const FVector Scale = CrabLift > 0.f ? FVector(C.Scale, C.Scale * 1.4f, C.Scale * 0.5f) : FVector(C.Scale);
		const FVector Pos = C.Pos + FVector(0.f, 0.f, CrabLift * Scale.Z + 1.5f * FMath::Abs(Step));
		Scratch.Add(FTransform(FRotator(0.f, C.Yaw, 4.f * Step), Pos, Scale));
	}
	CrabPool->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
	Scratch.Reset();

	// Soft plants lean with the current; the pivot sits at the root, so they bend from the floor.
	for (int32 Kind = 0; Kind < NumPlantKinds; ++Kind)
	{
		const TArray<FTransform>& Rest = PlantSway[Kind];
		if (Rest.IsEmpty() || PlantPools[Kind]->GetInstanceCount() != Rest.Num())
		{
			continue;
		}
		const float Amp = Plants[Kind].SwayDeg;
		for (const FTransform& T : Rest)
		{
			const FVector P = T.GetLocation();
			const float Wave = 0.6f * Time + 0.0015f * static_cast<float>(P.X + 0.7 * P.Y); // a slow swell rolls across the floor
			const FQuat Lean = FRotator(Amp * FMath::Sin(Wave), 0.f, Amp * 0.6f * FMath::Sin(1.3f * Wave + 1.f)).Quaternion();
			Scratch.Add(FTransform(Lean * T.GetRotation(), P, T.GetScale3D()));
		}
		PlantPools[Kind]->BatchUpdateInstancesTransforms(0, Scratch, true, true, false);
		Scratch.Reset();
	}
}
