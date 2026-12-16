#include "TKEconomy.h"
#include "TKCatch.h"

namespace TKEcon
{
	// shortcut: data lives in code, not Data Assets, so the project needs no editor-made assets.
	// Move to UPrimaryDataAsset once designers tune it in the editor.
	static const FTierDef GTiers[NumTiers] =
	{
		{ TEXT("Krill-Netz"),        TEXT("Fängt Plankton-Schnee."),          15.0,     1.10,     1.0, FLinearColor(1.00f, 0.45f, 0.30f) },
		{ TEXT("Leucht-Qualle"),     TEXT("Ertrag + hält das Licht hoch."),   200.0,    1.11,     8.0, FLinearColor(0.20f, 0.90f, 1.00f) },
		{ TEXT("Druck-Pumpe"),       TEXT("Presst Nährstoffe aus der Tiefe."), 4000.0,   1.12,    90.0, FLinearColor(0.60f, 1.00f, 0.25f) },
		{ TEXT("Schlot-Bohrer"),     TEXT("Zapft heiße Quellen an."),         90000.0,  1.13,  1100.0, FLinearColor(1.00f, 0.35f, 0.05f) },
		{ TEXT("Tiefen-Kathedrale"), TEXT("Singt Plankton aus dem Nichts."),  2.5e6,    1.14, 16000.0, FLinearColor(0.75f, 0.35f, 1.00f) },
		{ TEXT("Graben-Garten"),     TEXT("Blüht im Tiefseegraben."),         1e8,      1.15,  2.6e5,  FLinearColor(0.20f, 1.00f, 0.60f) },
		{ TEXT("Hadal-Schmiede"),    TEXT("Schmiedet Plankton aus Druck."),   5e9,      1.16,  4.5e6,  FLinearColor(1.00f, 0.85f, 0.30f) },
		{ TEXT("Leviathan-Herz"),    TEXT("Ein Herz so groß wie ein Berg."),  3e11,     1.17,  9e7,    FLinearColor(1.00f, 0.20f, 0.45f) },
	};

	static const FUpgradeDef GUpgrades[NumUpgrades] =
	{
		{ TEXT("Laternen-Ranken"),   TEXT("Licht sinkt 50% langsamer."),                       1500.0, 1 },
		{ TEXT("Echo-Ping"),         TEXT("Flasche +20 % Luft."),          8000.0, 1 },
		{ TEXT("Strömungs-Netz"),    TEXT("Goldene Schwärme ziehen vorbei. Fang = Rausch x5."), 30000.0, 2 },
		{ TEXT("Krill-Symbiose"),    TEXT("Krill-Netze x4."),                                  120000.0, 2 },
		{ TEXT("Druckhülle"),        TEXT("Offline: bis 24 h und voller Ertrag."),             1.5e6, 3 },
		{ TEXT("Biolumineszenz"),    TEXT("Volles Licht gibt bis x2 statt x1.25."),            2e7, 4 },
		{ TEXT("Kathedralen-Chor"),  TEXT("Tiefen-Kathedralen x3."),                           2e8, 4 },
		{ TEXT("Graben-Dünger"),     TEXT("Graben-Gärten x3."),                                2e10, 5 },
		{ TEXT("Schmiede-Glut"),     TEXT("Hadal-Schmieden x3."),                              1e12, 6 },
		{ TEXT("Leviathan-Lied"),    TEXT("Alle Kreaturen x2."),                               8e13, 7 },
		{ TEXT("Tiefen-Sonar"),      TEXT("Forschung I: alle Kreaturen x2."),                  1e14, 5 },
		{ TEXT("Druck-Genom"),       TEXT("Forschung II: alle Kreaturen x2."),                 1e15, 5 },
		{ TEXT("Abyss-Kristall"),    TEXT("Forschung III: alle Kreaturen x2."),                1e16, 5 },
		{ TEXT("Gezeiten-Motor"),    TEXT("Forschung IV: alle Kreaturen x2."),                 1e17, 5 },
		{ TEXT("Urmeer-Code"),       TEXT("Forschung V: alle Kreaturen x2."),                  1e18, 5 },
	};

