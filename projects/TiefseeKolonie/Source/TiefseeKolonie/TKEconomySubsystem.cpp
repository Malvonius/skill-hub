#include "TKEconomySubsystem.h"
#include "TKCatch.h"

#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "TKSaveGame.h"
#include "TiefseeKolonie.h"

const FString UTKEconomySubsystem::SlotName = TEXT("TiefseeKolonie");

namespace
{
	constexpr float TickInterval = 0.1f;
	constexpr double AutosaveInterval = 15.0;
	constexpr double MaxTickDelta = 3600.0;   // OS sleep etc.; offline grant covers real quits
	constexpr double RauschDuration = 12.0;
	constexpr double HeartLightBoost = 10.0;
	constexpr double LanternLightFloor = 30.0;
	constexpr int32 ChestStartKrill = 10;
}

void UTKEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SaveObject = NewObject<UTKSaveGame>(this);
	LoadAndApplyOffline();
	StartDive();
	LastTickTime = FPlatformTime::Seconds();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UTKEconomySubsystem::HandleTick), TickInterval);
}

void UTKEconomySubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Save(false);
	OnPurchased.Clear();
	OnUpgradeBought.Clear();
	OnEruption.Clear();
	OnRelicFound.Clear();
	OnReset.Clear();
	OnDrift.Clear();
	Super::Deinitialize();
}

bool UTKEconomySubsystem::HandleTick(float /*DeltaSeconds*/)
{
	const double Now = FPlatformTime::Seconds();
	const double Dt = FMath::Clamp(Now - LastTickTime, 0.0, MaxTickDelta);
	LastTickTime = Now;
	Advance(Dt);
	return true; // keep ticking
}

void UTKEconomySubsystem::Advance(double Dt)
{
	if (IsLightUnlocked())
	{
		// Deeper colony = darker water. Jellyfish make light; lanterns slow the loss.
		const double Decay = (0.3 + 0.35 * FMath::Min(GetDeepestTier(), 4)) * (HasUpgrade(TKEcon::Up_Lanterns) ? 0.5 : 1.0);
		const double Regen = 0.025 * State.Owned[1];
		const double Floor = GetBestLava() >= TKEcon::EternalLightLava ? 100.0
			: HasRelic(TKEcon::Re_BrassLantern) ? LanternLightFloor : 0.0;
		State.Light = FMath::Clamp(State.Light + (Regen - Decay) * Dt, Floor, 100.0);
	}
	RauschLeft = FMath::Max(0.0, RauschLeft - Dt);
	// No income per second: plankton comes from catching; the colony pays out when a dive ends.

	SaveTimer += Dt;
	if (SaveTimer >= AutosaveInterval)
	{
		SaveTimer = 0.0;
		Save(true);
	}
}

void UTKEconomySubsystem::Earn(double Amount)
{
	if (FMath::IsFinite(Amount) && Amount > 0.0)
	{
		State.Cash += Amount;
		State.LifetimeRun += Amount;
		State.LifetimeTotal += Amount;
		if (!bSurfaced)
		{
			DiveCaught += Amount;
		}
	}
}

int32 UTKEconomySubsystem::GetDeepestTier() const
{
	for (int32 Tier = TKEcon::NumTiers - 1; Tier >= 0; --Tier)
	{
		if (State.Owned[Tier] > 0)
		{
			return Tier;
		}
	}
	return -1;
}

int32 UTKEconomySubsystem::GetTotalOwned() const
{
	int32 Total = 0;
	for (const int32 N : State.Owned)
	{
		Total += N;
	}
	return Total;
}

