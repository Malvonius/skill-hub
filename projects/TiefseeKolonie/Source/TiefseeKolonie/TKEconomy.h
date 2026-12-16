#pragma once

#include "CoreMinimal.h"
#include "TKEconomy.generated.h"

/** Pure economy math and static game data. No UObject state: easy to test. */
namespace TKEcon
{
	constexpr int32 NumTiers = 8;
	constexpr int32 NumUpgrades = 15;
	constexpr int32 NumRelics = 6;
	constexpr int32 NumLavaNodes = 5;
	constexpr double StartCash = 15.0;

	struct FTierDef
	{
		const TCHAR* Name;
		const TCHAR* Blurb;
		double BaseCost;
		double CostRate;   // cost(n) = BaseCost * CostRate^n
		double BaseProd;   // plankton per second per unit
		FLinearColor Color;
	};

	enum EUpgrade : int32
	{
		Up_Lanterns = 0,     // light decays 50% slower
		Up_EchoPing,         // heart click = 5 s of production
		Up_CurrentNet,       // golden swarms appear
		Up_KrillSymbiosis,   // krill x4
		Up_PressureHull,     // offline cap 24 h, offline rate 100%
		Up_Bioluminescence,  // light bonus up to x2
		Up_CathedralChoir,   // cathedrals x3
		Up_TrenchFertilizer, // trench gardens x3
		Up_ForgeGlow,        // hadal forges x3
		Up_LeviathanSong,    // everything x2
		Up_DeepSonar,        // research 1..5 (Up_DeepSonar..Up_PrimordialCode): each everything x2
		Up_PressureGenome,
		Up_AbyssCrystal,
		Up_TideEngine,
		Up_PrimordialCode
	};

	struct FUpgradeDef
	{
		const TCHAR* Name;
		const TCHAR* Desc;
		double Cost;
		int32 RequiredTier; // shown once the player owns one unit of this tier
	};

	/** Wreck finds: permanent rule changes that survive every eruption. */
	enum ERelic : int32
	{
		Re_Figurehead = 0,   // all creatures x1.5
		Re_BrassLantern,     // light never drops below 30
		Re_Logbook,          // offline always at 100%
		Re_ShipBell,         // heart click x3, +25 light
		Re_Compass,          // Rausch lasts 24 s
		Re_TreasureChest     // every run starts with 10 krill nets
	};

	struct FRelicDef
	{
		const TCHAR* Name;
		const TCHAR* Desc;
	};

	/** Lava veins: bought with lava. Spending keeps the lava bonus (it counts all lava ever earned). */
	enum ELavaNode : int32
	{
		Ln_MagmaPulse = 0,   // heart beats by itself every 2 s
		Ln_CurrentMemory,    // runs start with the first three upgrades
		Ln_GlowCore,         // each lava +35% instead of +25%
		Ln_SwarmCall,        // golden swarms twice as often
		Ln_WreckMagnet       // two wrecks per run instead of one
	};

	struct FLavaNodeDef
	{
		const TCHAR* Name;
		const TCHAR* Desc;
	};

	const FLavaNodeDef& LavaNode(int32 Index);
	/** Price of the next vein: 1, 2, 4, 7, 12 lava by number already bought. */
	int32 LavaNodeCost(int32 NodesOwned);

	const FTierDef& Tier(int32 Index);
	const FRelicDef& Relic(int32 Index);
	const FUpgradeDef& Upgrade(int32 Index);

	double NextCost(int32 TierIndex, int32 Owned);
	/** Cost of buying Count units starting at Owned (closed-form geometric sum). */
	double BulkCost(int32 TierIndex, int32 Owned, int32 Count);
	/** Largest Count with BulkCost <= Cash. */
	int32 MaxAffordable(int32 TierIndex, int32 Owned, double Cash);

	/** x2 per reached threshold (25, 50, 100, 200, ...). */
	double MilestoneMult(int32 Owned);
	/** Next threshold above Owned, or 0 when none is left. */
	int32 NextMilestone(int32 Owned);

	/** Light 0..100. Below 30 production drops to x0.5, above it rises to x(1+Bonus). */
	double LightMult(double Light, bool bBioluminescence);

	/** Prestige currency for a run: sublinear, doubling needs 4x lifetime plankton. */
	/** Plates multiply lava gain by 1+sqrt(plates), so the run after a drift rebuilds lava fast. */
	int32 LavaGain(double LifetimeRun, double Plates = 0.0, bool bMagmaStream = false);

	/** Permanent lava milestones, reached by the best lava ever (kept through drifts). */
	constexpr double MagmaStreamLava = 1500.0;  // lava gain x1.5
	constexpr double HadalLava = 5000.0;        // tier 6 opens
	constexpr double EternalLightLava = 10000.0; // light stays at 100
	/** German hint for the next lava milestone above BestLava, empty when all are reached. */
	FString NextLavaMilestoneText(double BestLava);
	/** 1 + sqrt(lava): strong early, never runs away (a linear bonus made late runs last seconds). */
	double LavaMult(double Lava, bool bGlowCore = false);

	/** Second prestige: drift resets lava and veins for Platten (plates). */
	constexpr double LavaPerPlate = 2e6;
	int32 PlateGain(double Lava);
	double PlateMult(double Plates);
	/** Deeper tiers open with progress: tier 5 at 100 lava, 6 at 5000 (best lava ever), 7 with the first drift. */
	bool IsTierOpen(int32 TierIndex, double BestLava, int32 Drifts);
	/** Short German hint how a closed tier opens. */
	FString TierGateText(int32 TierIndex);
	constexpr int32 MinLavaForEruption = 2;

	FString FormatNumber(double Value);
	FString FormatRate(double Value);
	FString FormatTime(double Seconds);
}

/** Everything that is saved. Plain data; rules live in UTKEconomySubsystem. */
USTRUCT()
struct FTKEconomyState
{
	GENERATED_BODY()

	UPROPERTY() double Cash = TKEcon::StartCash;
	UPROPERTY() double LifetimeRun = 0.0;
	UPROPERTY() double LifetimeTotal = 0.0;
	UPROPERTY() TArray<int32> Owned;
	UPROPERTY() int32 UpgradeMask = 0;
	UPROPERTY() double Light = 100.0;
	UPROPERTY() double Lava = 0.0;
	UPROPERTY() int32 Eruptions = 0;
	UPROPERTY() int32 RelicMask = 0;   // kept through eruptions
	UPROPERTY() int32 LavaNodeMask = 0; // kept through eruptions
	UPROPERTY() double LavaSpent = 0.0; // Lava stays the lifetime total
	UPROPERTY() int32 WrecksThisRun = 0; // opened wrecks; reset by an eruption
	UPROPERTY() double Plates = 0.0;     // kept through everything
	UPROPERTY() int32 Drifts = 0;
	UPROPERTY() TArray<int32> Gear;      // catch gear levels (TKCatch::EGear); kept through everything but a full reset
	UPROPERTY() double BestLava = 0.0;  // max lava ever; kept through drifts (milestones)
	UPROPERTY() int32 World = 0;        // TKCatch world the diver hunts in; kept through everything but a full reset
	UPROPERTY() int32 BossMask = 0;     // bit w: boss of world w beaten; kept through everything but a full reset

	FTKEconomyState() { Owned.SetNumZeroed(TKEcon::NumTiers); }

	/** Repairs data read from disk (trust boundary). */
	void Sanitize();
};