	static const FRelicDef GRelics[NumRelics] =
	{
		{ TEXT("Galionsfigur"),      TEXT("Alle Kreaturen x1.5.") },
		{ TEXT("Messing-Laterne"),   TEXT("Licht fällt nie unter 30%.") },
		{ TEXT("Kapitäns-Logbuch"),  TEXT("Offline immer voller Ertrag.") },
		{ TEXT("Schiffsglocke"),     TEXT("Herz-Klick gibt +25 Licht.") },
		{ TEXT("Kompass"),           TEXT("Rausch hält 24 s statt 12 s.") },
		{ TEXT("Schatztruhe"),       TEXT("Jeder Lauf startet mit 10 Krill-Netzen.") },
	};

	static const FLavaNodeDef GLavaNodes[NumLavaNodes] =
	{
		{ TEXT("Magma-Puls"),            TEXT("+10 s Luft pro Tauchgang.") },
		{ TEXT("Strömungs-Gedächtnis"),  TEXT("Jeder Lauf startet mit Laternen-Ranken, Echo-Ping und Strömungs-Netz.") },
		{ TEXT("Glut-Kern"),             TEXT("Jede Lava +35% statt +25%.") },
		{ TEXT("Schwarm-Ruf"),           TEXT("Goldene Schwärme kommen doppelt so oft.") },
		{ TEXT("Wrack-Magnet"),          TEXT("Zwei Wracks pro Lauf statt einem.") },
	};

	static constexpr int32 GMilestones[] = { 25, 50, 100, 200, 300, 400, 500, 750, 1000 };

	const FTierDef& Tier(int32 Index)
	{
		check(Index >= 0 && Index < NumTiers);
		return GTiers[Index];
	}

	const FUpgradeDef& Upgrade(int32 Index)
	{
		check(Index >= 0 && Index < NumUpgrades);
		return GUpgrades[Index];
	}

	const FRelicDef& Relic(int32 Index)
	{
		check(Index >= 0 && Index < NumRelics);
		return GRelics[Index];
	}

	const FLavaNodeDef& LavaNode(int32 Index)
	{
		check(Index >= 0 && Index < NumLavaNodes);
		return GLavaNodes[Index];
	}

	int32 LavaNodeCost(int32 NodesOwned)
	{
		static constexpr int32 Costs[NumLavaNodes] = { 1, 2, 4, 7, 12 };
		return Costs[FMath::Clamp(NodesOwned, 0, NumLavaNodes - 1)];
	}

	double NextCost(int32 TierIndex, int32 Owned)
	{
		const FTierDef& T = Tier(TierIndex);
		return T.BaseCost * FMath::Pow(T.CostRate, static_cast<double>(Owned));
	}

	double BulkCost(int32 TierIndex, int32 Owned, int32 Count)
	{
		if (Count <= 0)
		{
			return 0.0;
		}
		const double R = Tier(TierIndex).CostRate;
		return NextCost(TierIndex, Owned) * (FMath::Pow(R, static_cast<double>(Count)) - 1.0) / (R - 1.0);
	}

	int32 MaxAffordable(int32 TierIndex, int32 Owned, double Cash)
	{
		const double First = NextCost(TierIndex, Owned);
		if (!FMath::IsFinite(First) || Cash < First)
		{
			return 0;
		}
		const double R = Tier(TierIndex).CostRate;
		const double Estimate = FMath::Loge(Cash * (R - 1.0) / First + 1.0) / FMath::Loge(R);
		int32 Count = FMath::Clamp(FMath::FloorToInt(Estimate), 0, 100000);
		// Float error can put the estimate one off either way.
		while (Count > 0 && BulkCost(TierIndex, Owned, Count) > Cash)
		{
			--Count;
		}
		while (Count < 100000 && BulkCost(TierIndex, Owned, Count + 1) <= Cash)
		{
			++Count;
		}
		return Count;
	}