double UTKEconomySubsystem::GetTierMult(int32 Tier) const
{
	double Mult = TKEcon::MilestoneMult(State.Owned[Tier]);
	if (HasRelic(TKEcon::Re_Figurehead))
	{
		Mult *= 1.5;
	}
	if (Tier == 0 && HasUpgrade(TKEcon::Up_KrillSymbiosis))
	{
		Mult *= 4.0;
	}
	if ((Tier == 4 && HasUpgrade(TKEcon::Up_CathedralChoir))
		|| (Tier == 5 && HasUpgrade(TKEcon::Up_TrenchFertilizer))
		|| (Tier == 6 && HasUpgrade(TKEcon::Up_ForgeGlow)))
	{
		Mult *= 3.0;
	}
	if (HasUpgrade(TKEcon::Up_LeviathanSong))
	{
		Mult *= 2.0;
	}
	// Research upgrades are the last enum entries: x2 each.
	Mult *= FMath::Pow(2.0, static_cast<double>(FMath::CountBits(static_cast<uint64>(static_cast<uint32>(State.UpgradeMask) >> TKEcon::Up_DeepSonar))));
	return Mult;
}

double UTKEconomySubsystem::GetLightMultiplier() const
{
	return IsLightUnlocked() ? TKEcon::LightMult(State.Light, HasUpgrade(TKEcon::Up_Bioluminescence)) : 1.0;
}

double UTKEconomySubsystem::ComputeProduction(bool bIncludeTransient) const
{
	double Sum = 0.0;
	for (int32 Tier = 0; Tier < TKEcon::NumTiers; ++Tier)
	{
		Sum += TKEcon::Tier(Tier).BaseProd * State.Owned[Tier] * GetTierMult(Tier);
	}
	Sum *= GetLavaMult(State.Lava) * TKEcon::PlateMult(State.Plates);
	if (bIncludeTransient)
	{
		Sum *= GetLightMultiplier() * (RauschLeft > 0.0 ? RauschMult : 1.0);
	}
	return Sum;
}

int32 UTKEconomySubsystem::Buy(int32 Tier, int32 Count)
{
	if (Tier < 0 || Tier >= TKEcon::NumTiers)
	{
		UE_LOG(LogTiefsee, Error, TEXT("Buy: invalid tier %d"), Tier);
		return 0;
	}
	if (!IsTierOpen(Tier))
	{
		return 0;
	}
	const int32 Owned = State.Owned[Tier];
	const int32 ToBuy = Count < 0 ? TKEcon::MaxAffordable(Tier, Owned, State.Cash) : Count;
	if (ToBuy <= 0)
	{
		return 0;
	}
	const double Cost = TKEcon::BulkCost(Tier, Owned, ToBuy);
	if (!FMath::IsFinite(Cost) || Cost > State.Cash)
	{
		return 0;
	}
	State.Cash = FMath::Max(0.0, State.Cash - Cost);
	State.Owned[Tier] = Owned + ToBuy;
	if (Tier == 1 && Owned == 0)
	{
		State.Light = 100.0; // light mechanic starts full
	}
	OnPurchased.Broadcast(Tier, ToBuy, Owned == 0);
	return ToBuy;
}

bool UTKEconomySubsystem::BuyUpgrade(int32 Id)
{
	if (Id < 0 || Id >= TKEcon::NumUpgrades || HasUpgrade(Id))
	{
		return false;
	}
	const double Cost = TKEcon::Upgrade(Id).Cost;
	if (State.Cash < Cost)
	{
		return false;
	}
	State.Cash -= Cost;
	State.UpgradeMask |= (1 << Id);
	OnUpgradeBought.Broadcast(Id);
	return true;
}

bool UTKEconomySubsystem::BuyLavaNode(int32 Id)
{
	if (Id < 0 || Id >= TKEcon::NumLavaNodes || HasLavaNode(Id))
	{
		return false;
	}
	const int32 Cost = TKEcon::LavaNodeCost(GetLavaNodeCount());
	if (GetLavaFree() < Cost)
	{
		return false;
	}
	State.LavaSpent += Cost;
	State.LavaNodeMask |= (1 << Id);
	if (Id == TKEcon::Ln_CurrentMemory)
	{
		GrantMemoryUpgrades();
	}
	Save(true);
	OnUpgradeBought.Broadcast(-1); // -1 = lava vein (same juice as an upgrade)
	return true;
}

