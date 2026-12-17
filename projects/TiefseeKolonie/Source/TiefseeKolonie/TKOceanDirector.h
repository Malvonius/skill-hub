#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "TKOceanDirector.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPostProcessComponent;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class ATKHUD;
class UTKEconomySubsystem;
class UTKSynth;

// Plain C++ runtime data for the director's animated pools.
struct FTKTierVisual
{
	TArray<FVector> Base;
	TArray<float> Phase;
	TArray<float> BornTime;
	int32 Shown = 0;
};

struct FTKMote
{
	FVector Offset = FVector::ZeroVector; // XY relative to the player, Z absolute
	float Speed = 30.f;
	float Phase = 0.f;
	float Scale = 0.04f;
};

struct FTKBubble
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Age = 0.f;
	float Life = 1.f;
	float Scale = 0.1f;
	bool bActive = false;
};

struct FTKKelp
{
	FVector Base = FVector::ZeroVector;
	float Height = 4.f;
	float Phase = 0.f;
};

struct FTKOrb
{
	FVector Pos = FVector::ZeroVector;
	float Phase = 0.f;
	float Born = -100.f;
	bool bActive = false;
};

/** A school of decorative fish circling far out in the water (no gameplay). */
struct FTKDecoSchool
{
	FVector Center = FVector::ZeroVector;
	FVector2D Radius = FVector2D(2000.f, 2000.f);
	float Height = 400.f;
	float Speed = 0.05f; // radians per second along its ellipse
	float Phase = 0.f;
};

/** A crab on the sea floor: scuttles sideways, pauses, turns (no gameplay). */
struct FTKCrab
{
	FVector Pos = FVector::ZeroVector;
	float Yaw = 0.f;
	float Dir = 1.f;     // +1 / -1: walking to its right or left
	float Timer = 0.f;   // seconds left in the current walk or pause
	float Phase = 0.f;
	float Scale = 0.3f;
	bool bWalking = false;
};

/** One animal in the catch field (plankton puff, jellyfish, lantern fish, golden jelly). */
struct FTKCatchCreature
{
	FVector Pos = FVector::ZeroVector;
	FVector Heading = FVector::ForwardVector;
	FVector CatchTarget = FVector::ZeroVector; // where a caught animal shrinks into the net
	int32 Species = 0;
	float Phase = 0.f;
	float Born = -100.f;
	float CaughtT = -1.f; // >=0: being pulled into the net
	float StunnedUntil = -1.f; // world time; the sonar freezes it until then
	bool bAlive = false;
};

/** A net drone that hunts the catch field on its own. */
struct FTKCatchDrone
{
	FVector Pos = FVector::ZeroVector;
	float Cooldown = 0.f;
	int32 Target = -1;
};

/**
 * Builds and animates the walkable deep-sea world from engine basic shapes: the heart jellyfish on its
 * plaza, a ring of eight colony stations (terminal, hologram sign, creature swarm), the volcano vent,
 * the drift monolith, kelp, rocks, sinking wrecks and plankton clouds. One aggregated tick drives every
 * creature, mote and bubble. The first-person diver asks it what the crosshair points at
 * (DescribeTarget) and uses it (UseTarget).
 */
UCLASS()
class ATKOceanDirector : public AActor
{
	GENERATED_BODY()

public:
	ATKOceanDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Prompt and accent color for a component under the crosshair. False if it is not usable. */
	bool DescribeTarget(const UPrimitiveComponent* Comp, int32 BuyMode, FString& OutPrompt, FLinearColor& OutColor) const;
	/** Uses it. BuyMode: 1, 10 or -1 (max). Returns true when holding the button should repeat. */
	bool UseTarget(UPrimitiveComponent* Comp, int32 BuyMode);
	/** The usable component under the crosshair glows and grows a little. */
	void SetHighlight(UPrimitiveComponent* Comp) { Highlighted = Comp; }
	/** 0..1 screen-shake strength (0 when effects are off). The diver shakes its camera with it. */
	float GetShake() const;

	/** Where the player spawns: on the plaza, looking at the heart. */
	static FTransform PlayerStartTransform();
	/** Safe zone around the heart and the station ring: air refills there, nothing can be caught. */
	static constexpr float SafeZoneRadius = 1800.f;
	/** Lit path from the heart plaza to the near edge of the catch field. */
	static FVector PathStart();
	static FVector PathEnd();
	/** Nerea, the merfolk who sells catch gear (the gear tree). */
	static FVector MerfolkLocation();
	static bool IsInSafeZone(const FVector& At);
	/** Hand net swing from the eye: catches every animal inside the net ring. Returns how many were caught. */
	int32 SwingNet(const FVector& Eye, const FVector& Forward);
	/** Harpoon: catches the first animal along the aim line within range. Returns true on a hit. */
	bool FireHarpoon(const FVector& Eye, const FVector& Forward);
	/** Suction tube, called every frame while held: pulls calm animals in the cone toward the mouth. Returns catches. */
	int32 Suck(const FVector& Eye, const FVector& Forward, float Dt);
	/** Sonar: stuns every animal within range. Returns how many. */
	int32 SonarPulse(const FVector& At);
	/** Catch ground at a Revier level: it grows and moves outward (TKCatch::FieldRadius / FieldShift). */
	static FVector CatchFieldCenter(int32 Territory = 0);
	static float CatchFieldRadius(int32 Territory = 0);
	/** The largest Revier level: the ground it will cover stays free of rocks, plants and houses from the start. */
	static int32 MaxTerritory();