	double MilestoneMult(int32 Owned)
	{
		double Mult = 1.0;
		for (const int32 M : GMilestones)
		{
			if (Owned >= M)
			{
				Mult *= 2.0;
			}
		}
		return Mult;
	}

	int32 NextMilestone(int32 Owned)
	{
		for (const int32 M : GMilestones)
		{
			if (Owned < M)
			{
				return M;
			}
		}
		return 0;
	}

	double LightMult(double Light, bool bBioluminescence)
	{
		const double L = FMath::Clamp(Light, 0.0, 100.0);
		if (L < 30.0)
		{
			return 0.5 + 0.5 * L / 30.0;
		}
		const double Bonus = bBioluminescence ? 1.0 : 0.25;
		return 1.0 + Bonus * (L - 30.0) / 70.0;
	}

	int32 LavaGain(double LifetimeRun, double Plates, bool bMagmaStream)
	{
		if (!(LifetimeRun > 0.0) || !FMath::IsFinite(LifetimeRun))
		{
			return 0;
		}
		const double Gain = FMath::Sqrt(LifetimeRun / 1e7) * PlateMult(Plates) * (bMagmaStream ? 1.5 : 1.0);
		return FMath::FloorToInt(FMath::Min(Gain, 2.0e9)); // no int32 overflow
	}

	double LavaMult(double Lava, bool bGlowCore)
	{
		return 1.0 + (bGlowCore ? 1.4 : 1.0) * FMath::Sqrt(FMath::Max(0.0, Lava));
	}

	int32 PlateGain(double Lava)
	{
		if (!(Lava > 0.0) || !FMath::IsFinite(Lava))
		{
			return 0;
		}
		return FMath::FloorToInt(FMath::Min(FMath::Sqrt(Lava / LavaPerPlate), 2.0e9));
	}

	double PlateMult(double Plates)
	{
		return 1.0 + FMath::Sqrt(FMath::Max(0.0, Plates));
	}

	bool IsTierOpen(int32 TierIndex, double BestLava, int32 Drifts)
	{
		switch (TierIndex)
		{
		case 5:  return BestLava >= 100.0 || Drifts > 0;
		case 6:  return BestLava >= HadalLava || Drifts > 0;
		case 7:  return Drifts > 0;
		default: return TierIndex >= 0 && TierIndex < NumTiers;
		}
	}

	FString TierGateText(int32 TierIndex)
	{
		switch (TierIndex)
		{
		case 5:  return TEXT("Der Tiefseegraben öffnet sich bei 100 Lava.");
		case 6:  return TEXT("Die Hadal-Zone öffnet sich bei 5000 Lava.");
		case 7:  return TEXT("Das Leviathan-Herz ruht unter der Kontinentaldrift.");
		default: return FString();
		}
	}

	FString NextLavaMilestoneText(double BestLava)
	{
		if (BestLava < MagmaStreamLava)  return TEXT("Bei 1500 Lava: Magma-Strom, Lava-Ertrag x1.5 für immer.");
		if (BestLava < HadalLava)        return TEXT("Bei 5000 Lava: die Hadal-Zone öffnet sich.");
		if (BestLava < EternalLightLava) return TEXT("Bei 10000 Lava: Ewiges Licht, Licht bleibt immer voll.");
		return FString();
	}