void UTKEconomySubsystem::GrantMemoryUpgrades()
{
	State.UpgradeMask |= (1 << TKEcon::Up_Lanterns) | (1 << TKEcon::Up_EchoPing) | (1 << TKEcon::Up_CurrentNet);
}

double UTKEconomySubsystem::GetMaxAir() const
{
	return (TKCatch::AirSeconds(GetGearLevel(TKCatch::Gear_Air)) + (HasLavaNode(TKEcon::Ln_MagmaPulse) ? 10.0 : 0.0))
		* (HasUpgrade(TKEcon::Up_EchoPing) ? 1.2 : 1.0);
}

bool UTKEconomySubsystem::TickDive(double Dt, bool bSafe)
{
	bInSafeZone = bSafe;
	if (bSurfaced || !(Dt > 0.0))
	{
		return false;
	}
	if (bBossActive && (BossTimeLeft -= Dt) <= 0.0)
	{
		EndBoss(true); // it got away; hiding in the safe zone does not stop the clock
	}
	if (bSafe)
	{
		AirLeft = FMath::Min(GetMaxAir(), AirLeft + GetMaxAir() * 0.5 * Dt); // full again in 2 s
		return false;
	}
	AirLeft = FMath::Max(0.0, AirLeft - Dt * TKCatch::AirDrain(GetGearLevel(TKCatch::Gear_Lungs)) * TKCatch::World(State.World).AirDrainMult);
	if (AirLeft > 0.0)
	{
		return false;
	}
	if (bBossActive)
	{
		EndBoss(true);
	}
	bSurfaced = true; // before the payout, so it does not count as this dive's catch
	LastDiveBonus = GetDiveBonus();
	Earn(LastDiveBonus);
	Save(true);
	return true;
}

void UTKEconomySubsystem::StartDive()
{
	bSurfaced = false;
	AirLeft = GetMaxAir();
	DiveCaught = 0.0;
}

void UTKEconomySubsystem::ClickHeart()
{
	if (IsLightUnlocked())
	{
		State.Light = FMath::Min(100.0, State.Light + (HasRelic(TKEcon::Re_ShipBell) ? 25.0 : HeartLightBoost));
	}
}

double UTKEconomySubsystem::CollectOrb()
{
	const double Gain = FMath::Max(1.0 + TKCatch::FlatPerOwned * GetTotalOwned(), ComputeProduction(true) * OrbSeconds);
	Earn(Gain);
	return Gain;
}

double UTKEconomySubsystem::GetGearCost(int32 Gear) const
{
	return TKCatch::GearCost(Gear, GetGearLevel(Gear));
}

bool UTKEconomySubsystem::BuyGear(int32 Gear)
{
	if (Gear < 0 || Gear >= TKCatch::NumGear || !IsGearOpen(Gear) || TKCatch::IsMaxed(Gear, GetGearLevel(Gear)))
	{
		return false;
	}
	const double Cost = GetGearCost(Gear);
	if (State.Cash < Cost)
	{
		return false;
	}
	State.Cash -= Cost;
	if (State.Gear.Num() < TKCatch::NumGear)
	{
		State.Gear.SetNumZeroed(TKCatch::NumGear); // old saves have no gear
	}
	++State.Gear[Gear];
	Save(true);
	OnUpgradeBought.Broadcast(-2 - Gear); // -2.. = catch gear
	return true;
}

double UTKEconomySubsystem::CatchCreature(int32 Species, int32 Streak, double Mult)
{
	if (Species == TKCatch::Sp_GoldJelly)
	{
		return CatchSwarm(); // golden jelly = Rausch
	}
	const double Lucky = FMath::FRand() < TKCatch::LuckChance(GetGearLevel(TKCatch::Gear_Luck)) ? 2.0 : 1.0;
	const double Gain = TKCatch::CatchValue(Species, ComputeProduction(true), 1.0 + TKCatch::FlatPerOwned * GetTotalOwned(), GetGearLevel(TKCatch::Gear_Value), Streak)
		* FMath::Max(0.0, Mult) * Lucky * GetWorldCatchMult();
	Earn(Gain);
	if (!bBossActive && !bSurfaced && ++BossCharge >= TKCatch::BossChargeNeeded)
	{
		bBossActive = true; // the director sees it next tick and lets it swim in
		BossCharge = 0;
		BossHP = TKCatch::World(State.World).BossHP;
		BossTimeLeft = TKCatch::BossSeconds;
	}
	return Gain;
}

