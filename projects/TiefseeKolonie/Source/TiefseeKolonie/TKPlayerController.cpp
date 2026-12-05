#include "TKPlayerController.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "TKEconomySubsystem.h"
#include "TKHUD.h"

using namespace TKEcon;

namespace
{
	FSlateFontInfo UIFont(float Size, const char* Style = "Bold")
	{
		return FCoreStyle::GetDefaultFontStyle(FName(Style), FMath::RoundToInt(Size));
	}

	FText Txt(const FString& S) { return FText::FromString(S); }

	const FLinearColor PanelColor(0.f, 0.03f, 0.06f, 0.7f);
	const FLinearColor TextSoft(0.7f, 0.85f, 0.9f);
	const FLinearColor Disabled(0.25f, 0.27f, 0.3f, 0.9f);

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(PanelColor)
			.Padding(14.f)
			[
				Content
			];
	}
}

ATKPlayerController::ATKPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;          // heart and swarm are clicked in the 3D world
	bAutoManageActiveCameraTarget = false; // the ocean director is the view target
	PrimaryActorTick.bCanEverTick = true;
}

UTKEconomySubsystem* ATKPlayerController::GetEconomy() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UTKEconomySubsystem>() : nullptr;
}

void ATKPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	if (const UTKEconomySubsystem* Econ = GetEconomy())
	{
		DisplayedCash = Econ->GetState().Cash;
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		RootWidget = BuildUI();
		Viewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), 10);
	}
}

void ATKPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (RootWidget.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
		}
		RootWidget.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ATKPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const UTKEconomySubsystem* Econ = GetEconomy())
	{
		const double Target = Econ->GetState().Cash;
		// Count up smoothly; spending snaps down at once so "can I afford it" never lies.
		DisplayedCash = Target <= DisplayedCash ? Target : DisplayedCash + (Target - DisplayedCash) * FMath::Min(1.0, DeltaSeconds * 10.0);
	}
}

int32 ATKPlayerController::UnitsToBuy(int32 Tier) const
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (BuyMode > 0 || !Econ)
	{
		return FMath::Max(1, BuyMode);
	}
	return FMath::Max(1, MaxAffordable(Tier, Econ->GetState().Owned[Tier], Econ->GetState().Cash));
}

FString ATKPlayerController::GoalText() const
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	if (!Econ)
	{
		return FString();
	}
	const FTKEconomyState& S = Econ->GetState();
	if (Econ->GetTotalOwned() == 0 && S.Eruptions == 0)
	{
		return TEXT("Klick die leuchtende Herz-Qualle links! Dann kauf rechts ein Krill-Netz.");
	}
	for (int32 TierIndex = 0; TierIndex < NumTiers; ++TierIndex)
	{
		if (S.Owned[TierIndex] == 0)
		{
			if (!Econ->IsTierOpen(TierIndex))
			{
				if (Econ->CanDrift())
				{
					return FString::Printf(TEXT("KONTINENTALDRIFT bereit: +%d Platten. Lava und Adern starten neu, Platten bleiben (Ertrag x%.2f). %s"),
						Econ->GetPlateGainNow(), PlateMult(S.Plates + Econ->GetPlateGainNow()), *TierGateText(TierIndex));
				}
				if (!Econ->CanErupt())
				{
					return TierIndex >= 7
						? FString::Printf(TEXT("%s Dafür brauchst du %s Lava (jetzt %s)."), *TierGateText(TierIndex), *FormatNumber(LavaPerPlate), *FormatNumber(S.Lava))
						: TierGateText(TierIndex);
				}
				break; // the eruption goal below is the way forward
			}
			const double Cost = NextCost(TierIndex, 0);
			const double Prod = Econ->GetProductionPerSecond();
			FString Eta = (S.Cash < Cost && Prod > 0.0) ? FString::Printf(TEXT("  (in %s)"), *FormatTime((Cost - S.Cash) / Prod)) : FString();
			return FString::Printf(TEXT("Nächste Tiefe: %s für %s Plankton%s"), Tier(TierIndex).Name, *FormatNumber(Cost), *Eta);
		}
	}
	if (!Econ->CanErupt())
	{
		const double Scale = MinLavaForEruption / (PlateMult(S.Plates) * (Econ->GetBestLava() >= MagmaStreamLava ? 1.5 : 1.0));
		const double Need = 1e7 * Scale * Scale; // inverse of LavaGain
		return FString::Printf(TEXT("Der Vulkan erwacht bei %s Plankton in diesem Lauf (jetzt %s)."), *FormatNumber(Need), *FormatNumber(S.LifetimeRun));
	}
	if (S.Eruptions == 0)
	{
		return TEXT("Der Vulkan grollt! Ausbruch: Kolonie weg, Lava bleibt. Mehr Lava = mehr Ertrag, für immer. Danach sinken Wracks mit Fundstücken herab.");
	}
	const FString Milestone = NextLavaMilestoneText(Econ->GetBestLava());
	if (!Milestone.IsEmpty())
	{
		return FString::Printf(TEXT("Nächster Ausbruch: +%d Lava (jetzt %s). %s"), Econ->GetLavaGainNow(), *FormatNumber(S.Lava), *Milestone);
	}
	if (S.Drifts < 2)
	{
		return FString::Printf(TEXT("Nächster Ausbruch: +%d Lava. Bei %s Lava kannst du die Kontinente verschieben (jetzt %s)."),
			Econ->GetLavaGainNow(), *FormatNumber(LavaPerPlate), *FormatNumber(S.Lava));
	}
	return FString::Printf(TEXT("Nächster Ausbruch bringt +%d Lava. Mehr Plankton = mehr Lava (4x Plankton = 2x Lava)."), Econ->GetLavaGainNow());
}

