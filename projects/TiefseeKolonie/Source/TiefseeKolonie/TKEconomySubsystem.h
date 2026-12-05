#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TKEconomy.h"
#include "TKEconomySubsystem.generated.h"

class UTKSaveGame;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FTKOnPurchased, int32 /*Tier*/, int32 /*Count*/, bool /*bFirstOfTier*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTKOnUpgradeBought, int32 /*UpgradeId*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTKOnEruption, int32 /*LavaGained*/);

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
	int32 GetDeepestTier() const;      // -1 when nothing is owned
	int32 GetTotalOwned() const;
	double GetTierMult(int32 Tier) const;
	double GetLightMultiplier() const;
	double GetProductionPerSecond() const { return ComputeProduction(true); }
	double GetRauschSecondsLeft() const { return RauschLeft; }
	static constexpr double RauschMult = 5.0;
	int32 GetLavaGainNow() const { return TKEcon::LavaGain(State.LifetimeRun); }
	bool CanErupt() const { return GetLavaGainNow() >= TKEcon::MinLavaForEruption; }
	double GetOfflineGain() const { return OfflineGain; }
	double GetOfflineSeconds() const { return OfflineSeconds; }

	// --- Act ---
	/** Count < 0 buys as many as affordable. Returns the number bought. */
	int32 Buy(int32 Tier, int32 Count);
	bool BuyUpgrade(int32 Id);
	/** Returns the plankton gained. */
	double ClickHeart();
	/** Returns the plankton gained instantly; also starts the Rausch boost. */
	double CatchSwarm();
	bool Erupt();
	void ClearOfflineGain() { OfflineGain = 0.0; OfflineSeconds = 0.0; }
	void ResetEverything();

	FTKOnPurchased OnPurchased;
	FTKOnUpgradeBought OnUpgradeBought;
	FTKOnEruption OnEruption;

private:
	bool HandleTick(float DeltaSeconds);
	void Advance(double Dt);
	void Earn(double Amount);
	double ComputeProduction(bool bIncludeTransient) const;
	void Save(bool bAsync);
	void LoadAndApplyOffline();

	FTKEconomyState State;
	double RauschLeft = 0.0;
	double OfflineGain = 0.0;
	double OfflineSeconds = 0.0;
	double SaveTimer = 0.0;
	double LastTickTime = 0.0;
	FTSTicker::FDelegateHandle TickHandle;

	UPROPERTY()
	TObjectPtr<UTKSaveGame> SaveObject;

	static const FString SlotName;
};