double UTKEconomySubsystem::HitBoss(double Damage)
{
	if (!bBossActive || !(Damage > 0.0))
	{
		return 0.0;
	}
	BossHP -= Damage;
	if (BossHP > 0.0)
	{
		return 0.0;
	}
	// Before the new bonus counts; a boss beaten before still pays a quarter (repeatable, not the main income).
	const double Reward = TKCatch::BossReward(State.World, ComputeProduction(true)) * (IsBossBeaten(State.World) ? 0.25 : 1.0);
	EndBoss(false);
	State.BossMask |= 1 << State.World;
	Earn(Reward);
	Save(true);
	return Reward;
}

void UTKEconomySubsystem::EndBoss(bool bKeepHalf)
{
	bBossActive = false;
	BossHP = 0.0;
	BossTimeLeft = 0.0;
	BossCharge = bKeepHalf ? TKCatch::BossChargeNeeded / 2 : 0;
}

bool UTKEconomySubsystem::SetWorld(int32 World)
{
	if (!IsWorldOpen(World) || World == State.World)
	{
		return false;
	}
	State.World = World;
	EndBoss(false);
	Save(true);
	return true;
}

double UTKEconomySubsystem::GetPlanktonForEruption() const
{
	const double Scale = TKEcon::MinLavaForEruption / (TKEcon::PlateMult(State.Plates) * (GetBestLava() >= TKEcon::MagmaStreamLava ? 1.5 : 1.0));
	return 1e7 * Scale * Scale;
}

double UTKEconomySubsystem::CatchSwarm()
{
	if (!HasUpgrade(TKEcon::Up_CurrentNet))
	{
		return 0.0; // upgrade lost in an eruption while a swarm was on screen
	}
	const double Gain = FMath::Max(10.0, ComputeProduction(true) * 2.0) * GetWorldCatchMult();
	Earn(Gain);
	RauschLeft = RauschDuration * (HasRelic(TKEcon::Re_Compass) ? 2.0 : 1.0);
	return Gain;
}

bool UTKEconomySubsystem::Erupt()
{
	const int32 Gain = GetLavaGainNow();
	if (Gain < TKEcon::MinLavaForEruption)
	{
		return false;
	}
	FTKEconomyState Fresh;
	Fresh.Lava = State.Lava + Gain;
	Fresh.LavaNodeMask = State.LavaNodeMask;
	Fresh.LavaSpent = State.LavaSpent;
	StartRun(MoveTemp(Fresh));
	OnEruption.Broadcast(Gain);
	return true;
}

bool UTKEconomySubsystem::Drift()
{
	const int32 Gain = GetPlateGainNow();
	if (Gain < 1)
	{
		return false;
	}
	FTKEconomyState Fresh; // lava and veins start over
	Fresh.Plates = State.Plates + Gain;
	Fresh.Drifts = State.Drifts + 1;
	StartRun(MoveTemp(Fresh));
	OnDrift.Broadcast(Gain);
	return true;
}

void UTKEconomySubsystem::StartRun(FTKEconomyState&& Fresh)
{
	Fresh.Eruptions = State.Eruptions + 1; // a drift also ends a run (keeps wrecks unlocked)
	Fresh.LifetimeTotal = State.LifetimeTotal;
	Fresh.RelicMask = State.RelicMask;
	Fresh.Gear = State.Gear;
	Fresh.BestLava = FMath::Max3(Fresh.BestLava, Fresh.Lava, GetBestLava());
	Fresh.World = State.World;
	Fresh.BossMask = State.BossMask;
	EndBoss(false);
	if (Fresh.Plates <= 0.0)
	{
		Fresh.Plates = State.Plates;
		Fresh.Drifts = State.Drifts;
	}
	if (Fresh.RelicMask & (1 << TKEcon::Re_TreasureChest))
	{
		Fresh.Owned[0] = ChestStartKrill;
	}
	State = MoveTemp(Fresh);
	if (HasLavaNode(TKEcon::Ln_CurrentMemory))
	{
		GrantMemoryUpgrades();
	}
	RauschLeft = 0.0;
	Save(true);
}

