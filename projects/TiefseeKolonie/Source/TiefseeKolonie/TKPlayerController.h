#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SWidget.h"
#include "TKPlayerController.generated.h"

class UTKEconomySubsystem;

/** First-person controller that owns the Slate UI (built in code, no widget assets): an always-on HUD
 * layer and a Tab menu (shop, discoveries, settings) that frees the mouse cursor while open. */
UCLASS()
class ATKPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATKPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	bool IsMenuOpen() const { return bMenuOpen; }
	/** Opens/closes the Tab menu: cursor + UI input while open, mouse-look while closed. */
	void SetMenuOpen(bool bOpen);
	/** x1 -> x10 -> max -> x1 (Q key). */
	void CycleBuyMode();
	int32 GetBuyMode() const { return BuyMode; }
	/** Opens the menu on the gear tree page (the merfolk Nerea). */
	void OpenTree();

private:
	TSharedRef<SWidget> BuildUI();
	TSharedRef<SWidget> BuildHUDLayer();
	TSharedRef<SWidget> BuildTierButton(int32 Tier);
	TSharedRef<SWidget> BuildUpgradeButton(int32 Id);
	TSharedRef<SWidget> BuildLavaNodeButton(int32 Id);
	/** One node of the gear tree screen (fixed size, placed by TKCatch::TreeLayout). */
	TSharedRef<SWidget> BuildGearNode(int32 Gear);
	/** Full-screen gear tree, opened by talking to the merfolk. */
	TSharedRef<SWidget> BuildTreePage();
	TSharedRef<SWidget> BuildBuyModeButton(int32 Mode, const FString& Label);

	UTKEconomySubsystem* GetEconomy() const;
	/** Units the current buy mode buys of this tier (at least 1, for the price preview). */
	int32 UnitsToBuy(int32 Tier) const;
	FString GoalText() const;

	TSharedPtr<SWidget> RootWidget; // Tab menu
	TSharedPtr<SWidget> HudWidget;  // always visible
	bool bMenuOpen = false;
	bool bTreePage = false; // menu shows the gear tree instead of the logbook
	bool bWelcomeShown = false;
	/** Air ran out: back to the start, logbook open. */
	void Surface();
	double DisplayedCash = 0.0; // counts up toward the real value (juice)
	int32 BuyMode = 1;          // 1, 10, or -1 = max
	double ResetArmedUntil = 0.0;
};