	FString FormatNumber(double Value)
	{
		if (!FMath::IsFinite(Value))
		{
			return TEXT("∞");
		}
		if (Value < 0.0)
		{
			return TEXT("-") + FormatNumber(-Value);
		}
		if (Value < 1000.0)
		{
			return FString::Printf(TEXT("%.0f"), FMath::FloorToDouble(Value));
		}
		static const TCHAR* Suffixes[] = { TEXT(""), TEXT("K"), TEXT("M"), TEXT("B"), TEXT("T"), TEXT("Qa"), TEXT("Qi"), TEXT("Sx"), TEXT("Sp"), TEXT("Oc"), TEXT("No"), TEXT("Dc") };
		int32 Group = FMath::FloorToInt(FMath::LogX(10.0, Value) / 3.0);
		double Scaled = Value / FMath::Pow(1000.0, static_cast<double>(Group));
		if (Scaled >= 999.5)
		{
			Scaled /= 1000.0;
			++Group;
		}
		if (Group >= static_cast<int32>(UE_ARRAY_COUNT(Suffixes)))
		{
			const int32 Exp = FMath::FloorToInt(FMath::LogX(10.0, Value));
			return FString::Printf(TEXT("%.2fe%d"), Value / FMath::Pow(10.0, static_cast<double>(Exp)), Exp);
		}
		if (Scaled < 10.0)
		{
			return FString::Printf(TEXT("%.2f%s"), Scaled, Suffixes[Group]);
		}
		if (Scaled < 100.0)
		{
			return FString::Printf(TEXT("%.1f%s"), Scaled, Suffixes[Group]);
		}
		return FString::Printf(TEXT("%.0f%s"), Scaled, Suffixes[Group]);
	}

	FString FormatRate(double Value)
	{
		return Value < 10.0 ? FString::Printf(TEXT("%.1f"), FMath::Max(0.0, Value)) : FormatNumber(Value);
	}

	FString FormatTime(double Seconds)
	{
		if (!FMath::IsFinite(Seconds) || Seconds > 3650.0 * 86400.0)
		{
			return TEXT("ewig");
		}
		const int64 S = FMath::Max<int64>(0, FMath::CeilToInt64(Seconds));
		if (S < 60)    return FString::Printf(TEXT("%llds"), S);
		if (S < 3600)  return FString::Printf(TEXT("%lldm %02llds"), S / 60, S % 60);
		if (S < 86400) return FString::Printf(TEXT("%lldh %02lldm"), S / 3600, (S % 3600) / 60);
		return FString::Printf(TEXT("%.1fd"), S / 86400.0);
	}
}

void FTKEconomyState::Sanitize()
{
	Owned.SetNumZeroed(TKEcon::NumTiers);
	for (int32& N : Owned)
	{
		N = FMath::Clamp(N, 0, 100000);
	}
	auto Fix = [](double& V, double Fallback) { if (!FMath::IsFinite(V) || V < 0.0) { V = Fallback; } };
	Fix(Cash, TKEcon::StartCash);
	Fix(LifetimeRun, 0.0);
	Fix(LifetimeTotal, 0.0);
	Fix(Lava, 0.0);
	Fix(Light, 100.0);
	Light = FMath::Min(Light, 100.0);
	UpgradeMask &= (1 << TKEcon::NumUpgrades) - 1;
	RelicMask &= (1 << TKEcon::NumRelics) - 1;
	LavaNodeMask &= (1 << TKEcon::NumLavaNodes) - 1;
	Fix(LavaSpent, 0.0);
	Fix(Plates, 0.0);
	Drifts = FMath::Max(0, Drifts);
	Gear.SetNumZeroed(TKCatch::NumGear); // old saves have none; extra entries from a corrupt save go
	for (int32 G = 0; G < TKCatch::NumGear; ++G)
	{
		Gear[G] = FMath::Clamp(Gear[G], 0, TKCatch::Gear(G).MaxLevel);
	}
	Fix(BestLava, 0.0);
	BossMask &= (1 << TKCatch::NumWorlds) - 1;
	World = TKCatch::WorldOpen(World, BossMask, Eruptions) ? World : 0;
	// Old saves have no BestLava; a past drift needed far more lava than every milestone.
	BestLava = FMath::Max3(BestLava, Lava, Drifts > 0 ? TKEcon::EternalLightLava : 0.0);
	WrecksThisRun = FMath::Clamp(WrecksThisRun, 0, 2);
	LavaSpent = FMath::Min(LavaSpent, Lava);
	Eruptions = FMath::Max(0, Eruptions);
}
