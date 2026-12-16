#include "Misc/AutomationTest.h"
#include "TKCatch.h"
#include "TKEconomy.h"

#if WITH_DEV_AUTOMATION_TESTS

// Run: Tools > Session Frontend > Automation, filter "TiefseeKolonie".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTKEconomyMathTest, "TiefseeKolonie.Economy.Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTKEconomyMathTest::RunTest(const FString& Parameters)
{
	using namespace TKEcon;

	// Closed-form bulk cost equals the summed single prices.
	double Sum = 0.0;
	for (int32 n = 5; n < 15; ++n)
	{
		Sum += NextCost(0, n);
	}
	TestTrue(TEXT("BulkCost matches sum"), FMath::IsNearlyEqual(BulkCost(0, 5, 10), Sum, Sum * 1e-9));

	// MaxAffordable: exact boundary and one below it.
	const double Exact = BulkCost(1, 3, 7);
	TestEqual(TEXT("MaxAffordable at exact cost"), MaxAffordable(1, 3, Exact), 7);
	TestEqual(TEXT("MaxAffordable just below"), MaxAffordable(1, 3, Exact * (1.0 - 1e-9)), 6);
	TestEqual(TEXT("MaxAffordable broke"), MaxAffordable(0, 0, 1.0), 0);

	TestEqual(TEXT("Milestones"), MilestoneMult(49), 2.0);
	TestEqual(TEXT("Next milestone"), NextMilestone(25), 50);

	TestEqual(TEXT("Light 30 = x1"), LightMult(30.0, false), 1.0);
	TestEqual(TEXT("Light 0 = x0.5"), LightMult(0.0, false), 0.5);
	TestEqual(TEXT("Light 100 bio = x2"), LightMult(100.0, true), 2.0);

	TestEqual(TEXT("Lava at eruption threshold"), LavaGain(4e7), MinLavaForEruption);
	TestEqual(TEXT("4x plankton = 2x lava"), LavaGain(16e7), 2 * LavaGain(4e7));
	TestEqual(TEXT("No lava for nothing"), LavaGain(0.0), 0);
	TestEqual(TEXT("Plates boost lava"), LavaGain(4e7, 1.0), 2 * LavaGain(4e7));
	TestEqual(TEXT("Plate boost is sqrt"), LavaGain(4e8, 4.0), 3 * LavaGain(4e8));
	TestEqual(TEXT("Magma stream x1.5"), LavaGain(16e7, 0.0, true), 6);
	TestTrue(TEXT("Milestone hints end"), NextLavaMilestoneText(EternalLightLava).IsEmpty() && !NextLavaMilestoneText(0.0).IsEmpty());
	TestEqual(TEXT("Lava x(1+sqrt)"), LavaMult(4.0, false), 3.0);
	TestEqual(TEXT("Glow core lava"), LavaMult(4.0, true), 3.8);
	TestEqual(TEXT("First plate"), PlateGain(LavaPerPlate), 1);
	TestEqual(TEXT("No plate early"), PlateGain(LavaPerPlate * 0.99), 0);
	TestEqual(TEXT("Plate mult"), PlateMult(4.0), 3.0);
	TestTrue(TEXT("Tier 5 opens with lava"), IsTierOpen(5, 100.0, 0) && !IsTierOpen(5, 99.0, 0));
	TestTrue(TEXT("Tier 6 opens at 5000 lava"), IsTierOpen(6, HadalLava, 0) && !IsTierOpen(6, HadalLava - 1.0, 0) && IsTierOpen(6, 0.0, 1));
	TestTrue(TEXT("Tier 7 needs a drift"), IsTierOpen(7, 0.0, 1) && !IsTierOpen(7, 1e9, 0));
	TestFalse(TEXT("Bad tier closed"), IsTierOpen(NumTiers, 0.0, 9));
	TestEqual(TEXT("First vein costs 1"), LavaNodeCost(0), 1);
	TestEqual(TEXT("Vein cost clamps"), LavaNodeCost(99), LavaNodeCost(NumLavaNodes - 1));

	TestEqual(TEXT("Format small"), FormatNumber(999.9), FString(TEXT("999")));
	TestEqual(TEXT("Format K"), FormatNumber(1500.0), FString(TEXT("1.50K")));
	TestEqual(TEXT("Format rollover"), FormatNumber(999999.0), FString(TEXT("1.00M")));
	TestEqual(TEXT("Format time"), FormatTime(125.0), FString(TEXT("2m 05s")));

	FTKEconomyState Bad;
	Bad.Cash = -5.0;
	Bad.Owned.SetNum(2);
	Bad.Light = 400.0;
	Bad.RelicMask = -1;
	Bad.LavaNodeMask = -1;
	Bad.Lava = 3.0;
	Bad.LavaSpent = 9.0;
	Bad.Sanitize();
	TestEqual(TEXT("Sanitize cash"), Bad.Cash, StartCash);
	TestEqual(TEXT("Sanitize tiers"), Bad.Owned.Num(), NumTiers);
	TestEqual(TEXT("Sanitize light"), Bad.Light, 100.0);
	TestEqual(TEXT("Sanitize relics"), Bad.RelicMask, (1 << NumRelics) - 1);
	TestEqual(TEXT("Sanitize veins"), Bad.LavaNodeMask, (1 << NumLavaNodes) - 1);
	TestEqual(TEXT("Sanitize spent lava"), Bad.LavaSpent, 3.0);
	for (int32 Id = 0; Id < NumRelics; ++Id)
	{
		TestTrue(TEXT("Relic has name and text"), FCString::Strlen(Relic(Id).Name) > 0 && FCString::Strlen(Relic(Id).Desc) > 0);
	}
	Bad.Gear = { -4, 999, 2, 0, 0, 7, 7 };
	Bad.Sanitize();
	TestEqual(TEXT("Sanitize gear count"), Bad.Gear.Num(), int32(TKCatch::NumGear));
	TestEqual(TEXT("Sanitize gear low"), Bad.Gear[0], 0);
	TestEqual(TEXT("Sanitize gear high"), Bad.Gear[1], TKCatch::Gear(1).MaxLevel);

	// Catch math (the full suite runs without the engine: Tools/Tests/catch_test.cpp).
	TestTrue(TEXT("Net grows"), TKCatch::NetRadius(1) > TKCatch::NetRadius(0));
	TestTrue(TEXT("Swing floor"), TKCatch::SwingCooldown(50) >= 0.22);
	TestTrue(TEXT("Creature pool fits max bait"), TKCatch::MaxCreatures(99) <= TKCatch::CreatureCap);
	TestEqual(TEXT("Fresh colony catches plankton"), TKCatch::PickSpecies(0.01, -1, false), int32(TKCatch::Sp_Plankton));
	TestEqual(TEXT("Combo cap"), TKCatch::ComboMult(50), 2.0);
	return true;
}

#endif
