#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TKCatch.h"
#include "TKEconomy.h"
#include "TKEconomySubsystem.generated.h"

class UTKSaveGame;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FTKOnPurchased, int32 /*Tier*/, int32 /*Count*/, bool /*bFirstOfTier*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTKOnUpgradeBought, int32 /*UpgradeId*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTKOnEruption, int32 /*LavaGained*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTKOnRelicFound, int32 /*RelicId*/);
DECLARE_MULTICAST_DELEGATE(FTKOnReset);
DECLARE_MULTICAST_DELEGATE_OneParam(FTKOnDrift, int32 /*PlatesGained*/);

/**
 * Owns the colony economy for the whole app session: survives map loads, ticks in real time
 * (also while paused or unfocused), saves every 15 s and on shutdown, grants offline progress.
 */
UCLASS()
class UTKEconomySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Read ---
	const FTKEconomyState& GetState() const { return State; }
	bool HasUpgrade(int32 Id) const { return (State.UpgradeMask & (1 << Id)) != 0; }
	bool IsLightUnlocked() const { return State.Owned[1] > 0; }
	bool HasLavaNode(int32 Id) const { return (State.LavaNodeMask & (1 << Id)) != 0; }
	int32 GetLavaNodeCount() const { return FMath::CountBits(static_cast<uint64>(State.LavaNodeMask)); }
	double GetLavaFree() const { return State.Lava - State.LavaSpent; }
	double GetLavaMult(double Lava) const { return TKEcon::LavaMult(Lava, HasLavaNode(TKEcon::Ln_GlowCore)); }
	bool HasRelic(int32 Id) const { return (State.RelicMask & (1 << Id)) != 0; }
	int32 GetRelicCount() const { return FMath::CountBits(static_cast<uint64>(State.RelicMask)); }
	/** After the first eruption: one wreck per run (two with the magnet vein), while finds are left. */
	bool IsWreckUnlocked() const
	{
		const int32 PerRun = HasLavaNode(TKEcon::Ln_WreckMagnet) ? 2 : 1;
		return State.Eruptions > 0 && GetRelicCount() < TKEcon::NumRelics && State.WrecksThisRun < PerRun;
	}
	int32 GetDeepestTier() const;      // -1 when nothing is owned
	int32 GetTotalOwned() const;
	double GetTierMult(int32 Tier) const;
	double GetLightMultiplier() const;
	double GetProductionPerSecond() const { return ComputeProduction(true); }
	double GetRauschSecondsLeft() const { return RauschLeft; }
	static constexpr double RauschMult = 5.0;
	int32 GetLavaGainNow() const { return TKEcon::LavaGain(State.LifetimeRun, State.Plates, GetBestLava() >= TKEcon::MagmaStreamLava); }
	/** Max lava ever (milestones and tier gates), current run included. */
	double GetBestLava() const { return FMath::Max(State.BestLava, State.Lava); }
	bool CanErupt() const { return GetLavaGainNow() >= TKEcon::MinLavaForEruption; }
	/** Counts the lava this run would give too, so drifting never wastes a finished run. */
	int32 GetPlateGainNow() const { return TKEcon::PlateGain(State.Lava + GetLavaGainNow()); }
	bool CanDrift() const { return GetPlateGainNow() >= 1; }
	bool IsTierOpen(int32 Tier) const { return TKEcon::IsTierOpen(Tier, GetBestLava(), State.Drifts); }
	/** Run plankton at which the volcano wakes (inverse of LavaGain at the eruption minimum). */
	double GetPlanktonForEruption() const;
	// --- Dive: catching runs on a tank of air; when it is empty the diver surfaces ---
	bool IsDiving() const { return !bSurfaced; }
	double GetAirLeft() const { return AirLeft; }
	/** The diver is in the safe zone around the heart: air refills, no catching. */
	bool IsInSafeZone() const { return bInSafeZone; }
	double GetMaxAir() const;
	/** Plankton caught this dive so far (the last dive's catch while surfaced). */
	double GetDiveCaught() const { return DiveCaught; }
	/** Colony payout when a dive ends: the stations are a small passive bonus. */
	double GetDiveBonus() const { return ComputeProduction(true) * TKCatch::StationBonusSeconds; }
	double GetLastDiveBonus() const { return LastDiveBonus; }
	// --- Worlds and bosses (TKCatch::World) ---
	int32 GetWorldIndex() const { return State.World; } // not GetWorld(): UObject::GetWorld() returns the UWorld
	bool IsWorldOpen(int32 World) const { return TKCatch::WorldOpen(World, State.BossMask, State.Eruptions); }
	bool IsBossBeaten(int32 World) const { return World >= 0 && World < TKCatch::NumWorlds && ((State.BossMask >> World) & 1) != 0; }
	/** Travels to an open world. Ends any boss fight and its call charge. */
	bool SetWorld(int32 World);
	/** Catches in this world toward calling its boss (0..BossChargeNeeded). */
	int32 GetBossCharge() const { return BossCharge; }
	bool IsBossActive() const { return bBossActive; }
	double GetBossHP() const { return BossHP; }
	double GetBossTimeLeft() const { return BossTimeLeft; }
	/** Damages the active boss. Returns the plankton reward when this hit beat it, else 0. */
	double HitBoss(double Damage);
	/** All catch multipliers from worlds and beaten bosses. */
	double GetWorldCatchMult() const { return TKCatch::World(State.World).ValueMult * TKCatch::BossBonus(State.BossMask); }
	double GetOfflineGain() const { return OfflineGain; }
	double GetOfflineSeconds() const { return OfflineSeconds; }

	// --- Act ---
	/** Count < 0 buys as many as affordable. Returns the number bought. */
	int32 Buy(int32 Tier, int32 Count);
	bool BuyUpgrade(int32 Id);
	bool BuyLavaNode(int32 Id);
	/** Petting the heart jelly lifts the light. */
	void ClickHeart();
	/** Drains air, or refills it in the safe zone (world time; the caller skips it while the menu is open).
	 *  Returns true when this call ended the dive. */
	bool TickDive(double Dt, bool bSafe);
	/** Refills the tank and starts the next dive. */
	void StartDive();
	/** Returns the plankton gained instantly; also starts the Rausch boost. */
	double CatchSwarm();
	/** A drifting plankton cloud the diver swims through: OrbSeconds of production. Returns the gain. */
	double CollectOrb();
	static constexpr double OrbSeconds = 0.5;
	/** Catch gear (TKCatch::EGear): level 0 when never bought. */
	int32 GetGearLevel(int32 Gear) const { return State.Gear.IsValidIndex(Gear) ? State.Gear[Gear] : 0; }
	double GetGearCost(int32 Gear) const;
	/** Upgrade tree: a node can be bought once its parent has level 1. */
	bool IsGearOpen(int32 Gear) const
	{
		const int32 Parent = TKCatch::Gear(Gear).Parent;
		return Parent < 0 || GetGearLevel(Parent) > 0;
	}
	bool BuyGear(int32 Gear);
	/** Plankton for one caught creature; Streak = quick catches in a row, Mult = the tool's bonus. */
	double CatchCreature(int32 Species, int32 Streak, double Mult = 1.0);
	bool Erupt();
	/** Second prestige: resets lava, veins and the colony; keeps finds, plates and drifts. */
	bool Drift();
	/** Gives a random relic not found yet. Returns its id, or -1 when none is left. */
	int32 OpenWreck();
	void ClearOfflineGain() { OfflineGain = 0.0; OfflineSeconds = 0.0; }
	void ResetEverything();

	FTKOnPurchased OnPurchased;
	FTKOnUpgradeBought OnUpgradeBought;
	FTKOnEruption OnEruption;
	FTKOnRelicFound OnRelicFound;
	FTKOnReset OnReset;
	FTKOnDrift OnDrift;

