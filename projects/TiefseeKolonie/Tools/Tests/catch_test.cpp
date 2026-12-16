// Plain C++ test of the catch math. Run: g++ -std=c++20 -I Source/TiefseeKolonie Tools/Tests/catch_test.cpp -o /tmp/ct && /tmp/ct
#include "TKCatch.h"
#include <cstdio>
#include <cstdlib>

static int Failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++Failures; } } while (0)

int main()
{
	using namespace TKCatch;
	// Gear prices rise geometrically and stay finite at max level.
	for (int g = 0; g < NumGear; ++g)
	{
		CHECK(GearCost(g, 0) == Gear(g).BaseCost);
		CHECK(GearCost(g, 1) > GearCost(g, 0));
		CHECK(std::isfinite(GearCost(g, Gear(g).MaxLevel)));
		CHECK(!IsMaxed(g, Gear(g).MaxLevel - 1) && IsMaxed(g, Gear(g).MaxLevel));
	}
	CHECK(GearCost(0, -5) == Gear(0).BaseCost); // negative levels clamp
	// Upgrades improve monotonically and respect floors/caps.
	for (int l = 0; l < 20; ++l)
	{
		CHECK(NetRadius(l + 1) > NetRadius(l));
		CHECK(SwingCooldown(l + 1) <= SwingCooldown(l));
		CHECK(SwingCooldown(l) >= 0.22);
		CHECK(SpawnInterval(l) >= 0.25);
		CHECK(MaxCreatures(l) <= CreatureCap);
		CHECK(DroneCount(l) <= Gear(Gear_Drones).MaxLevel);
	}
	CHECK(MaxCreatures(Gear(Gear_Bait).MaxLevel) == CreatureCap);
	CHECK(NetReach(0) > NetRadius(0)); // ring centre ahead of the eye
	// Combo caps at x2.
	CHECK(ComboMult(0) == 1.0 && ComboMult(10) == 2.0 && ComboMult(99) == 2.0 && ComboMult(-3) == 1.0);
	// Value: flat floor before production, production-scaled after; jelly beats plankton.
	CHECK(CatchValue(Sp_Plankton, 0.0, 1.0, 0, 0) == 1.0);
	CHECK(CatchValue(Sp_Plankton, 0.0, 0.0, 0, 0) == 1.0);        // flat scale never below 1
	CHECK(CatchValue(Sp_Plankton, -50.0, 1.0, 0, 0) == 1.0);      // no negative production
	CHECK(CatchValue(Sp_Jelly, 1000.0, 1.0, 0, 0) == 2500.0 * ProdShare);
	// Worlds: richer and harder in order; each opens only after the boss before it and enough eruptions.
	for (int w = 1; w < NumWorlds; ++w)
	{
		CHECK(World(w).ValueMult > World(w - 1).ValueMult);
		CHECK(World(w).BossHP > World(w - 1).BossHP);
		CHECK(World(w).SpeedMult >= World(w - 1).SpeedMult);
		CHECK(!WorldOpen(w, 0, 99));                                  // boss not beaten
		CHECK(!WorldOpen(w, 1 << (w - 1), World(w).MinEruptions - 1)); // too few eruptions
		CHECK(WorldOpen(w, 1 << (w - 1), World(w).MinEruptions));
	}
	CHECK(WorldOpen(0, 0, 0) && !WorldOpen(-1, 15, 9) && !WorldOpen(NumWorlds, 15, 9));
	CHECK(BossBonus(0) == 1.0 && BossBonus(0b1011) == 1.75);
	CHECK(BossReward(0, 0.0) == 300.0 && BossReward(1, 10.0) == 1200.0 * 5.0);
	CHECK(HarpoonDamage(4) == 2.0 && HarpoonDamage(-2) == 1.0);
	// Tree layout: children one row up, parents centred over them, no two nodes on the same spot.
	{
		float Col[NumGear];
		int Depth[NumGear];
		const int Columns = TreeLayout(Col, Depth);
		CHECK(Columns >= 2 && Columns <= NumGear);
		for (int g = 0; g < NumGear; ++g)
		{
			CHECK(Col[g] >= 0.f && Col[g] <= Columns - 1);
			if (Gear(g).Parent >= 0)
			{
				CHECK(Depth[g] == Depth[Gear(g).Parent] + 1);
			}
			for (int h = g + 1; h < NumGear; ++h)
			{
				CHECK(!(Depth[g] == Depth[h] && std::fabs(Col[g] - Col[h]) < 0.5f));
			}
		}
	}
	// Air: base dive, grows per tank level, capped at max level.
	CHECK(AirSeconds(0) == 25.0 && AirSeconds(1) > AirSeconds(0) && AirSeconds(99) == AirSeconds(Gear(Gear_Air).MaxLevel) && AirSeconds(-4) == 25.0);
	CHECK(CatchValue(Sp_Jelly, 0.0, 1.0, 0, 0) > CatchValue(Sp_Plankton, 0.0, 1.0, 0, 0));
	CHECK(CatchValue(Sp_Lantern, 1.0, 1.0, 1, 10) == 15.0 * 1.3 * 2.0);
	// Species gates: each Revier level opens a richer species; weights split the rest.
	CHECK(PickSpecies(0.01, 0, false) == Sp_Plankton);
	CHECK(PickSpecies(0.01, 0, true) == Sp_GoldJelly);
	CHECK(PickSpecies(0.99, 0, false) == Sp_Jelly);     // start: plankton 55 + jelly 30
	CHECK(PickSpecies(0.99, -1, false) == Sp_Plankton); // nothing open: plankton fallback
	for (int t = 0; t <= Gear(Gear_Territory).MaxLevel; ++t)
	{
		bool Seen[NumSpecies] = {};
		for (int r = 0; r < 1000; ++r)
		{
			Seen[PickSpecies(r / 1000.0, t, false)] = true;
		}
		for (int i = 0; i < NumSpecies; ++i)
		{
			const bool bOpen = Species(i).MinTerritory >= 0 && t >= Species(i).MinTerritory;
			CHECK(Seen[i] == bOpen); // every open species can appear, no locked one does
		}
	}
	CHECK(Species(Sp_ReefFish).MinTerritory <= Gear(Gear_Territory).MaxLevel); // the last one is reachable
	CHECK(CatchValue(Sp_ReefFish, 0.0, 1.0, 0, 0) > CatchValue(Sp_Crab, 0.0, 1.0, 0, 0));
	// The grown field stays inside the arena (cliffs at 5400 cm, base centre 2600 cm from the heart).
	CHECK(2900.0 + FieldShift(99) + FieldRadius(99) <= 5000.0 && 2900.0 + FieldShift(99) - FieldRadius(99) >= 2000.0); // clear of the wall rocks and the safe zone (1800)
	// Net sphere test incl. creature size.
	CHECK(InNet(70, 0, 0, 70, 0) && !InNet(71, 0, 0, 70, 0) && InNet(75, 0, 0, 70, 5));
	// Upgrade tree: parents exist, chains reach a root (no cycles), every branch has a root reachable node.
	for (int g = 0; g < NumGear; ++g)
	{
		CHECK(Gear(g).Parent >= -1 && Gear(g).Parent < NumGear && Gear(g).Parent != g);
		CHECK(Gear(g).Branch >= 0 && Gear(g).Branch < NumBranches);
		int Node = g, Steps = 0;
		while (Node >= 0 && Steps <= NumGear) { Node = Gear(Node).Parent; ++Steps; }
		CHECK(Node == -1);
	}
	for (int b = 0; b < NumBranches; ++b)
	{
		bool Any = false;
		for (int g = 0; g < NumGear; ++g) Any |= Gear(g).Branch == b;
		CHECK(Any);
	}
	// Tools improve with level and stay sane.
	for (int l = 0; l < 20; ++l)
	{
		CHECK(HarpoonRange(l + 1) > HarpoonRange(l) && HarpoonCooldown(l + 1) <= HarpoonCooldown(l) && HarpoonCooldown(l) >= 0.4);
		CHECK(SuctionPull(l) > 150.0); // outpaces every calm animal (max 82 cm/s)
		CHECK(SonarCooldown(l + 1) <= SonarCooldown(l) && SonarCooldown(l) >= 4.0 && SonarStun(l + 1) > SonarStun(l));
		CHECK(AirDrain(l + 1) < AirDrain(l) && AirDrain(l) > 0.0 && SwimMult(l) >= 1.0);
	}
	CHECK(LuckChance(Gear(Gear_Luck).MaxLevel) < 1.0);
	// Out-of-range lookups clamp instead of reading garbage.
	CHECK(&Gear(-1) == &Gear(0) && &Species(99) == &Species(NumSpecies - 1));
	// Gear buy greedy sim: first net upgrade within ~1 min of catching plankton at 1.5 catches/s.
	double Cash = 15, T = 0; int Net = 0;
	while (Net < 1 && T < 600) { Cash += 1.5 * CatchValue(Sp_Plankton, 0, 1, 0, 3); T += 1; if (Cash >= GearCost(Gear_NetSize, Net)) { Cash -= GearCost(Gear_NetSize, Net); ++Net; } }
	CHECK(T < 60);
	std::printf("%s (%d failures), first net upgrade after %.0f s\n", Failures ? "FAILED" : "OK", Failures, T);
	return Failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
