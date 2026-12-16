#include "TKPlayerController.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "TKDiver.h"
#include "TKCatch.h"
#include "TKEconomySubsystem.h"
#include "TKHUD.h"
#include "TKOceanDirector.h"
#include "TKSettings.h"

using namespace TKEcon;

namespace
{
	FSlateFontInfo UIFont(float Size, const char* Style = "Bold")
	{
		return FCoreStyle::GetDefaultFontStyle(FName(Style), FMath::RoundToInt(Size));
	}

	FText Txt(const FString& S) { return FText::FromString(S); }

	// Design system "abyss glass": dark translucent panels, thin cyan outline, neon accents.
	const FLinearColor Cyan(0.25f, 0.88f, 1.f);
	const FLinearColor Gold(1.f, 0.76f, 0.24f);
	const FLinearColor LavaOrange(1.f, 0.45f, 0.15f);
	const FLinearColor TextSoft(0.6f, 0.75f, 0.82f);
	const FLinearColor Disabled(0.25f, 0.27f, 0.3f, 0.9f);

	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor(0.01f, 0.03f, 0.07f, 0.82f), 12.f, FLinearColor(0.25f, 0.88f, 1.f, 0.35f), 1.f);
		return &Brush;
	}

	/** White rounded card; SBorder tints it per state. */
	const FSlateBrush* CardBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 10.f);
		return &Brush;
	}

	/** One colour per gear-tree branch (TKCatch::BranchName). */
	FLinearColor BranchColor(int32 Branch)
	{
		static const FLinearColor Colors[TKCatch::NumBranches] = {
			FLinearColor(0.25f, 0.88f, 1.f),  // Kescher
			FLinearColor(1.f, 0.76f, 0.24f),  // Wert & Revier
			FLinearColor(0.45f, 0.75f, 1.f),  // Luft
			FLinearColor(1.f, 0.48f, 0.3f),   // Harpune
			FLinearColor(0.72f, 0.52f, 1.f),  // Saugrohr & Sonar
		};
		return Colors[FMath::Clamp(Branch, 0, TKCatch::NumBranches - 1)];
	}

	const FSlateBrush* KeyBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor(0.85f, 0.95f, 1.f, 0.95f), 5.f);
		return &Brush;
	}

	/** Labelled slider bound to one float of FTKSettings; saves when the drag ends. */
	TSharedRef<SWidget> SettingSlider(const TCHAR* Label, float Min, float Max, float FTKSettings::* Field, bool bDegrees)
	{
		const FString Name(Label);
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SBox).WidthOverride(130.f)
				[
					SNew(STextBlock).Font(UIFont(11, "Regular"))
					.Text_Lambda([Name, Field, bDegrees]()
					{
						const float V = FTKSettings::Get().*Field;
						return Txt(Name + (bDegrees ? FString::Printf(TEXT("  %.0f°"), V) : FString::Printf(TEXT("  %.2f"), V)));
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(160.f)
				[
					SNew(SSlider).IsFocusable(false)
					.Value_Lambda([Min, Max, Field]() { return (FTKSettings::Get().*Field - Min) / (Max - Min); })
					.OnValueChanged_Lambda([Min, Max, Field](float Alpha) { FTKSettings::Get().*Field = FMath::Lerp(Min, Max, FMath::Clamp(Alpha, 0.f, 1.f)); })
					.OnMouseCaptureEnd_Lambda([]() { FTKSettings::Get().Save(); })
				]
			];
	}

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(14.f)
			[
				Content
			];
	}

	/** Small spaced caps label above a value, like a cockpit readout. */
	TSharedRef<SWidget> Caption(const FString& Label, const FLinearColor& Color = TextSoft)
	{
		FSlateFontInfo Font = UIFont(10);
		Font.LetterSpacing = 220;
		return SNew(STextBlock).Font(Font).ColorAndOpacity(Color).Text(Txt(Label));
	}

	/** A keyboard key drawn as a light cap: [Tab], [Q], [LMB]. */
	TSharedRef<SWidget> KeyCap(const FString& Key)
	{
		return SNew(SBorder).BorderImage(KeyBrush()).Padding(FMargin(6.f, 1.f))
			[
				SNew(STextBlock).Font(UIFont(11)).ColorAndOpacity(FLinearColor(0.02f, 0.05f, 0.1f)).Text(Txt(Key))
			];
	}
}

namespace
{
	/** Gear upgrades the player can buy right now (drives the Logbuch badge). */
	int32 ReadyGearCount(const UTKEconomySubsystem* E)
	{
		int32 Ready = 0;
		for (int32 g = 0; E && g < TKCatch::NumGear; ++g)
		{
			Ready += E->IsGearOpen(g) && !TKCatch::IsMaxed(g, E->GetGearLevel(g)) && E->GetGearCost(g) <= E->GetState().Cash;
		}
		return Ready;
	}
}