TSharedRef<SWidget> ATKPlayerController::BuildBuyModeButton(int32 Mode, const FString& Label)
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	return SNew(SButton)
		.ContentPadding(FMargin(12.f, 4.f))
		.ButtonColorAndOpacity_Lambda([Self, Mode]() { return FSlateColor(Self.IsValid() && Self->BuyMode == Mode ? FLinearColor(0.2f, 0.8f, 1.f) : Disabled); })
		.OnClicked_Lambda([Self, Mode]() { if (Self.IsValid()) { Self->BuyMode = Mode; } return FReply::Handled(); })
		[
			SNew(STextBlock).Font(UIFont(13)).Text(Txt(Label))
		];
}

TSharedRef<SWidget> ATKPlayerController::BuildTierButton(int32 TierIndex)
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };
	auto Price = [Self, Econ, TierIndex]() -> double
	{
		const UTKEconomySubsystem* E = Econ();
		return E ? BulkCost(TierIndex, E->GetState().Owned[TierIndex], Self->UnitsToBuy(TierIndex)) : 0.0;
	};
	auto Affordable = [Econ, Price]() { const UTKEconomySubsystem* E = Econ(); return E && Price() <= E->GetState().Cash; };

	return SNew(SButton)
		.ContentPadding(FMargin(10.f, 6.f))
		.Visibility_Lambda([Econ, TierIndex]()
		{
			const UTKEconomySubsystem* E = Econ();
			const bool bShow = E && E->IsTierOpen(TierIndex)
				&& (TierIndex == 0 || E->GetState().Owned[TierIndex - 1] > 0 || E->GetState().Owned[TierIndex] > 0);
			return bShow ? EVisibility::Visible : EVisibility::Collapsed; // unlock UI gradually
		})
		.IsEnabled_Lambda(Affordable)
		.ButtonColorAndOpacity_Lambda([Affordable, TierIndex]() { return FSlateColor(Affordable() ? Tier(TierIndex).Color : Disabled); })
		.OnClicked_Lambda([Self, Econ, TierIndex]()
		{
			if (UTKEconomySubsystem* E = Econ())
			{
				E->Buy(TierIndex, Self->BuyMode);
			}
			return FReply::Handled();
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(16)).ShadowOffset(FVector2D(1.f, 1.f))
				.Text_Lambda([Econ, TierIndex]()
				{
					const UTKEconomySubsystem* E = Econ();
					return Txt(FString::Printf(TEXT("%s   x%d"), Tier(TierIndex).Name, E ? E->GetState().Owned[TierIndex] : 0));
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(12, "Regular")).ShadowOffset(FVector2D(1.f, 1.f))
				.Text_Lambda([Self, Econ, Price, TierIndex]()
				{
					const UTKEconomySubsystem* E = Econ();
					if (!E)
					{
						return FText();
					}
					const double Cost = Price();
					FString Line = FString::Printf(TEXT("%d kaufen: %s"), Self->UnitsToBuy(TierIndex), *FormatNumber(Cost));
					const double Prod = E->GetProductionPerSecond();
					if (Cost > E->GetState().Cash && Prod > 0.0)
					{
						Line += FString::Printf(TEXT("   (in %s)"), *FormatTime((Cost - E->GetState().Cash) / Prod));
					}
					return Txt(Line);
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(11, "Regular")).ColorAndOpacity(TextSoft).AutoWrapText(true)
				.Text_Lambda([Econ, TierIndex]()
				{
					const UTKEconomySubsystem* E = Econ();
					if (!E)
					{
						return FText();
					}
					const int32 Owned = E->GetState().Owned[TierIndex];
					const double Each = Tier(TierIndex).BaseProd * E->GetTierMult(TierIndex) * E->GetLavaMult(E->GetState().Lava) * E->GetLightMultiplier();
					const int32 Next = NextMilestone(Owned);
					const FString Milestone = Next > 0 ? FString::Printf(TEXT(" · x2 bei %d"), Next) : FString();
					return Txt(FString::Printf(TEXT("+%s/s je Stück%s · %s"), *FormatRate(Each), *Milestone, Tier(TierIndex).Blurb));
				})
			]
		];
}