	/** Centre of the heart plaza (the spawn faces it). */
	static FVector HeartLocation();
private:
	// Economy events
	void HandlePurchased(int32 Tier, int32 Count, bool bFirstOfTier);
	void HandleUpgrade(int32 UpgradeId);
	void HandleEruption(int32 LavaGained);
	void HandleRelicFound(int32 RelicId);
	void HandleReset();
	void HandleDrift(int32 PlatesGained);

	// Uses
	void UseHeart();
	bool UseTerminal(int32 Tier, int32 BuyMode);
	void UseFish();
	void UseWreck();
	void UseVent();
	void UseMonolith();

	// World building
	void BuildGround();
	void BuildStations();
	void BuildLandmarks();
	void BuildAtlantis();

	// Per-frame
	void UpdateCreatures(float Time);
	void UpdateStations(float Dt, float Time);
	void UpdateKelp(float Time);
	void UpdateSnow(float Dt, float Time);
	void UpdateBubbles(float Dt);
	void UpdateOrbs(float Dt, float Time);
	void UpdateHeart(float Dt, float Time);
	void UpdateFish(float Dt, float Time);
	void UpdateWreck(float Dt, float Time);
	void UpdateLandmarks(float Time);
	void UpdateAtmosphere(float Dt);
	void UpdateAtlantis(float Time);
	void BuildCatchField();
	void UpdateCatchField(float Dt, float Time);
	void UpdateCatchVisuals(float Time);
	void UpdateDrones(float Dt, float Time);
	/** Floor tint and field sign of the current world. */
	void UpdateWorldLook();
	/** Lit path + arrows from the heart to the field, and the merfolk who keeps the gear tree. */
	void BuildPathAndMerfolk();
	void UpdatePathAndMerfolk(float Time);

	/** Boss swims in when the economy calls it, circles the field, flees the diver; drawn here too. */
	void UpdateBoss(float Dt, float Time);
	static constexpr float BossRadius = 230.f; // hit sphere (cm)
	void SpawnCreature(FTKCatchCreature& C, float Time);
	/** Grants the catch and starts the pull-in; returns the plankton gained. */
	double CatchAt(int32 Index, const FVector& Into, int32 Streak, double Mult = 1.0);
	/** Counts a catch toward the combo streak and returns the new streak. */
	int32 BumpStreak();
	/** Sound, popup and shake for a tool's catches. */
	void CatchFeedback(const FVector& At, double Sum, int32 Caught);
	void UpdateJellyHeart(float Time, float Pulse);
	static constexpr int32 NumPlantKinds = 6; // coral, fan coral, brain coral, anemone, sea grass, starfish
	void BuildDecor();
	int32 CurrentTerritory() const;
	void LayoutFieldRing(); // posts, light and sign at the current Revier size
	void UpdateDecor(float Dt, float Time);
	/** True away from stations, landmarks, the plaza ring, the spawn and the catch field: free sea floor. */
	static bool IsOpenFloor(const FVector& P);