ATKPlayerController::ATKPlayerController()
{
	bShowMouseCursor = false;    // first person: the mouse looks around, the cursor only shows in the menu
	bEnableClickEvents = false;  // the diver uses what the crosshair points at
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
	SetInputMode(FInputModeGameOnly());

	if (const UTKEconomySubsystem* Econ = GetEconomy())
	{
		DisplayedCash = Econ->GetState().Cash;
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		HudWidget = BuildHUDLayer();
		Viewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 9);
		RootWidget = BuildUI();
		Viewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), 10);
	}
}

void ATKPlayerController::OpenTree()
{
	bTreePage = true;
	SetMenuOpen(true); // no-op if the logbook was already open: the page just switches
}

void ATKPlayerController::SetMenuOpen(bool bOpen)
{
	if (bMenuOpen == bOpen || !IsLocalController())
	{
		return;
	}
	bMenuOpen = bOpen;
	bShowMouseCursor = bOpen;
	SetIgnoreLookInput(bOpen);
	SetIgnoreMoveInput(bOpen);
	if (bOpen)
	{
		FInputModeGameAndUI Mode; // game input stays on so Tab closes the menu again
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bTreePage = false; // Tab always opens the logbook
		if (UTKEconomySubsystem* Econ = GetEconomy(); Econ && !Econ->IsDiving())
		{
			Econ->StartDive(); // closing the logbook after surfacing = dive again
		}
	}
}

