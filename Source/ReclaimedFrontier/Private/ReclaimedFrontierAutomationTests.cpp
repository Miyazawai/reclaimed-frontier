#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "ReclaimedFrontier/CheckpointCodec.h"
#include "ReclaimedFrontier/SurvivalSession.h"
#include "RiverValleyWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FReclaimedFrontierVerticalSliceTest,
    "ReclaimedFrontier.VerticalSlice.FullOnboardingAndPerf",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FReclaimedFrontierVerticalSliceTest::RunTest(const FString& Parameters)
{
    const FString DataDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Data"));
    ReclaimedFrontier::DataRegistry Registry;
    std::string Err;
    TestTrue(TEXT("Load DataRegistry from Content/Data"),
        ReclaimedFrontier::CheckpointCodec::LoadDataFromDirectory(TCHAR_TO_UTF8(*DataDir), Registry, &Err));

    // Verify Valley terrain heightfield landmarks
    TestTrue(TEXT("Creek center depressed below water"), ARiverValleyWorld::GetValleyHeightMeters(0.0f, 0.0f) < -1.0f);
    TestTrue(TEXT("Watchtower ridge elevated above 20m"), ARiverValleyWorld::GetValleyHeightMeters(-160.0f, -60.0f) > 20.0f);
    TestTrue(TEXT("CryoVault clearing flat around 2m"), FMath::IsNearlyEqual(ARiverValleyWorld::GetValleyHeightMeters(0.0f, -200.0f), 2.0f, 0.5f));

    // Full South Bank -> Watchtower -> Bridge -> Relic -> Checkpoint loop inside UE runtime module
    ReclaimedFrontier::SurvivalSession Session(Registry);
    TestTrue(TEXT("WakeFromCryoVault"), Session.WakeFromCryoVault(false).ok);
    TestTrue(TEXT("M01_WAKE"), Session.HasMilestone("M01_WAKE"));

    TestTrue(TEXT("Add starter items"), Session.AddItem("mat_stone", 10).ok && Session.AddItem("mat_stick", 24).ok
        && Session.AddItem("mat_log", 6).ok && Session.AddItem("mat_vine", 16).ok
        && Session.AddItem("mat_raw_meat", 2).ok && Session.AddItem("food_clean_water", 2).ok);

    TestTrue(TEXT("Craft rope & fire drill"), Session.CraftRecipe("rcp_rope").ok && Session.CraftRecipe("rcp_fire_drill").ok);
    TestTrue(TEXT("Place campfire (M02_FIRST_FIRE)"), Session.PlaceStructure("bp_campfire", { 1.0f, -200.0f, 2.0f }, 0, -100, 0, "fire").ok);
    TestTrue(TEXT("Has M02_FIRST_FIRE"), Session.HasMilestone("M02_FIRST_FIRE"));

    Session.SetWeather(ReclaimedFrontier::WeatherType::Rain);
    Session.Tick(65.0f);
    TestTrue(TEXT("Wet affliction after 1m rain"), Session.HasAffliction(ReclaimedFrontier::AfflictionType::Wet));
    Session.SetWeather(ReclaimedFrontier::WeatherType::Clear);
    TestTrue(TEXT("Refuel fire after rain"), Session.RefuelFire("fire", 16.0f).ok);
    Session.SetPlayerPosition({ 1.0f, -200.0f, 2.0f });
    Session.Tick(16.0f);
    TestFalse(TEXT("Dried by fire in 15s"), Session.HasAffliction(ReclaimedFrontier::AfflictionType::Wet));
    TestTrue(TEXT("Has M03_FIRST_RAIN"), Session.HasMilestone("M03_FIRST_RAIN"));

    TestTrue(TEXT("Place LeanTo (M04_LEAN_TO)"), Session.PlaceStructure("bp_lean_to", { 2.0f, -200.0f, 2.0f }, 1, -100, 0, "lean").ok);
    TestTrue(TEXT("Has M04_LEAN_TO"), Session.HasMilestone("M04_LEAN_TO"));

    TestTrue(TEXT("Cook meat"), Session.CraftRecipe("rcp_cook_meat").ok);
    TestTrue(TEXT("Drink & eat for M05_FIRST_MEAL"), Session.ConsumeItem("food_clean_water").ok && Session.ConsumeItem("food_cooked_meat").ok);
    TestTrue(TEXT("Has M05_FIRST_MEAL"), Session.HasMilestone("M05_FIRST_MEAL"));

    TestTrue(TEXT("Climb Watchtower (M06_WATCHTOWER)"), Session.ClimbWatchtower().ok);
    TestTrue(TEXT("Has M06_WATCHTOWER"), Session.HasMilestone("M06_WATCHTOWER"));

    // Save checkpoint, advance away & test death rollback epoch update
    std::string SavedJson;
    TestTrue(TEXT("Rest and save checkpoint in shelter"), Session.RestAndSaveCheckpoint(&SavedJson).ok);
    const int PreDeathEpoch = Session.GetStateEpoch();
    Session.SetPlayerPosition({ 99.0f, 99.0f, 5.0f });
    TestTrue(TEXT("Trigger fall death rollback"), Session.ApplyFallDamage(25.0f).ok);
    TestTrue(TEXT("Death rollback increments state epoch"), Session.GetStateEpoch() > PreDeathEpoch);
    TestTrue(TEXT("Restored back near CryoVault"), FMath::IsNearlyEqual(Session.GetAwakener().position.x, 1.0f, 1.5f));

    // Spawn ARiverValleyWorld in current UWorld to verify HISM forest & bridge plank collision
    UWorld* TestWorld = (GEngine && GEngine->GetWorldContexts().Num() > 0) ? GEngine->GetWorldContexts()[0].World() : nullptr;
    TestNotNull(TEXT("Loaded game UWorld exists"), TestWorld);
    if (TestWorld)
    {
        ARiverValleyWorld* Valley = TestWorld->SpawnActor<ARiverValleyWorld>(ARiverValleyWorld::StaticClass());
        TestNotNull(TEXT("Spawned ARiverValleyWorld actor"), Valley);
        if (Valley)
        {
            TestTrue(TEXT("HISM pine forest populated (>500)"), Valley->GetPineTreeInstanceCount() > 500);
            TestTrue(TEXT("HISM boulders populated (>100)"), Valley->GetBoulderInstanceCount() > 100);
            Valley->UpdateFromSession(Session);
            const UStaticMeshComponent* Plank = Valley->GetBridgePlankWalkway();
            TestNotNull(TEXT("Bridge plank walkway exists"), Plank);
            if (Plank)
            {
                TestEqual(TEXT("Bridge plank disabled before crossing"), Plank->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
            }
            TestTrue(TEXT("Cross Collapsed Bridge"), Session.CrossCollapsedBridge().ok);
            Valley->UpdateFromSession(Session);
            if (Plank)
            {
                TestEqual(TEXT("Bridge plank blocks pawn after crossing"), Plank->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
            }
            Valley->Destroy();
        }
    }
    else
    {
        TestTrue(TEXT("Cross Collapsed Bridge"), Session.CrossCollapsedBridge().ok);
    }

    TestTrue(TEXT("Collect Relic Tarp"), Session.CollectRelic("relic_bridge_tarp").ok);
    TestEqual(TEXT("Has relic_waterproof_tarp"), Session.GetItemCount("relic_waterproof_tarp"), 1);

    // Milestone 1 UE runtime smoke verification: Multi-hit tree felling, roast rack & step-by-step ghost build
    TestTrue(TEXT("Equip stone axe for multi-hit test"), Session.AddItem("tool_stone_axe", 1).ok);
    for (int32 h = 0; h < 4; ++h)
    {
        TestTrue(TEXT("HitWorldNode felling strike"), Session.HitWorldNode("node_south_fir_1", 1, true).ok);
    }
    TestEqual(TEXT("treesFelled == 1"), Session.GetStats().treesFelled, 1);
    TestTrue(TEXT("Place raw meat on campfire roast rack"), Session.PlaceRawMeatOnFire("fire").ok);
    Session.Tick(19.0f);
    TestTrue(TEXT("Collect cooked meat from roast rack"), Session.TakeMeatFromFire("fire").ok);
    TestTrue(TEXT("Place ghost LeanTo"), Session.PlaceStructure("bp_lean_to", { 2.0f, -200.0f, 2.0f }, 1, -100, 0, "ghost1", 45.0f, true).ok);
    TestTrue(TEXT("Contribute first ghost material"), Session.ContributeStructureMaterial("ghost1").ok);

    // Performance check: 100 ticks at 10Hz must average < 1.0 ms
    const double StartSec = FPlatformTime::Seconds();
    for (int32 i = 0; i < 100; ++i)
    {
        Session.Tick(0.1f);
    }
    const double AvgMs = ((FPlatformTime::Seconds() - StartSec) * 1000.0) / 100.0;
    AddInfo(FString::Printf(TEXT("10Hz SurvivalSession average tick time: %.4f ms"), AvgMs));
    TestTrue(TEXT("10Hz domain tick budget < 1.0 ms"), AvgMs < 1.0);

    return true;
}
