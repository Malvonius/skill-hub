#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SWidget.h"
#include "TKPlayerController.generated.h"

class UTKEconomySubsystem;

/** Mouse-driven controller that owns the Slate UI (built in code, no widget assets). */
UCLASS()
class ATKPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATKPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	TSharedRef<SWidget> BuildUI();
	TSharedRef<SWidget> BuildTierButton(int32 Tier);
	TSharedRef<SWidget> BuildUpgradeButton(int32 Id);
	TSharedRef<SWidget> BuildLavaNodeButton(int32 Id);
	TSharedRef<SWidget> BuildBuyModeButton(int32 Mode, const FString& Label);

	UTKEconomySubsystem* GetEconomy() const;
	/** Units the current buy mode buys of this tier (at least 1, for the price preview). */
	int32 UnitsToBuy(int32 Tier) const;
	FString GoalText() const;

	TSharedPtr<SWidget> RootWidget;
	double DisplayedCash = 0.0; // counts up toward the real value (juice)
	int32 BuyMode = 1;          // 1, 10, or -1 = max
	double ResetArmedUntil = 0.0;
};