int32 UTKEconomySubsystem::OpenWreck()
{
	if (!IsWreckUnlocked())
	{
		return -1;
	}
	TArray<int32, TInlineAllocator<TKEcon::NumRelics>> Missing;
	for (int32 Id = 0; Id < TKEcon::NumRelics; ++Id)
	{
		if (!HasRelic(Id))
		{
			Missing.Add(Id);
		}
	}
	const int32 Found = Missing[FMath::RandRange(0, Missing.Num() - 1)];
	State.RelicMask |= (1 << Found);
	++State.WrecksThisRun;
	Save(true);
	OnRelicFound.Broadcast(Found);
	return Found;
}

void UTKEconomySubsystem::ResetEverything()
{
	State = FTKEconomyState();
	RauschLeft = 0.0;
	EndBoss(false);
	ClearOfflineGain();
	StartDive();
	Save(false);
	OnReset.Broadcast();
}

void UTKEconomySubsystem::Save(bool bAsync)
{
	if (!SaveObject)
	{
		return;
	}
	SaveObject->State = State;
	SaveObject->SavedUtc = FDateTime::UtcNow();
	if (bSaveInFlight)
	{
		// One write per slot at a time: write the newest state once the running one ends,
		// so an older async snapshot can never land after this one.
		bSavePending = true;
		if (bAsync)
		{
			return;
		}
	}
	if (bAsync)
	{
		bSaveInFlight = true;
		// Serializes now on the game thread, writes on a worker thread.
		UGameplayStatics::AsyncSaveGameToSlot(SaveObject, SlotName, 0,
			FAsyncSaveGameToSlotDelegate::CreateWeakLambda(this, [this](const FString&, const int32, bool bOk)
			{
				bSaveInFlight = false;
				if (!bOk)
				{
					UE_LOG(LogTiefsee, Warning, TEXT("Async save to slot '%s' failed"), *SlotName);
				}
				if (bSavePending)
				{
					bSavePending = false;
					Save(true);
				}
			}));
	}
	else if (!UGameplayStatics::SaveGameToSlot(SaveObject, SlotName, 0))
	{
		UE_LOG(LogTiefsee, Warning, TEXT("Save to slot '%s' failed"), *SlotName);
	}
}

void UTKEconomySubsystem::LoadAndApplyOffline()
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return;
	}
	const UTKSaveGame* Loaded = Cast<UTKSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Loaded)
	{
		UE_LOG(LogTiefsee, Warning, TEXT("Save slot '%s' unreadable, starting fresh"), *SlotName);
		return;
	}
	State = Loaded->State;
	State.Sanitize();

	const double Elapsed = (FDateTime::UtcNow() - Loaded->SavedUtc).GetTotalSeconds();
	if (!FMath::IsFinite(Elapsed) || Elapsed < 1.0)
	{
		return; // clock moved backwards or no real time passed: grant nothing
	}
	const bool bHull = HasUpgrade(TKEcon::Up_PressureHull);
	const double Capped = FMath::Min(Elapsed, (bHull ? 24.0 : 8.0) * 3600.0);
	const bool bFullRate = bHull || HasRelic(TKEcon::Re_Logbook);
	// About one dive bonus per 5 min away (half without the hull or logbook).
	const double Gain = ComputeProduction(false) * Capped * (TKCatch::StationBonusSeconds / 300.0) * (bFullRate ? 1.0 : 0.5);
	if (Gain > 0.0)
	{
		Earn(Gain);
		OfflineGain = Gain;
		OfflineSeconds = Capped;
	}
}