TSharedRef<SWidget> ATKPlayerController::BuildLavaNodeButton(int32 Id)
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };
	auto Affordable = [Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->GetLavaFree() >= LavaNodeCost(E->GetLavaNodeCount()); };

	return SNew(SButton)
		.ContentPadding(FMargin(10.f, 5.f))
		.Visibility_Lambda([Econ, Id]()
		{
			const UTKEconomySubsystem* E = Econ();
			return E && E->GetState().Lava > 0.0 && !E->HasLavaNode(Id) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.IsEnabled_Lambda(Affordable)
		.ButtonColorAndOpacity_Lambda([Affordable]() { return FSlateColor(Affordable() ? FLinearColor(1.f, 0.45f, 0.15f) : Disabled); })
		.OnClicked_Lambda([Econ, Id]()
		{
			if (UTKEconomySubsystem* E = Econ())
			{
				E->BuyLavaNode(Id);
			}
			return FReply::Handled();
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(14)).ShadowOffset(FVector2D(1.f, 1.f)).Text(Txt(LavaNode(Id).Name))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(11, "Regular")).ColorAndOpacity(TextSoft).AutoWrapText(true).Text(Txt(LavaNode(Id).Desc))
			]
		];
}

TSharedRef<SWidget> ATKPlayerController::BuildUpgradeButton(int32 Id)
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };
	auto Affordable = [Econ, Id]() { const UTKEconomySubsystem* E = Econ(); return E && E->GetState().Cash >= Upgrade(Id).Cost; };

	return SNew(SButton)
		.ContentPadding(FMargin(10.f, 5.f))
		.Visibility_Lambda([Econ, Id]()
		{
			const UTKEconomySubsystem* E = Econ();
			const bool bShow = E && !E->HasUpgrade(Id) && E->GetState().Owned[Upgrade(Id).RequiredTier] > 0;
			return bShow ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.IsEnabled_Lambda(Affordable)
		.ButtonColorAndOpacity_Lambda([Affordable]() { return FSlateColor(Affordable() ? FLinearColor(0.3f, 0.9f, 0.9f) : Disabled); })
		.OnClicked_Lambda([Econ, Id]()
		{
			if (UTKEconomySubsystem* E = Econ())
			{
				E->BuyUpgrade(Id);
			}
			return FReply::Handled();
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(14)).ShadowOffset(FVector2D(1.f, 1.f))
				.Text(Txt(FString::Printf(TEXT("%s  —  %s"), Upgrade(Id).Name, *FormatNumber(Upgrade(Id).Cost))))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(UIFont(11, "Regular")).ColorAndOpacity(TextSoft).AutoWrapText(true)
				.Text(Txt(Upgrade(Id).Desc))
			]
		];
}