void ATKPlayerController::Surface()
{
	bTreePage = false; // surfacing shows the logbook summary
	if (APawn* Diver = GetPawn())
	{
		const FTransform Start = ATKOceanDirector::PlayerStartTransform();
		Diver->SetActorLocation(Start.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		SetControlRotation(Start.Rotator());
	}
	SetMenuOpen(true); // shop between dives
}

void ATKPlayerController::CycleBuyMode()
{
	BuyMode = BuyMode == 1 ? 10 : BuyMode == 10 ? -1 : 1;
}

void ATKPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	for (TSharedPtr<SWidget>* Widget : { &RootWidget, &HudWidget })
	{
		if (Widget->IsValid() && Viewport)
		{
			Viewport->RemoveViewportWidgetContent(Widget->ToSharedRef());
		}
		Widget->Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ATKPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (UTKEconomySubsystem* Econ = GetEconomy())
	{
		const APawn* Diver = GetPawn();
		const bool bSafe = Diver && ATKOceanDirector::IsInSafeZone(Diver->GetActorLocation());
		if (!bMenuOpen && Econ->TickDive(DeltaSeconds, bSafe))
		{
			Surface();
		}
		const double Target = Econ->GetState().Cash;
		// Count up smoothly; spending snaps down at once so "can I afford it" never lies.
		DisplayedCash = Target <= DisplayedCash ? Target : DisplayedCash + (Target - DisplayedCash) * FMath::Min(1.0, DeltaSeconds * 10.0);
		if (!bWelcomeShown && Econ->GetOfflineGain() > 0.0)
		{
			bWelcomeShown = true;
			SetMenuOpen(true); // the welcome-back panel lives in the menu and needs the cursor
		}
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
		return TEXT("Schwimm zu den FANGGRÜNDEN (leuchtende Säulen) und fang mit dem Kescher (Linksklick). Achte auf die LUFT oben: ist sie leer, tauchst du auf. Rund um die Herz-Qualle ist die SAFE-ZONE (grüner Ring): dort füllt sich deine Luft wieder.");
	}
	bool bAnyGear = false;
	for (int32 Gear = 0; Gear < TKCatch::NumGear; ++Gear)
	{
		bAnyGear |= Econ->GetGearLevel(Gear) > 0;
	}
	if (!bAnyGear)
	{
		return TEXT("Schwimm zu den FANGGRÜNDEN im Nordwesten (leuchtende Säulen). Linksklick ins Leere schwingt den Kescher: Plankton und Quallen fangen. Besseren Kescher gibt es bei Meermensch NEREA in der Safe-Zone (hinschwimmen, E).");
	}
	int32 GearSum = 0;
	for (int32 Gear = 0; Gear < TKCatch::NumGear; ++Gear)
	{
		GearSum += Econ->GetGearLevel(Gear);
	}
	if (Econ->GetGearLevel(TKCatch::Gear_Territory) == 0 && Econ->IsGearOpen(TKCatch::Gear_Territory) && GearSum >= 3)
	{
		return TEXT("Erweitere bei Meermensch NEREA dein REVIER: der Fanggrund wächst, und Seesterne ziehen ein. Schau beim Schwingen nach unten!");
	}
	if (Econ->GetGearLevel(TKCatch::Gear_Harpoon) == 0 && Econ->IsGearOpen(TKCatch::Gear_Harpoon) && GearSum >= 5)
	{
		return TEXT("Neu bei Nerea im Ausrüstungsbaum: die HARPUNE (Taste 2). Sie trifft scheue Tiere auf Distanz. Taste 1 = Kescher.");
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
			FString Eta = S.Cash < Cost ? FString::Printf(TEXT("  (noch %s)"), *FormatNumber(Cost - S.Cash)) : FString();
			return FString::Printf(TEXT("Nächste Tiefe: %s für %s Plankton%s"), Tier(TierIndex).Name, *FormatNumber(Cost), *Eta);
		}
	}
	if (!Econ->CanErupt())
	{
		return FString::Printf(TEXT("Der Vulkan erwacht bei %s Plankton in diesem Lauf (jetzt %s)."), *FormatNumber(Econ->GetPlanktonForEruption()), *FormatNumber(S.LifetimeRun));
	}
	if (S.Eruptions == 0)
	{
		return TEXT("Der Vulkan grollt! Geh zum glühenden Schlot und lös den Ausbruch aus: Kolonie weg, Lava bleibt. Mehr Lava = mehr Ertrag, für immer. Danach sinken Wracks mit Fundstücken herab.");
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
	return SNew(SButton).IsFocusable(false)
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

	return SNew(SButton).IsFocusable(false)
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
					if (Cost > E->GetState().Cash)
					{
						Line += FString::Printf(TEXT("   (noch %s)"), *FormatNumber(Cost - E->GetState().Cash));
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

	return SNew(SButton).IsFocusable(false)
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

	return SNew(SButton).IsFocusable(false)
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

namespace
{
	// Gear tree screen geometry (Slate units). Roots at the bottom, branches grow upward.
	constexpr float TreeColW = 172.f;
	constexpr float TreeRowH = 148.f;
	constexpr float TreeNodeW = 152.f;
	constexpr float TreeNodeH = 112.f;
	constexpr float TreeRootH = 64.f; // sea floor under the trunks, where the roots go

	struct FTreeGeo
	{
		float Col[TKCatch::NumGear] = {};
		int32 Depth[TKCatch::NumGear] = {};
		int32 Columns = 1;
		int32 Rows = 1;

		FTreeGeo()
		{
			Columns = FMath::Max(1, TKCatch::TreeLayout(Col, Depth));
			for (int32 G = 0; G < TKCatch::NumGear; ++G)
			{
				Rows = FMath::Max(Rows, Depth[G] + 1);
			}
		}
		FVector2D Size() const { return FVector2D(Columns * TreeColW, Rows * TreeRowH + TreeRootH); }
		FVector2D NodePos(int32 G) const
		{
			return FVector2D(Col[G] * TreeColW + 0.5f * (TreeColW - TreeNodeW), (Rows - 1 - Depth[G]) * TreeRowH + 0.5f * (TreeRowH - TreeNodeH));
		}
		FVector2D Top(int32 G) const { return NodePos(G) + FVector2D(0.5f * TreeNodeW, 0.f); }
		FVector2D Bottom(int32 G) const { return NodePos(G) + FVector2D(0.5f * TreeNodeW, TreeNodeH); }
	};
	const FTreeGeo& TreeGeo()
	{
		static const FTreeGeo Geo;
		return Geo;
	}

	/** Branches between the gear nodes and roots under the trunks; lit in the branch colour as you buy. */
	class STKTreeLines : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(STKTreeLines) {}
			SLATE_ARGUMENT(TFunction<int32(int32)>, Level)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args) { Level = Args._Level; }

		virtual FVector2D ComputeDesiredSize(float) const override { return TreeGeo().Size(); }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
			int32 LayerId, const FWidgetStyle&, bool) const override
		{
			const FTreeGeo& Geo = TreeGeo();
			auto LevelOf = [this](int32 G) { return Level ? Level(G) : 0; };
			// Cubic curve with vertical ends: grows straight out of a node and bends between the rows.
			auto Curve = [&](const FVector2D& From, const FVector2D& To, const FLinearColor& Color, float Thickness)
			{
				TArray<FVector2f> Points;
				const double MidY = 0.5 * (From.Y + To.Y);
				const FVector2D P1(From.X, MidY);
				const FVector2D P2(To.X, MidY);
				for (int32 i = 0; i <= 14; ++i)
				{
					const double T = i / 14.0;
					const double U = 1.0 - T;
					Points.Add(FVector2f(U * U * U * From + 3.0 * U * U * T * P1 + 3.0 * U * T * T * P2 + T * T * T * To));
				}
				FSlateDrawElement::MakeLines(Out, LayerId, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
			};
			for (int32 G = 0; G < TKCatch::NumGear; ++G)
			{
				const int32 Parent = TKCatch::Gear(G).Parent;
				const bool bOwned = LevelOf(G) > 0;
				if (Parent < 0)
				{
					// A trunk's roots spread into the sea floor.
					const FVector2D Base = Geo.Bottom(G);
					const FLinearColor Root(0.55f, 0.36f, 0.2f, bOwned ? 1.f : 0.55f);
					for (int32 k = -2; k <= 2; ++k)
					{
						Curve(Base, FVector2D(Base.X + 46.f * k, Geo.Size().Y - 6.f - 12.f * FMath::Abs(k)), Root, 5.f - FMath::Abs(k));
					}
					continue;
				}
				const FLinearColor Accent = BranchColor(TKCatch::Gear(G).Branch);
				const bool bOpen = LevelOf(Parent) > 0;
				const FLinearColor Color = bOwned ? Accent : bOpen ? FLinearColor(Accent.R * 0.6f, Accent.G * 0.6f, Accent.B * 0.6f, 0.9f) : FLinearColor(0.22f, 0.25f, 0.28f, 0.7f);
				Curve(Geo.Bottom(G), Geo.Top(Parent), Color, bOwned ? 5.f : bOpen ? 3.f : 2.f);
			}
			return LayerId + 1;
		}

	private:
		TFunction<int32(int32)> Level;
	};
}

TSharedRef<SWidget> ATKPlayerController::BuildGearNode(int32 Gear)
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };
	const TKCatch::FGearDef& Def = TKCatch::Gear(Gear);
	const FLinearColor Accent = BranchColor(Def.Branch);
	const FString GearName = UTF8_TO_TCHAR(Def.Name);
	const FString ParentName = Def.Parent >= 0 ? FString(UTF8_TO_TCHAR(TKCatch::Gear(Def.Parent).Name)) : FString();
	const FString Tip = FString::Printf(TEXT("%s  (%s)\n%s%s"), *GearName, *FString(UTF8_TO_TCHAR(TKCatch::BranchName(Def.Branch))),
		UTF8_TO_TCHAR(Def.Desc), Def.Parent >= 0 ? *(TEXT("\nÖffnet sich mit: ") + ParentName) : TEXT(""));
	auto Level = [Econ, Gear]() { const UTKEconomySubsystem* E = Econ(); return E ? E->GetGearLevel(Gear) : 0; };
	auto Open = [Econ, Gear]() { const UTKEconomySubsystem* E = Econ(); return E && E->IsGearOpen(Gear); };
	auto Maxed = [Level, Gear]() { return TKCatch::IsMaxed(Gear, Level()); };
	auto Affordable = [Econ, Gear, Open, Maxed]() { const UTKEconomySubsystem* E = Econ(); return E && Open() && !Maxed() && E->GetState().Cash >= E->GetGearCost(Gear); };

	return SNew(SBorder).BorderImage(CardBrush()).Padding(FMargin(8.f, 6.f))
		.ToolTipText(Txt(Tip))
		.BorderBackgroundColor_Lambda([Open, Level, Maxed, Affordable, Accent]()
		{
			// Locked: dim stone. Open: dark glass. Bought: branch tint. Max: full colour. Affordable: pulses.
			if (!Open())
			{
				return FSlateColor(FLinearColor(0.03f, 0.04f, 0.05f, 0.8f));
			}
			if (Maxed())
			{
				return FSlateColor(FLinearColor(Accent.R * 0.45f, Accent.G * 0.45f, Accent.B * 0.45f, 1.f));
			}
			const float Pulse = Affordable() ? 0.5f + 0.5f * FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 4.f) : 0.f;
			const float Tint = (Level() > 0 ? 0.22f : 0.08f) + 0.12f * Pulse;
			return FSlateColor(FLinearColor(Accent.R * Tint, Accent.G * Tint, Accent.B * Tint + 0.04f, 0.97f));
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SNew(STextBlock).Font(UIFont(11)).AutoWrapText(true).Justification(ETextJustify::Center).Text(Txt(GearName))
				.ColorAndOpacity_Lambda([Open]() { return FSlateColor(Open() ? FLinearColor::White : TextSoft * 0.6f); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SBox).HeightOverride(6.f)
					[
						SNew(SProgressBar).FillColorAndOpacity(Accent)
						.Percent_Lambda([Level, Gear]() { return TOptional<float>(static_cast<float>(Level()) / FMath::Max(1, TKCatch::Gear(Gear).MaxLevel)); })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(UIFont(10)).ColorAndOpacity(Accent)
					.Text_Lambda([Level, Gear]() { return Txt(FString::Printf(TEXT("%d/%d"), Level(), TKCatch::Gear(Gear).MaxLevel)); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SButton).IsFocusable(false).HAlign(HAlign_Center).ContentPadding(FMargin(4.f, 2.f))
				.IsEnabled_Lambda(Affordable)
				.ButtonColorAndOpacity_Lambda([Affordable, Accent]() { return FSlateColor(Affordable() ? Accent : Disabled); })
				.OnClicked_Lambda([Econ, Gear]()
				{
					if (UTKEconomySubsystem* E = Econ())
					{
						E->BuyGear(Gear);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(UIFont(10)).ShadowOffset(FVector2D(1.f, 1.f))
					.Text_Lambda([Econ, Gear, Open, Maxed]()
					{
						const UTKEconomySubsystem* E = Econ();
						if (!E || !Open())
						{
							return Txt(TEXT("gesperrt"));
						}
						if (Maxed())
						{
							return Txt(TEXT("MAX"));
						}
						const double Cost = E->GetGearCost(Gear);
						return Txt(E->GetState().Cash >= Cost ? TEXT("Kaufen ") + FormatNumber(Cost) : FString::Printf(TEXT("noch %s"), *FormatNumber(Cost - E->GetState().Cash)));
					})
				]
			]
		];
}

TSharedRef<SWidget> ATKPlayerController::BuildTreePage()
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };
	const FTreeGeo& Geo = TreeGeo();
	TSharedRef<SCanvas> Nodes = SNew(SCanvas);
	for (int32 Gear = 0; Gear < TKCatch::NumGear; ++Gear)
	{
		Nodes->AddSlot().Position(Geo.NodePos(Gear)).Size(FVector2D(TreeNodeW, TreeNodeH)) [ BuildGearNode(Gear) ];
	}
	TSharedRef<SHorizontalBox> Legend = SNew(SHorizontalBox);
	for (int32 Branch = 0; Branch < TKCatch::NumBranches; ++Branch)
	{
		Legend->AddSlot().AutoWidth().Padding(4.f, 0.f)
		[
			SNew(SBorder).BorderImage(CardBrush()).BorderBackgroundColor(BranchColor(Branch)).Padding(FMargin(8.f, 3.f))
			[
				SNew(STextBlock).Font(UIFont(10)).ColorAndOpacity(FLinearColor(0.02f, 0.04f, 0.07f)).Text(Txt(FString(UTF8_TO_TCHAR(TKCatch::BranchName(Branch))).ToUpper()))
			]
		];
	}

	return SNew(SOverlay)
		.Visibility_Lambda([Self]() { return Self.IsValid() && Self->bMenuOpen && Self->bTreePage ? EVisibility::Visible : EVisibility::Collapsed; })
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.01f, 0.03f, 0.7f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Fill).Padding(24.f)
		[
			Panel(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(UIFont(22)).ColorAndOpacity(FLinearColor(0.35f, 1.f, 0.85f)).Text(Txt(TEXT("NEREAS AUSRÜSTUNGSBAUM")))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f)
				[
					SNew(STextBlock).Font(UIFont(11, "Regular")).ColorAndOpacity(TextSoft).Justification(ETextJustify::Center)
					.Text(Txt(TEXT("Unten die Wurzeln: Kescher und Luft. Jede gekaufte Stufe öffnet die Äste darüber.\nMaus auf einen Knoten: was er kann. Alles hier bleibt bei Ausbruch und Drift.")))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 8.f)
				[
					SNew(STextBlock).Font(UIFont(16)).ColorAndOpacity(Gold)
					.Text_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return Txt(E ? FString::Printf(TEXT("Plankton: %s"), *FormatNumber(E->GetState().Cash)) : FString()); })
				]
				+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center)
				[
					SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
					[
						SNew(SBox).WidthOverride(static_cast<float>(Geo.Size().X)).HeightOverride(static_cast<float>(Geo.Size().Y))
						[
							SNew(SOverlay)
							+ SOverlay::Slot() [ SNew(STKTreeLines).Level([Econ](int32 G) { const UTKEconomySubsystem* E = Econ(); return E ? E->GetGearLevel(G) : 0; }) ]
							+ SOverlay::Slot() [ Nodes ]
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f) [ Legend ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(SButton).IsFocusable(false).ContentPadding(FMargin(22.f, 6.f))
					.OnClicked_Lambda([Self]() { if (Self.IsValid()) { Self->SetMenuOpen(false); } return FReply::Handled(); })
					[
						SNew(STextBlock).Font(UIFont(14)).Text(Txt(TEXT("Zurück ins Wasser  (Tab)")))
					]
				]
			)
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

	// Worlds: travel between beaten worlds; locked ones say what opens them.
	TSharedRef<SHorizontalBox> Worlds = SNew(SHorizontalBox);
	for (int32 W = 0; W < TKCatch::NumWorlds; ++W)
	{
		Worlds->AddSlot().AutoWidth().Padding(4.f, 0.f)
		[
			SNew(SButton).IsFocusable(false)
			.ContentPadding(FMargin(14.f, 6.f))
			.IsEnabled_Lambda([Econ, W]() { const UTKEconomySubsystem* E = Econ(); return E && E->IsWorldOpen(W); })
			.ButtonColorAndOpacity_Lambda([Econ, W]()
			{
				const UTKEconomySubsystem* E = Econ();
				const float* B = TKCatch::World(W).Boss;
				return FSlateColor(FLinearColor(B[0], B[1], B[2], 1.f) * (E && E->GetWorldIndex() == W ? 1.f : 0.45f));
			})
			.OnClicked_Lambda([Econ, W]() { if (UTKEconomySubsystem* E = Econ()) { E->SetWorld(W); } return FReply::Handled(); })
			.ToolTipText(Txt(FString::Printf(TEXT("Fang x%.0f · Tiere %.0f %% schneller · Luft %.0f %% schneller leer · Boss: %s"),
				TKCatch::World(W).ValueMult, (TKCatch::World(W).SpeedMult - 1.f) * 100.f, (TKCatch::World(W).AirDrainMult - 1.0) * 100.0, UTF8_TO_TCHAR(TKCatch::World(W).BossName))))
			[
				SNew(STextBlock).Font(UIFont(12)).Justification(ETextJustify::Center)
				.Text_Lambda([Econ, W]()
				{
					const UTKEconomySubsystem* E = Econ();
					const TKCatch::FWorldDef& Def = TKCatch::World(W);
					const FString Name = FString(UTF8_TO_TCHAR(Def.Name)).ToUpper();
					if (!E)
					{
						return Txt(Name);
					}
					FString Status;
					if (E->GetWorldIndex() == W)
					{
						Status = TEXT("hier");
					}
					else if (E->IsWorldOpen(W))
					{
						Status = TEXT("reisen");
					}
					else if (!E->IsBossBeaten(W - 1))
					{
						Status = FString::Printf(TEXT("besiege: %s"), UTF8_TO_TCHAR(TKCatch::World(W - 1).BossName));
					}
					else
					{
						Status = FString::Printf(TEXT("braucht %d Ausbrüche"), Def.MinEruptions);
					}
					return Txt(FString::Printf(TEXT("%s  x%.0f%s\n%s"), *Name, Def.ValueMult, E->IsBossBeaten(W) ? TEXT("  ★") : TEXT(""), *Status));
				})
			]
		];
	}

	TSharedRef<SWidget> Logbook = SNew(SOverlay)
		.Visibility_Lambda([Self]() { return Self.IsValid() && Self->bMenuOpen && !Self->bTreePage ? EVisibility::Visible : EVisibility::Collapsed; })

		// Dim the world behind the menu
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.01f, 0.03f, 0.55f))
		]

		// Top-left: title and close hint
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.f, 24.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f) [ KeyCap(TEXT("Tab")) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Caption(TEXT("LOGBUCH  ·  SCHLIESSEN"), Cyan) ]
		]

		// Centre-top: where the gear tree lives now
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(24.f, 72.f, 480.f, 24.f)
		[
			Panel(
				SNew(STextBlock).Font(UIFont(13)).ColorAndOpacity(FLinearColor(0.35f, 1.f, 0.85f)).Justification(ETextJustify::Center)
				.Text(Txt(TEXT("AUSRÜSTUNG kaufst du bei MEERMENSCH NEREA\nin der Safe-Zone neben dem Start: hinschwimmen, E drücken.")))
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
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 10.f) [ Worlds ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 10.f)
			[
				SNew(SButton).IsFocusable(false)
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
				SNew(SButton).IsFocusable(false)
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
		]

		// Bottom-left, above the reset row: settings (FOV, mouse, graphics)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f, 24.f, 24.f, 72.f)
		[
			Panel(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
				[
					SNew(STextBlock).Font(UIFont(13)).Text(Txt(TEXT("EINSTELLUNGEN")))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SettingSlider(TEXT("Sichtfeld"), 60.f, 120.f, &FTKSettings::FieldOfView, true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SettingSlider(TEXT("Maus"), 0.1f, 2.f, &FTKSettings::MouseSensitivity, false)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
					[
						SNew(SButton).IsFocusable(false)
						.OnClicked_Lambda([]()
						{
							FTKSettings& Settings = FTKSettings::Get();
							Settings.bInvertY = !Settings.bInvertY;
							Settings.Save();
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Font(UIFont(11, "Regular"))
							.Text_Lambda([]() { return Txt(FTKSettings::Get().bInvertY ? TEXT("Maus Y: invertiert") : TEXT("Maus Y: normal")); })
						]
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton).IsFocusable(false)
						.OnClicked_Lambda([]()
						{
							FTKSettings::SetQuality((FTKSettings::GetQuality() + 1) % 4); // custom (-1) -> Niedrig
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Font(UIFont(11, "Regular"))
							.Text_Lambda([]()
							{
								static const TCHAR* const Names[] = { TEXT("Niedrig"), TEXT("Mittel"), TEXT("Hoch"), TEXT("Episch") };
								const int32 Q = FTKSettings::GetQuality();
								return Txt(FString(TEXT("Grafik: ")) + (Q >= 0 && Q <= 3 ? Names[Q] : TEXT("Eigene")));
							})
						]
					]
				]
			)
		]

		// Bottom-left: accessibility toggle and reset
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SButton).IsFocusable(false)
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
							SNew(SSlider).IsFocusable(false)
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
				SNew(SButton).IsFocusable(false)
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
						SNew(SButton).IsFocusable(false)
						.ContentPadding(FMargin(24.f, 8.f))
						.OnClicked_Lambda([Self, Econ]() { if (UTKEconomySubsystem* E = Econ()) { E->ClearOfflineGain(); } if (Self.IsValid()) { Self->SetMenuOpen(false); } return FReply::Handled(); })
						[
							SNew(STextBlock).Font(UIFont(16)).Text(Txt(TEXT("Abtauchen")))
						]
					]
				)
			]
		];
	return SNew(SOverlay)
		+ SOverlay::Slot() [ Logbook ]
		+ SOverlay::Slot() [ BuildTreePage() ];
}

