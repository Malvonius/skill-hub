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
		Gear_Territory,   // the catch ground grows and new species move in
		Gear_Air,         // bigger tank: longer dives
		Gear_Harpoon,     // tool 2: long-range single shot, hits shy animals
		Gear_Suction,     // tool 3: hold to suck in calm animals
		Gear_Sonar,       // F: stuns every animal around you
		Gear_Fins,        // swim faster
		Gear_Lungs,       // air lasts longer
		Gear_Barbs,       // harpoon catches worth more
		Gear_Luck,        // chance of a double catch
		NumGear
	};

	enum ESpecies : int
	{
		Sp_Plankton = 0,
		Sp_Jelly,
		Sp_Lantern,
		Sp_GoldJelly, // starts the Rausch (needs the Strömungsnetz upgrade)
		Sp_Starfish,  // lies on the floor: look down to net it
		Sp_Crab,      // scuttles over the floor and runs from you
		Sp_ReefFish,  // fast and shy
		NumSpecies
	};

	struct FGearDef
	{
		const char* Name;
		const char* Desc;
		double BaseCost;
		double Rate;
		int MaxLevel;
		int Parent;  // upgrade tree: opens once the parent has level 1 (-1: a root)
		int Branch;  // tree column (see BranchName)
	};

	struct FSpeciesDef
	{
		const char* Name;
		double Flat;        // plankton per catch before the colony produces anything
		double Seconds;     // seconds of production per catch once it does
		int MinTerritory;   // moves in at this Revier level (-1: only by its own rule, the golden jelly)
		int Weight;         // share of spawns once unlocked
		float Size;         // visual scale
		bool bFloor;        // lives on the sea floor
	};

	inline const FGearDef& Gear(int Index)
	{
		static const FGearDef Defs[NumGear] = {
			{ "Weiter Kescher", "Netzring +22 cm: mehr Tiere pro Schwung.", 40.0, 1.9, 10, -1, 0 },
			{ "Leichter Stiel", "Schwung 14 % schneller.", 60.0, 1.85, 10, Gear_NetSize, 0 },
			{ "Fangdrohne", "Eine Drohne mehr, die alle 2,5 s selbst fängt.", 350.0, 4.0, 5, Gear_Bait, 0 },
			{ "Lockstoff", "Mehr Tiere im Fanggrund, schnellerer Nachschub.", 90.0, 2.0, 8, Gear_SwingSpeed, 0 },
			{ "Feines Garn", "Jeder Fang +30 % wert.", 150.0, 2.2, 15, Gear_NetSize, 1 },
			{ "Revier erweitern", "Der Fanggrund wächst. Neue Tiere ziehen ein: Seestern, Laternenfisch, Krabbe, Rifffisch.", 120.0, 4.0, 4, Gear_Value, 1 },
			{ "Größere Flasche", "+6 s Luft pro Tauchgang.", 50.0, 1.8, 15, -1, 2 },
			{ "Harpune", "Taste 2: Schuss auf Distanz, trifft ein Tier, auch scheue. Stufe: weiter, schneller nachladen.", 400.0, 2.2, 8, Gear_Value, 3 },
			{ "Saugrohr", "Taste 3, gedrückt halten: saugt ruhige Tiere vor dir ein. Stufe: weiter und stärker.", 900.0, 2.2, 8, Gear_Bait, 4 },
			{ "Sonar-Puls", "Taste F: betäubt alle Tiere um dich herum. Stufe: größer, länger, schneller bereit.", 3000.0, 2.4, 6, Gear_Suction, 4 },
			{ "Flossen", "+8 % Schwimmtempo.", 80.0, 1.9, 8, Gear_Air, 2 },
			{ "Ruhige Atmung", "Luft hält 5 % länger.", 200.0, 2.0, 8, Gear_Air, 2 },
			{ "Widerhaken", "Harpunen-Fang +25 % wert.", 1200.0, 2.1, 10, Gear_Harpoon, 3 },
			{ "Glücksgriff", "+5 % Chance auf doppelten Fang.", 500.0, 2.1, 8, Gear_Value, 1 },
		};
		return Defs[std::clamp(Index, 0, NumGear - 1)];
	}

	inline const FSpeciesDef& Species(int Index)
	{
		static const FSpeciesDef Defs[NumSpecies] = {
			{ "Plankton", 1.0, 0.6, 0, 55, 0.10f, false },
			{ "Qualle", 4.0, 2.5, 0, 30, 0.32f, false },
			{ "Laternenfisch", 15.0, 8.0, 2, 12, 0.28f, false },
			{ "Goldqualle", 10.0, 8.0, -1, 0, 0.36f, false },
			{ "Seestern", 8.0, 4.0, 1, 16, 0.30f, true },
			{ "Krabbe", 30.0, 14.0, 3, 9, 0.30f, true },
			{ "Rifffisch", 60.0, 25.0, 4, 7, 0.30f, false },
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

	/** Share of a species' Seconds that colony production adds to a catch (keeps money slow). */
	constexpr double ProdShare = 0.05;
	/** Colony flat bonus per owned creature on top of a species' base value. */
	constexpr double FlatPerOwned = 0.02;
	/** Seconds of colony production paid out when a dive ends (stations are a passive bonus). */
	constexpr double StationBonusSeconds = 2.0;
	/** Shy species flee from the diver: the net needs cornering, the harpoon hits them from afar. */
	inline bool IsShy(int S) { return S == Sp_Lantern || S == Sp_GoldJelly || S == Sp_Crab || S == Sp_ReefFish; }

	constexpr int NumBranches = 5;
	inline const char* BranchName(int Branch)
	{
		static const char* const Names[NumBranches] = { "Kescher", "Wert & Revier", "Luft", "Harpune", "Saugrohr & Sonar" };
		return Names[std::clamp(Branch, 0, NumBranches - 1)];
	}

	// Tools (level 0 = not bought yet).
	inline double HarpoonRange(int Level) { return 1200.0 + 150.0 * std::max(0, Level); }  // cm
	inline double HarpoonCooldown(int Level) { return std::max(0.4, 1.5 * std::pow(0.88, std::max(0, Level))); }
	inline double HarpoonMult(int BarbLevel) { return 1.5 + 0.25 * std::max(0, BarbLevel); }
	inline double SuctionRange(int Level) { return 350.0 + 50.0 * std::max(0, Level); }
	inline double SuctionPull(int Level) { return 260.0 + 40.0 * std::max(0, Level); }  // cm/s, faster than any calm animal
	constexpr double SuctionMult = 0.8;
	inline double SonarRadius(int Level) { return 600.0 + 120.0 * std::max(0, Level); }
	inline double SonarCooldown(int Level) { return std::max(4.0, 14.0 - 1.5 * std::max(0, Level)); }
	inline double SonarStun(int Level) { return 3.0 + 0.5 * std::max(0, Level); }
	inline double SwimMult(int FinLevel) { return 1.0 + 0.08 * std::max(0, FinLevel); }
	inline double AirDrain(int LungLevel) { return 1.0 / (1.0 + 0.05 * std::max(0, LungLevel)); }
	inline double LuckChance(int Level) { return 0.05 * std::max(0, Level); }

	inline double AirSeconds(int Level) { return 25.0 + 6.0 * std::clamp(Level, 0, Gear(Gear_Air).MaxLevel); }

	/** FlatScale grows with the colony so early catches stay worth it before production starts. */
	inline double CatchValue(int SpeciesIndex, double Production, double FlatScale, int ValueLevel, int Streak)
	{
		const FSpeciesDef& S = Species(SpeciesIndex);
		return std::max(S.Flat * std::max(1.0, FlatScale), std::max(0.0, Production) * S.Seconds * ProdShare) * ValueMult(ValueLevel) * ComboMult(Streak);
	}

	/** Roll in [0,1). Each Revier level lets one richer species move in; spawns split by weight. */
	inline int PickSpecies(double Roll, int Territory, bool bGoldAllowed)
	{
		if (bGoldAllowed && Roll < 0.03)
		{
			return Sp_GoldJelly;
		}
		auto Open = [Territory](int i) { return Species(i).MinTerritory >= 0 && Territory >= Species(i).MinTerritory; };
		int Total = 0;
		for (int i = 0; i < NumSpecies; ++i)
		{
			Total += Open(i) ? Species(i).Weight : 0;
		}
		double Pick = std::clamp(Roll, 0.0, 0.999999) * Total;
		for (int i = 0; i < NumSpecies; ++i)
		{
			if (Open(i) && (Pick -= Species(i).Weight) < 0.0)
			{
				return i;
			}
		}
		return Sp_Plankton;
	}

	/** The catch ground grows with Revier: wider, and its centre moves away from the heart so the plaza stays free. */
	inline double FieldRadius(int Territory) { return 900.0 + 150.0 * std::clamp(Territory, 0, Gear(Gear_Territory).MaxLevel); }
	inline double FieldShift(int Territory) { return 150.0 * std::clamp(Territory, 0, Gear(Gear_Territory).MaxLevel); }

	/** Worlds: each one deeper, richer and harder. A world opens once the boss of the one before is beaten
	 * and you have erupted often enough (Ausbrüche). */
	struct FWorldDef
	{
		const char* Name;
		const char* BossName;
		double ValueMult;    // every catch in this world
		float SpeedMult;     // animals swim faster
		double AirDrainMult; // the deep eats air faster
		int MinEruptions;    // Ausbrüche needed (with the previous boss beaten)
		double BossHP;       // harpoon damage to beat the boss (one shot = HarpoonDamage)
		float Floor[3];      // sea-floor tint (linear RGB; the Riff is the original sand)
		float Boss[3];       // boss colour
	};
	constexpr int NumWorlds = 4;
	inline const FWorldDef& World(int Index)
	{
		static const FWorldDef Defs[NumWorlds] = {
			{ "Riff", "Riesenqualle", 1.0, 1.0f, 1.0, 0, 12.0, { 0.05f, 0.07f, 0.08f }, { 1.0f, 0.35f, 0.75f } },
			{ "Tiefsee", "Riesenkalmar", 5.0, 1.2f, 1.2, 1, 40.0, { 0.02f, 0.03f, 0.07f }, { 0.9f, 0.15f, 0.10f } },
			{ "Atlantis", "Tempelwächter", 25.0, 1.4f, 1.4, 2, 90.0, { 0.07f, 0.11f, 0.12f }, { 0.25f, 0.95f, 1.0f } },
			{ "Abyss", "Leviathan", 125.0, 1.6f, 1.6, 3, 180.0, { 0.02f, 0.008f, 0.025f }, { 0.55f, 0.2f, 1.0f } },
		};
		return Defs[std::clamp(Index, 0, NumWorlds - 1)];
	}
	/** BossMask bit w = boss of world w beaten. */
	inline bool WorldOpen(int Index, int BossMask, int Eruptions)
	{
		if (Index <= 0 || Index >= NumWorlds)
		{
			return Index == 0;
		}
		return ((BossMask >> (Index - 1)) & 1) != 0 && Eruptions >= World(Index).MinEruptions;
	}
	constexpr int BossChargeNeeded = 40;  // catches in a world call its boss
	constexpr double BossSeconds = 75.0;  // then it swims off
	constexpr double BossRewardSeconds = 120.0; // seconds of production (times the world value)
	inline double HarpoonDamage(int BarbLevel) { return 1.0 + 0.25 * std::max(0, BarbLevel); }
	inline double BossReward(int WorldIndex, double Production) { return std::max(300.0, std::max(0.0, Production) * BossRewardSeconds) * World(WorldIndex).ValueMult; }
	/** Every boss ever beaten: +25 % on all catches, for good. */
	inline double BossBonus(int BossMask)
	{
		int Beaten = 0;
		for (int w = 0; w < NumWorlds; ++w)
		{
			Beaten += (BossMask >> w) & 1;
		}
		return 1.0 + 0.25 * Beaten;
	}

	/** Tidy tree layout for the gear tree screen: every leaf gets its own column (depth-first order, so
	 * a subtree stays together), a parent sits centred over its children, depth = rows above its root.
	 * Out arrays have NumGear entries; returns the number of columns. */
	inline int TreeLayout(float OutColumn[NumGear], int OutDepth[NumGear])
	{
		int NextLeaf = 0;
		struct FWalk
		{
			static float Place(int Node, int Depth, int& NextLeaf, float* Column, int* DepthOut)
			{
				DepthOut[Node] = Depth;
				float Sum = 0.f;
				int Children = 0;
				for (int c = 0; c < NumGear; ++c)
				{
					if (Gear(c).Parent == Node)
					{
						Sum += Place(c, Depth + 1, NextLeaf, Column, DepthOut);
						++Children;
					}
				}
				Column[Node] = Children > 0 ? Sum / Children : static_cast<float>(NextLeaf++);
				return Column[Node];
			}
		};
		for (int g = 0; g < NumGear; ++g)
		{
			if (Gear(g).Parent < 0)
			{
				FWalk::Place(g, 0, NextLeaf, OutColumn, OutDepth);
			}
		}
		return NextLeaf;
	}

	/** Worlds: each one deeper, richer and harder. A world opens once the boss of the one before is beaten
	 * and you have erupted often enough (Ausbrüche). */
	struct FWorldDef
	{
		const char* Name;
		const char* BossName;
		double ValueMult;    // every catch in this world
		float SpeedMult;     // animals swim faster
		double AirDrainMult; // the deep eats air faster
		int MinEruptions;    // Ausbrüche needed (with the previous boss beaten)
		double BossHP;       // harpoon damage to beat the boss (one shot = HarpoonDamage)
		float Floor[3];      // sea-floor tint (linear RGB; the Riff is the original sand)
		float Boss[3];       // boss colour
	};
	constexpr int NumWorlds = 4;
	inline const FWorldDef& World(int Index)
	{
		static const FWorldDef Defs[NumWorlds] = {
			{ "Riff", "Riesenqualle", 1.0, 1.0f, 1.0, 0, 12.0, { 0.05f, 0.07f, 0.08f }, { 1.0f, 0.35f, 0.75f } },
			{ "Tiefsee", "Riesenkalmar", 5.0, 1.2f, 1.2, 1, 40.0, { 0.02f, 0.03f, 0.07f }, { 0.9f, 0.15f, 0.10f } },
			{ "Atlantis", "Tempelwächter", 25.0, 1.4f, 1.4, 2, 90.0, { 0.07f, 0.11f, 0.12f }, { 0.25f, 0.95f, 1.0f } },
			{ "Abyss", "Leviathan", 125.0, 1.6f, 1.6, 3, 180.0, { 0.02f, 0.008f, 0.025f }, { 0.55f, 0.2f, 1.0f } },
		};
		return Defs[std::clamp(Index, 0, NumWorlds - 1)];
	}
	/** BossMask bit w = boss of world w beaten. */
	inline bool WorldOpen(int Index, int BossMask, int Eruptions)
	{
		if (Index <= 0 || Index >= NumWorlds)
		{
			return Index == 0;
		}
		return ((BossMask >> (Index - 1)) & 1) != 0 && Eruptions >= World(Index).MinEruptions;
	}
	constexpr int BossChargeNeeded = 40;  // catches in a world call its boss
	constexpr double BossSeconds = 75.0;  // then it swims off
	constexpr double BossRewardSeconds = 120.0; // seconds of production (times the world value)
	inline double HarpoonDamage(int BarbLevel) { return 1.0 + 0.25 * std::max(0, BarbLevel); }
	inline double BossReward(int WorldIndex, double Production) { return std::max(300.0, std::max(0.0, Production) * BossRewardSeconds) * World(WorldIndex).ValueMult; }
	/** Every boss ever beaten: +25 % on all catches, for good. */
	inline double BossBonus(int BossMask)
	{
		int Beaten = 0;
		for (int w = 0; w < NumWorlds; ++w)
		{
			Beaten += (BossMask >> w) & 1;
		}
		return 1.0 + 0.25 * Beaten;
	}

	/** Offset from the net centre lies inside the net sphere (creature size counts). */
	inline bool InNet(double Dx, double Dy, double Dz, double Radius, double CreatureSize)
	{
		const double R = Radius + CreatureSize;
		return Dx * Dx + Dy * Dy + Dz * Dz <= R * R;
	}
}