	// Helpers
	void SpawnBubbles(const FVector& At, int32 Count, float Spread);
	void Popup(const FVector& At, const FString& Text, const FLinearColor& Color, float Scale = 1.f);
	void AddTrauma(float Amount);
	void RefreshDrone();
	void SetFishActive(bool bActive);
	void SetWreckActive(bool bActive);
	int32 TerminalIndex(const UPrimitiveComponent* Comp) const;
	bool IsTerminalVisible(int32 Tier) const;
	float HighlightScale(const UPrimitiveComponent* Comp) const;
	FVector PlayerLocation() const;
	static FVector StationAnchor(int32 Tier);
	static FVector VolcanoLocation();
	static FVector VentLocation();
	static FVector MonolithLocation();
	UStaticMeshComponent* MakePart(const TCHAR* Name, UStaticMesh* Mesh, bool bCollide);
	UInstancedStaticMeshComponent* MakePool(UInstancedStaticMeshComponent* Pool, UStaticMesh* Mesh, int32 Count, bool bShadows);
	UMaterialInstanceDynamic* MakeColor(const FLinearColor& Color, float Glow = 0.f);
	ATKHUD* GetTKHUD() const;
	UTKEconomySubsystem* GetEconomy() const;
	bool IntenseEffects() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> PostFX;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTKSynth> Synth;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Floor;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> HeartBase;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Heart;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> HeartLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Fish;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FishLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Wreck;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> WreckLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Volcano;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Vent;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Merfolk;    // keeper of the gear tree (Blender SM_Merfolk)
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> MerfolkHit; // hidden, for the use trace
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> VentLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> CraterLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Monolith;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> MonolithLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> VentSign;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> MonolithSign;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> SnowPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BubblePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> RockPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> KelpPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> OrbPool;
	// Sunken Atlantis: plaza, rune columns, temple, column avenue, city skyline behind the cliffs
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> StonePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> ColumnPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> DomePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> SpirePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> RunePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> TowerPool; // skyline towers (Blender kit)
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> HousePool; // temple houses (Blender kit)
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> RelicPool; // found relics glow on the temple's pedestals
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> TempleLight;
	// Catch field and the realistic heart jellyfish
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> SpeckPool;     // plankton puffs
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BellPool;      // jellyfish bells
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> GoldBellPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> TentaclePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> FishBodyPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> FishTailPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> LurePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> DronePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> DroneNetPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> FieldPostPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> FieldDotPool;  // glowing floor ring of the catch field
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> SafeDotPool;   // green floor ring of the safe zone
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> FieldBeamPool; // light column over the field, seen from afar
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> HeartTentaclePool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> HeartOrganPool; // gonads + oral arms
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> PathDotPool;    // lit path from the heart to the field
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> PathArrowPool;  // arrows on it, pointing to the field
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BossPool;       // the world boss's mantle
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BossArmPool;    // its arms
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> HeartInner;               // inner bell layer
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FieldLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> FieldSign;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> StarCatchPool;  // catchable starfish
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> CrabCatchPool;  // catchable crabs
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> ReefCatchPool;  // catchable reef fish
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> DecoFishPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> CrabPool;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UInstancedStaticMeshComponent>> PlantPools; // one per TKDecorLook::Plants entry
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UInstancedStaticMeshComponent>> TierPools;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPointLightComponent>> TierLights;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> StationBases;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> Terminals;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UTextRenderComponent>> Signs;

	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> TerminalMids;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> VentMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MonolithMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RuneMid;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> NeonMaterial; // optional, made by init_unreal.py: Color + Glow
	UPROPERTY() TObjectPtr<UMaterialInterface> JellyMaterial; // optional translucent fresnel flesh (init_unreal.py)
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FloorMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BossMid;

	TWeakObjectPtr<UPrimitiveComponent> Highlighted;
	TArray<FTKTierVisual> TierVisuals;
	TArray<FTKMote> Snow;
	TArray<FTKBubble> Bubbles;
	TArray<FTKKelp> Kelp;
	TArray<FTKOrb> Orbs;
	TArray<FTKCatchCreature> Creatures;
	TArray<FTKCatchDrone> Drones;
	TArray<FTransform> Scratch; // reused per pool for batched instance updates
	TArray<FTKDecoSchool> Schools;
	TArray<FVector> DecoFishOffset; // per fish: place in its school (forward, side, up)
	TArray<FVector2D> DecoFishLook; // per fish: x = scale, y = wiggle phase
	TArray<FTKCrab> Crabs;
	TArray<TArray<FTransform>> PlantSway; // rest transforms of the plants that sway (empty for rigid ones)
	float CrabLift = 0.f;                 // 0 for the Blender crab (pivot on the floor), half height for the fallback sphere
	float CatchSpawnTimer = 0.f;
	int32 LaidOutTerritory = -1; // Revier level the field ring was last laid out for
	int32 ShownWorld = -1;       // world whose floor tint and sign are shown
	bool bBossShown = false;     // boss visible (mirrors the economy's fight)
	FVector BossPos = FVector::ZeroVector;
	float BossAngle = 0.f;
	float BossBorn = -100.f;
	float BossStunnedUntil = -1.f;
	float BossHitTime = -100.f;
	float CatchLift[3] = {};     // per catchable prop species: 0 for Blender meshes (pivot on the floor), sphere half height else
	int32 CatchStreak = 0;
	double LastCatchTime = -10.0;
	double DroneCatchSum = 0.0; // drone catches are summed into one popup a second
	float DronePopupTimer = 0.f;
	int32 NextBubble = 0;

	float Trauma = 0.f;
	float HeartPunch = 0.f;
	float HeartGlow = 0.f;
	float FogFlash = 0.f;
	float SignTimer = 0.f;
	bool bSignsDue = false; // signs rebuild their text a few times a second, not every frame
	float OrbTimer = 0.f;
	int32 OrbStreak = 0;
	double LastOrbTime = -10.0;
	float FishT = -1.f;          // <0: no swarm
	float FishCountdown = 20.f;  // seconds until the next swarm
	float WreckT = -1.f;         // <0: no wreck; 0..1 sinking; 1..2 resting on the floor
	float WreckCountdown = 30.f; // seconds until the next wreck
	FVector WreckSpot = FVector::ZeroVector;
	int32 BuyStreak = 0;
	float AppliedSoundVolume = 1.f;
	double LastBuyTime = -10.0;
	double HitStopEndRealTime = 0.0;
};