TSharedRef<SWidget> ATKPlayerController::BuildHUDLayer()
{
	TWeakObjectPtr<ATKPlayerController> Self(this);
	auto Econ = [Self]() -> UTKEconomySubsystem* { return Self.IsValid() ? Self->GetEconomy() : nullptr; };
	auto Diver = [Self]() -> const ATKDiver* { return Self.IsValid() ? Cast<ATKDiver>(Self->GetPawn()) : nullptr; };
	auto Legend = [](const FString& Key, const FString& Label)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f) [ KeyCap(Key) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ SNew(STextBlock).Font(UIFont(11, "Regular")).ColorAndOpacity(TextSoft).Text(Txt(Label)) ];
	};

	return SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible) // never takes the mouse

		// Top-centre: air while diving, the dive summary after surfacing
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(24.f)
		[
			Panel(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(UIFont(18))
					.Text_Lambda([Econ]()
					{
						const UTKEconomySubsystem* E = Econ();
						if (!E)
						{
							return FText::GetEmpty();
						}
						return Txt(E->IsDiving()
							? (E->IsInSafeZone() ? FString(TEXT("SAFE-ZONE  ·  Luft füllt sich  ·  Fangen geht erst draußen"))
								: FString::Printf(TEXT("LUFT  %.0f s"), FMath::CeilToDouble(E->GetAirLeft())))
							: FString::Printf(TEXT("AUFGETAUCHT!  Fang +%s  ·  Kolonie +%s\nKolonie im Logbuch, Ausrüstung bei Nerea. Tab: wieder abtauchen."),
								*FormatNumber(E->GetDiveCaught()), *FormatNumber(E->GetLastDiveBonus())));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(SBox).WidthOverride(360.f).HeightOverride(14.f)
					.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->IsDiving() ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						SNew(SProgressBar)
						.Percent_Lambda([Econ]()
						{
							const UTKEconomySubsystem* E = Econ();
							return TOptional<float>(E && E->GetMaxAir() > 0.0 ? static_cast<float>(E->GetAirLeft() / E->GetMaxAir()) : 0.f);
						})
						.FillColorAndOpacity_Lambda([Econ]()
						{
							const UTKEconomySubsystem* E = Econ();
							const bool bLow = E && E->GetAirLeft() < 0.25 * E->GetMaxAir();
							return FSlateColor(E && E->IsInSafeZone() ? FLinearColor(0.3f, 1.f, 0.6f) : bLow ? FLinearColor(1.f, 0.25f, 0.2f) : FLinearColor(0.4f, 0.85f, 1.f));
						})
					]
				]
				// Boss: call progress in the world, then its health and clock during the fight
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(UIFont(13))
					.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->IsDiving() ? EVisibility::Visible : EVisibility::Collapsed; })
					.ColorAndOpacity_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return FSlateColor(E && E->IsBossActive() ? FLinearColor(1.f, 0.4f, 0.3f) : FLinearColor(0.75f, 0.8f, 0.9f)); })
					.Text_Lambda([Econ]()
					{
						const UTKEconomySubsystem* E = Econ();
						if (!E)
						{
							return FText::GetEmpty();
						}
						const TKCatch::FWorldDef& W = TKCatch::World(E->GetWorldIndex());
						if (E->IsBossActive())
						{
							const bool bHarpoon = E->GetGearLevel(TKCatch::Gear_Harpoon) > 0;
							return Txt(FString::Printf(TEXT("BOSS %s  ·  %.0f s  ·  %s"), UTF8_TO_TCHAR(W.BossName), FMath::CeilToDouble(E->GetBossTimeLeft()),
								bHarpoon ? TEXT("Harpune: Taste 2") : TEXT("Du brauchst die Harpune (bei Nerea)!")));
						}
						return Txt(FString::Printf(TEXT("%s  ·  Boss-Ruf %d/%d Fänge%s"), UTF8_TO_TCHAR(W.Name), E->GetBossCharge(), TKCatch::BossChargeNeeded,
							E->IsBossBeaten(E->GetWorldIndex()) ? TEXT("  ·  besiegt") : TEXT("")));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(SBox).WidthOverride(360.f).HeightOverride(10.f)
					.Visibility_Lambda([Econ]() { const UTKEconomySubsystem* E = Econ(); return E && E->IsDiving() && E->IsBossActive() ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						SNew(SProgressBar)
						.Percent_Lambda([Econ]()
						{
							const UTKEconomySubsystem* E = Econ();
							const double Max = E ? TKCatch::World(E->GetWorldIndex()).BossHP : 0.0;
							return TOptional<float>(Max > 0.0 ? static_cast<float>(FMath::Max(0.0, E->GetBossHP()) / Max) : 0.f);
						})
						.FillColorAndOpacity(FLinearColor(1.f, 0.25f, 0.2f))
					]
				]
			)
		]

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
						FString Line = FString::Printf(TEXT("Kolonie: +%s pro Tauchgang"), *FormatNumber(E->GetDiveBonus()));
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

		// Under the crosshair: what you look at and what the click does
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 150.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(FMargin(14.f, 8.f))
			.Visibility_Lambda([Self, Diver]()
			{
				const ATKDiver* D = Diver();
				return D && D->HasFocus() && Self.IsValid() && !Self->bMenuOpen ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f) [ KeyCap(TEXT("LMB")) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(UIFont(15))
					.ColorAndOpacity_Lambda([Diver]() { const ATKDiver* D = Diver(); return FSlateColor(D ? D->GetFocusColor() : FLinearColor::White); })
					.Text_Lambda([Diver]() { const ATKDiver* D = Diver(); return Txt(D ? D->GetFocusPrompt() : FString()); })
				]
			]
		]

		// Bottom-center: the next goal, always visible
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(SBox).MaxDesiredWidth(720.f)
			[
				Panel(
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f) [ Caption(TEXT("NÄCHSTES ZIEL"), Gold) ]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(UIFont(14, "Regular")).AutoWrapText(true)
						.Text_Lambda([Self]() { return Txt(Self.IsValid() ? Self->GoalText() : FString()); })
					]
				)
			]
		]

		// Bottom-left: controls
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f) [ Legend(TEXT("WASD"), TEXT("schwimmen  ·  Shift schneller  ·  Leertaste hoch")) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f) [ Legend(TEXT("LMB"), TEXT("benutzen  ·  ins Leere = Kescher schwingen  ·  halten = wiederholen")) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f) [ Legend(TEXT("Tab"), TEXT("Logbuch: Entdeckungen, Lava-Adern, Optionen")) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f) [ Legend(TEXT("1 2 3"), TEXT("Werkzeug wechseln (auch Mausrad)  ·  F Sonar")) ]
		]

		// Right edge: big Logbuch badge, pulses gold while gear is affordable
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(24.f)
		[
			Panel(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(UIFont(30)).ShadowOffset(FVector2D(2.f, 2.f)).Text(Txt(TEXT("\u2261")))
					.ColorAndOpacity_Lambda([Econ]()
					{
						const float Pulse = ReadyGearCount(Econ()) > 0 ? 0.5f + 0.5f * FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 4.f) : 0.f;
						return FSlateColor(FMath::Lerp(Cyan, Gold, Pulse));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ Caption(TEXT("LOGBUCH"), Gold) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f) [ KeyCap(TEXT("Tab")) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(UIFont(11, "Regular")).ColorAndOpacity(Gold)
					.Text_Lambda([Econ]()
					{
						const int32 Ready = ReadyGearCount(Econ());
						return Txt(Ready > 0 ? FString::Printf(TEXT("%d Upgrade%s bereit\nbei Nerea!"), Ready, Ready > 1 ? TEXT("s") : TEXT("")) : FString(TEXT("Kolonie & Welten")));
					})
				]
			)
		]

		// Top-right: buy amount at terminals
		// Bottom-right: tools in hand
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(24.f)
		[
			Panel(
				SNew(STextBlock).Font(UIFont(14))
				.Text_Lambda([Diver, Econ]()
				{
					const ATKDiver* D = Diver();
					const UTKEconomySubsystem* E = Econ();
					if (!D || !E)
					{
						return FText::GetEmpty();
					}
					static const TCHAR* const Names[ATKDiver::NumTools] = { TEXT("Kescher"), TEXT("Harpune"), TEXT("Saugrohr") };
					FString Line;
					for (int32 Tool = 0; Tool < ATKDiver::NumTools; ++Tool)
					{
						if (D->HasTool(Tool))
						{
							const bool bActive = D->GetActiveTool() == Tool;
							Line += FString::Printf(TEXT("%s%d %s%s   "), bActive ? TEXT("▶ ") : TEXT(""), Tool + 1, Names[Tool], bActive ? TEXT(" ◀") : TEXT(""));
						}
					}
					if (E->GetGearLevel(TKCatch::Gear_Sonar) > 0)
					{
						Line += D->GetSonarCooldown() > 0.f ? FString::Printf(TEXT("F Sonar %.0f s"), FMath::CeilToFloat(D->GetSonarCooldown())) : FString(TEXT("F Sonar bereit"));
					}
					return Txt(Line);
				})
			)
		]

		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(24.f)
		[
			Panel(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f) [ Caption(TEXT("KAUFMENGE"), TextSoft) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
				[
					SNew(STextBlock).Font(UIFont(16)).ColorAndOpacity(Cyan)
					.Text_Lambda([Self]() { return Txt(!Self.IsValid() ? FString() : Self->BuyMode < 0 ? FString(TEXT("MAX")) : FString::Printf(TEXT("x%d"), Self->BuyMode)); })
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ KeyCap(TEXT("Q")) ]
			)
		];
}