private:
	bool HandleTick(float DeltaSeconds);
	void Advance(double Dt);
	void Earn(double Amount);
	void GrantMemoryUpgrades();
	/** Starts a new run: keeps what survives an eruption, plus run-start bonuses. */
	void StartRun(FTKEconomyState&& Fresh);
	double ComputeProduction(bool bIncludeTransient) const;
	/** The boss swims off (time out, surfacing, travel). bKeepHalf: half the call charge stays. */
	void EndBoss(bool bKeepHalf);
	void Save(bool bAsync);
	void LoadAndApplyOffline();

	FTKEconomyState State;
	double RauschLeft = 0.0;
	double OfflineGain = 0.0;
	double OfflineSeconds = 0.0;
	double SaveTimer = 0.0;
	double AirLeft = 0.0;
	double DiveCaught = 0.0;
	double LastDiveBonus = 0.0;
	bool bSurfaced = false;
	bool bInSafeZone = false;
	bool bBossActive = false;
	int32 BossCharge = 0;
	double BossHP = 0.0;
	double BossTimeLeft = 0.0;
	bool bSaveInFlight = false;
	bool bSavePending = false;
	double LastTickTime = 0.0;
	FTSTicker::FDelegateHandle TickHandle;

	UPROPERTY()
	TObjectPtr<UTKSaveGame> SaveObject;

	static const FString SlotName;
};