TSharedRef<SWidget> ATKPlayerController::BuildUI()
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };

	TSharedRef<SVerticalBox> Shop = SNew(SVerticalBox);
	Shop->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(UIFont(20)).Text(Txt(TEXT("Kolonie")))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f) [ BuildBuyModeButton(1, TEXT("x1")) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f) [ BuildBuyModeButton(10, TEXT("x10")) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f) [ BuildBuyModeButton(-1, TEXT("Max")) ]
	];
	for (int32 TierIndex = 0; TierIndex < NumTiers; ++TierIndex)
	{
		Shop->AddSlot().AutoHeight().Padding(0.f, 3.f) [ BuildTierButton(TierIndex) ];
	}
	Shop->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
	[
		SNew(STextBlock).Font(UIFont(18)).Text(Txt(TEXT("Entdeckungen")))
		.Visibility_Lambda([Econ]()
		{
			const UTKEconomySubsystem* E = Econ();
			return E && E->GetState().Owned[1] > 0 ? EVisibility::Visible : EVisibility::Collapsed;
		})
	];
	for (int32 Id = 0; Id < NumUpgrades; ++Id)
	{
		Shop->AddSlot().AutoHeight().Padding(0.f, 3.f) [ BuildUpgradeButton(Id) ];
	}
	Shop->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
	[
		SNew(STextBlock).Font(UIFont(18)).ColorAndOpacity(FLinearColor(1.f, 0.5f, 0.2f))
		.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->GetState().Lava > 0.0 && E->GetLavaNodeCount() < NumLavaNodes ? EVisibility::Visible : EVisibility::Collapsed; })
		.Text_Lambda([Econ]()
		{
			const UTKEconomySubsystem* E = Econ();
			return Txt(E ? FString::Printf(TEXT("Lava-Adern  (frei: %.0f, nächste: %d)"), E->GetLavaFree(), LavaNodeCost(E->GetLavaNodeCount())) : FString());
		})
	];
	for (int32 Id = 0; Id < NumLavaNodes; ++Id)
	{
		Shop->AddSlot().AutoHeight().Padding(0.f, 3.f) [ BuildLavaNodeButton(Id) ];
	}

	return SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible) // clicks on empty space reach the 3D world

		// Top-left: plankton, rate, light, lava
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.f)
		[
			Panel(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(UIFont(38)).ShadowOffset(FVector2D(2.f, 2.f))
					.Text_Lambda([Self]() { return Txt(Self.IsValid() ? FormatNumber(Self->DisplayedCash) + TEXT(" Plankton") : FString()); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(UIFont(16, "Regular")).ColorAndOpacity(TextSoft)
					.Text_Lambda([Econ]()
					{
						const UTKEconomySubsystem* E = Econ();
						if (!E)
						{
							return FText();
						}
						FString Line = FString::Printf(TEXT("+%s pro Sekunde"), *FormatRate(E->GetProductionPerSecond()));
						if (E->GetRauschSecondsLeft() > 0.0)
						{
							Line += FString::Printf(TEXT("   RAUSCH x%.0f (%.0fs)"), UTKEconomySubsystem::RauschMult, E->GetRauschSecondsLeft());
						}
						return Txt(Line);
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->IsLightUnlocked() ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
					[
						SNew(STextBlock).Font(UIFont(14)).Text(Txt(TEXT("Licht")))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(240.f).HeightOverride(14.f)
						[
							SNew(SProgressBar)
							.Percent_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return TOptional<float>(E ? static_cast<float>(E->GetState().Light / 100.0) : 0.f); })
							.FillColorAndOpacity_Lambda([Econ]()
							{
								const UTKEconomySubsystem* E = Econ();
								const float L = E ? static_cast<float>(E->GetState().Light / 100.0) : 0.f;
								return FSlateColor(L < 0.3f ? FLinearColor(1.f, 0.25f, 0.2f) : FLinearColor::LerpUsingHSV(FLinearColor(0.2f, 0.6f, 1.f), FLinearColor(0.4f, 1.f, 1.f), L));
							})
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
					[
						SNew(STextBlock).Font(UIFont(14, "Regular"))
						.Text_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return Txt(E ? FString::Printf(TEXT("x%.2f"), E->GetLightMultiplier()) : FString()); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(UIFont(14)).ColorAndOpacity(FLinearColor(1.f, 0.5f, 0.2f))
					.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->GetState().Lava > 0.0 ? EVisibility::Visible : EVisibility::Collapsed; })
					.Text_Lambda([Econ]()
					{
						const UTKEconomySubsystem* E = Econ();
						if (!E)
						{
							return FText::GetEmpty();
						}
						FString Line = FString::Printf(TEXT("Lava: %s  (Ertrag x%.2f)"), *FormatNumber(E->GetState().Lava), E->GetLavaMult(E->GetState().Lava));
						if (E->GetState().Plates > 0.0)
						{
							Line += FString::Printf(TEXT("\nPlatten: %s  (Ertrag x%.2f)"), *FormatNumber(E->GetState().Plates), PlateMult(E->GetState().Plates));
						}
						return Txt(Line);
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(SBox).WidthOverride(360.f)
					[
						SNew(STextBlock).Font(UIFont(12, "Regular")).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.55f, 1.f, 0.75f))
						.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->GetState().Eruptions > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
						.Text_Lambda([Econ]()
						{
							const UTKEconomySubsystem* E = Econ();
							if (!E)
							{
								return FText::GetEmpty();
							}
							FString Line = FString::Printf(TEXT("Fundstücke %d/%d"), E->GetRelicCount(), NumRelics);
							for (int32 Id = 0; Id < NumRelics; ++Id)
							{
								if (E->HasRelic(Id))
								{
									Line += FString::Printf(TEXT("\n• %s: %s"), Relic(Id).Name, Relic(Id).Desc);
								}
							}
							return Txt(Line);
						})
					]
				]
			)
		]

		// Right: shop and discoveries
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(16.f)
		[
			SNew(SBox).WidthOverride(440.f)
			[
				Panel(SNew(SScrollBox) + SScrollBox::Slot() [ Shop ])
			]
		]

		// Bottom-center: always show the next goal; eruption button when ready
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(24.f, 24.f, 480.f, 24.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 10.f)
			[
				SNew(SButton)
				.ContentPadding(FMargin(22.f, 10.f))
				.ButtonColorAndOpacity(FLinearColor(1.f, 0.35f, 0.05f))
				.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->CanErupt() ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked_Lambda([Econ]() { if (UTKEconomySubsystem* E = Econ()) { E->Erupt(); } return FReply::Handled(); })
				.ToolTipText(Txt(TEXT("Kolonie weg, Lava bleibt.")))
				[
					SNew(STextBlock).Font(UIFont(20))
					.Text_Lambda([Econ]()
					{
						const UTKEconomySubsystem* E = Econ();
						if (!E)
						{
							return FText();
						}
						const int32 Gain = E->GetLavaGainNow();
						return Txt(FString::Printf(TEXT("VULKAN AUSBRECHEN LASSEN   +%d Lava  →  Ertrag x%.2f"), Gain, E->GetLavaMult(E->GetState().Lava + Gain)));
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 10.f)
			[
				SNew(SButton)
				.ContentPadding(FMargin(22.f, 10.f))
				.ButtonColorAndOpacity(FLinearColor(0.25f, 0.6f, 1.f))
				.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->CanDrift() ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked_Lambda([Econ]() { if (UTKEconomySubsystem* E = Econ()) { E->Drift(); } return FReply::Handled(); })
				.ToolTipText(Txt(TEXT("Lava, Adern und Kolonie starten neu. Platten und Fundstücke bleiben. Öffnet neue Tiefen.")))
				[
					SNew(STextBlock).Font(UIFont(20))
					.Text_Lambda([Econ]()
					{
						const UTKEconomySubsystem* E = Econ();
						return Txt(E ? FString::Printf(TEXT("KONTINENTE VERSCHIEBEN   +%d Platten  →  Ertrag x%.2f"), E->GetPlateGainNow(), PlateMult(E->GetState().Plates + E->GetPlateGainNow())) : FString());
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				Panel(
					SNew(STextBlock).Font(UIFont(15, "Regular")).AutoWrapText(true)
					.Text_Lambda([Self]() { return Txt(Self.IsValid() ? Self->GoalText() : FString()); })
				)
			]
		]

		// Bottom-left: accessibility toggle and reset
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SButton)
				.OnClicked_Lambda([Self]()
				{
					if (Self.IsValid())
					{
						if (ATKHUD* HUD = Cast<ATKHUD>(Self->GetHUD()))
						{
							HUD->bIntenseEffects = !HUD->bIntenseEffects;
						}
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(UIFont(11, "Regular"))
					.Text_Lambda([Self]()
					{
						const ATKHUD* HUD = Self.IsValid() ? Cast<ATKHUD>(Self->GetHUD()) : nullptr;
						return Txt(HUD && !HUD->bIntenseEffects ? TEXT("Wackeln/Blitze: aus") : TEXT("Wackeln/Blitze: an"));
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
			[
				Panel(
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
					[
						SNew(STextBlock).Font(UIFont(11, "Regular"))
						.Text_Lambda([Self]()
						{
							const ATKHUD* HUD = Self.IsValid() ? Cast<ATKHUD>(Self->GetHUD()) : nullptr;
							return Txt(FString::Printf(TEXT("Ton %d%%"), FMath::RoundToInt((HUD ? HUD->SoundVolume : 1.f) * 100.f)));
						})
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(140.f)
						[
							SNew(SSlider)
							.Value_Lambda([Self]()
							{
								const ATKHUD* HUD = Self.IsValid() ? Cast<ATKHUD>(Self->GetHUD()) : nullptr;
								return HUD ? HUD->SoundVolume : 1.f;
							})
							.OnValueChanged_Lambda([Self](float NewValue)
							{
								if (ATKHUD* HUD = Self.IsValid() ? Cast<ATKHUD>(Self->GetHUD()) : nullptr)
								{
									HUD->SoundVolume = FMath::Clamp(NewValue, 0.f, 1.f);
								}
							})
						]
					]
				)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.OnClicked_Lambda([Self, Econ]()
				{
					if (!Self.IsValid())
					{
						return FReply::Handled();
					}
					const double Now = FPlatformTime::Seconds();
					if (Now < Self->ResetArmedUntil)
					{
						if (UTKEconomySubsystem* E = Econ())
						{
							E->ResetEverything();
						}
						Self->DisplayedCash = 0.0;
						Self->ResetArmedUntil = 0.0;
					}
					else
					{
						Self->ResetArmedUntil = Now + 3.0; // second click within 3 s confirms
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(UIFont(11, "Regular"))
					.Text_Lambda([Self]()
					{
						const bool bArmed = Self.IsValid() && FPlatformTime::Seconds() < Self->ResetArmedUntil;
						return Txt(bArmed ? TEXT("Wirklich alles löschen? Nochmal klicken") : TEXT("Neu anfangen"));
					})
				]
			]
		]

		// Center: welcome-back celebration for offline progress
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(520.f)
			.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->GetOfflineGain() > 0.0 ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				Panel(
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(UIFont(26)).Text(Txt(TEXT("Willkommen zurück!")))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f)
					[
						SNew(STextBlock).Font(UIFont(16, "Regular")).AutoWrapText(true)
						.Text_Lambda([Econ]()
						{
							const UTKEconomySubsystem* E = Econ();
							return Txt(E ? FString::Printf(TEXT("In %s hat deine Kolonie %s Plankton gesammelt."), *FormatTime(E->GetOfflineSeconds()), *FormatNumber(E->GetOfflineGain())) : FString());
						})
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(SButton)
						.ContentPadding(FMargin(24.f, 8.f))
						.OnClicked_Lambda([Econ]() { if (UTKEconomySubsystem* E = Econ()) { E->ClearOfflineGain(); } return FReply::Handled(); })
						[
							SNew(STextBlock).Font(UIFont(16)).Text(Txt(TEXT("Abtauchen")))
						]
					]
				)
			]
		];
}
