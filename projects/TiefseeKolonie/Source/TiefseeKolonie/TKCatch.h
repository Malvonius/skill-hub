#pragma once

#include <algorithm>
#include <cmath>

/**
 * Pure catch-gear math. No engine types, so Tools/Tests/catch_test.cpp builds it with plain g++.
 * Strings are UTF-8; wrap them in UTF8_TO_TCHAR inside the engine.
 */
namespace TKCatch
{
	enum EGear : int
	{
		Gear_NetSize = 0, // bigger net ring
		Gear_SwingSpeed,  // shorter swing cooldown
		Gear_Drones,      // extra nets that catch on their own
		Gear_Bait,        // more creatures, faster respawn
		Gear_Value,       // every catch worth more
		NumGear
	};

	enum ESpecies : int
	{
		Sp_Plankton = 0,
		Sp_Jelly,
		Sp_Lantern,
		Sp_GoldJelly, // starts the Rausch (needs the Strömungsnetz upgrade)
		NumSpecies
	};

	struct FGearDef
	{
		const char* Name;
		const char* Desc;
		double BaseCost;
		double Rate;
		int MaxLevel;
	};

	struct FSpeciesDef
	{
		const char* Name;
		double Flat;        // plankton per catch before the colony produces anything
		double Seconds;     // seconds of production per catch once it does
		int MinDeepestTier; // shows up once the colony reaches this tier (-1 = always)
		float Size;         // visual scale
	};

	inline const FGearDef& Gear(int Index)
	{
		static const FGearDef Defs[NumGear] = {
			{ "Weiter Kescher", "Netzring +22 cm: mehr Tiere pro Schwung.", 40.0, 1.9, 10 },
			{ "Leichter Stiel", "Schwung 14 % schneller.", 60.0, 1.85, 10 },
			{ "Fangdrohne", "Eine Drohne mehr, die alle 2,5 s selbst fängt.", 350.0, 4.0, 5 },
			{ "Lockstoff", "Mehr Tiere im Fanggrund, schnellerer Nachschub.", 90.0, 2.0, 8 },
			{ "Feines Garn", "Jeder Fang +30 % wert.", 150.0, 2.2, 15 },
		};
		return Defs[std::clamp(Index, 0, NumGear - 1)];
	}

	inline const FSpeciesDef& Species(int Index)
	{
		static const FSpeciesDef Defs[NumSpecies] = {
			{ "Plankton", 1.0, 0.6, -1, 0.10f },
			{ "Qualle", 4.0, 2.5, 0, 0.32f },
			{ "Laternenfisch", 15.0, 8.0, 2, 0.28f },
			{ "Goldqualle", 10.0, 8.0, -1, 0.36f },
		};
		return Defs[std::clamp(Index, 0, NumSpecies - 1)];
	}

	inline bool IsMaxed(int GearIndex, int Level) { return Level >= Gear(GearIndex).MaxLevel; }
	inline double GearCost(int GearIndex, int Level)
	{
		const FGearDef& D = Gear(GearIndex);
		return D.BaseCost * std::pow(D.Rate, std::max(0, Level));
	}

	inline double NetRadius(int Level) { return 70.0 + 22.0 * std::max(0, Level); } // cm
	inline double NetReach(int Level) { return 120.0 + NetRadius(Level); }            // eye to ring centre
	inline double SwingCooldown(int Level) { return std::max(0.22, 0.85 * std::pow(0.86, std::max(0, Level))); }
	inline int DroneCount(int Level) { return std::clamp(Level, 0, Gear(Gear_Drones).MaxLevel); }
	constexpr double DroneInterval = 2.5;
	constexpr double DroneRadius = 110.0;
	inline int MaxCreatures(int BaitLevel) { return 10 + 4 * std::clamp(BaitLevel, 0, Gear(Gear_Bait).MaxLevel); }
	constexpr int CreatureCap = 10 + 4 * 8; // pool size: MaxCreatures at max bait
	inline double SpawnInterval(int BaitLevel) { return std::max(0.25, 1.6 * std::pow(0.85, std::max(0, BaitLevel))); }
	inline double ValueMult(int Level) { return std::pow(1.3, std::max(0, Level)); }
	/** Quick catches in a row: +10 % each, up to x2. */
	inline double ComboMult(int Streak) { return 1.0 + 0.1 * std::clamp(Streak, 0, 10); }
	constexpr double ComboWindow = 2.0; // seconds between catches that keep the streak

	/** FlatScale grows with the colony so early catches stay worth it before production starts. */
	inline double CatchValue(int SpeciesIndex, double Production, double FlatScale, int ValueLevel, int Streak)
	{
		const FSpeciesDef& S = Species(SpeciesIndex);
		return std::max(S.Flat * std::max(1.0, FlatScale), std::max(0.0, Production) * S.Seconds) * ValueMult(ValueLevel) * ComboMult(Streak);
	}

	/** Roll in [0,1). Rarer, richer species need a deeper colony. */
	inline int PickSpecies(double Roll, int DeepestTier, bool bGoldAllowed)
	{
		if (bGoldAllowed && Roll < 0.03)
		{
			return Sp_GoldJelly;
		}
		if (DeepestTier >= Species(Sp_Lantern).MinDeepestTier && Roll < 0.15)
		{
			return Sp_Lantern;
		}
		if (DeepestTier >= Species(Sp_Jelly).MinDeepestTier && Roll < 0.45)
		{
			return Sp_Jelly;
		}
		return Sp_Plankton;
	}

	/** Offset from the net centre lies inside the net sphere (creature size counts). */
	inline bool InNet(double Dx, double Dy, double Dz, double Radius, double CreatureSize)
	{
		const double R = Radius + CreatureSize;
		return Dx * Dx + Dy * Dy + Dz * Dz <= R * R;
	}
}
