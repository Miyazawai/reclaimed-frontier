#include "ReclaimedFrontier/CheckpointCodec.h"
#include "ReclaimedFrontier/SurvivalSession.h"
#include "TestFramework.h"

#include <algorithm>
#include <string>

using namespace ReclaimedFrontier;

static DataRegistry LoadSliceRegistry() {
    DataRegistry reg;
    std::string err;
    bool ok = CheckpointCodec::LoadDataFromDirectory(RF_DATA_DIR, reg, &err);
    if (!ok) {
        RfTest::Fail("LoadDataFromDirectory", __FILE__, __LINE__, err);
    }
    return reg;
}

RF_TEST(Ticket01_LoadDataTablesAndVerifyTuning) {
    DataRegistry reg;
    std::string err;
    RF_EXPECT_TRUE(CheckpointCodec::LoadDataFromDirectory(RF_DATA_DIR, reg, &err));
    RF_EXPECT_NEAR(reg.tuning.dayLengthRealMinutes, 48.0f, 0.01f);
    RF_EXPECT_NEAR(reg.tuning.rainSoakMinutes, 1.0f, 0.01f);
    RF_EXPECT_NEAR(reg.tuning.fireDrySeconds, 15.0f, 0.01f);
    RF_EXPECT_EQ(reg.tuning.baseInventorySlots, 12);
    RF_EXPECT_EQ(reg.tuning.grassPackSlots, 20);
    RF_EXPECT_EQ(reg.tuning.leatherPackSlots, 30);
    RF_EXPECT_EQ(reg.tuning.woodSledSlots, 18);
    RF_EXPECT_TRUE(reg.FindItem("mat_log") != nullptr);
    RF_EXPECT_EQ(reg.FindItem("mat_log")->maxStack, 8);
    RF_EXPECT_TRUE(reg.FindItem("proc_iron_ingot") != nullptr);
    RF_EXPECT_TRUE(reg.FindItem("tool_alloy_saw_axe") != nullptr);
    RF_EXPECT_TRUE(reg.FindItem("tool_alloy_saw_axe")->relicGear);
    RF_EXPECT_TRUE(reg.FindRecipe("rcp_iron_ingot") != nullptr);
    RF_EXPECT_TRUE(reg.FindStructure("mod_tarp_roof") != nullptr);
    RF_EXPECT_TRUE(reg.FindCrop("crop_ginger") != nullptr);
    RF_EXPECT_TRUE(reg.FindWildlife("wild_wolf") != nullptr);
    RF_EXPECT_EQ(static_cast<int>(reg.milestones.size()), 10);
    RF_EXPECT_EQ(static_cast<int>(reg.archives.size()), 8);
}

RF_TEST(Ticket01_WakeFromCryoVaultInitializesAwakener) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    ActionResult res = session.WakeFromCryoVault(false);
    RF_EXPECT_TRUE(res.ok);
    RF_EXPECT_EQ(session.GetAwakener().slotCount, 12);
    RF_EXPECT_EQ(static_cast<int>(session.GetAwakener().slots.size()), 12);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.health, 100.0f, 0.01f);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.hunger, 100.0f, 0.01f);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.thirst, 100.0f, 0.01f);
    RF_EXPECT_TRUE(session.HasMilestone("M01_WAKE"));

    int revealedCount = static_cast<int>(std::count(
        session.GetCartography().revealedTiles.begin(),
        session.GetCartography().revealedTiles.end(),
        true));
    RF_EXPECT_TRUE(revealedCount > 0);
}

RF_TEST(Ticket02_DayNightAndWellFedVitals) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    // Initially hunger=100, thirst=100 -> Well-Fed active (+20% MaxStamina, +25% regen)
    RF_EXPECT_TRUE(session.GetAwakener().vitals.wellFedActive);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.maxStamina, 120.0f, 0.01f);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.staminaRegenMultiplier, 1.25f, 0.01f);

    // 48 min day cycle: 32m day (1920s), 16m night (960s)
    RF_EXPECT_FALSE(session.IsNight());
    session.Tick(1925.0f);
    RF_EXPECT_TRUE(session.IsNight());

    // After ~32m, thirst (<70%) drops Well-Fed bonus (48m full to 0 -> at 32.08m thirst is ~33%)
    RF_EXPECT_FALSE(session.GetAwakener().vitals.wellFedActive);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.maxStamina, 100.0f, 0.01f);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.staminaRegenMultiplier, 1.0f, 0.01f);
}

RF_TEST(Ticket02_OneMinRainSoakAndFifteenSecFireDry) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 5).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 6).ok);

    // Rain outdoors for 60s -> Wet
    session.SetWeather(WeatherType::Rain);
    session.Tick(60.0f);
    RF_EXPECT_TRUE(session.HasAffliction(AfflictionType::Wet));

    // Switch to Clear, build campfire nearby, tick 15s -> Dry & M03_FIRST_RAIN
    session.SetWeather(WeatherType::Clear);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_campfire", session.GetAwakener().position, 0, 0, 0, "camp1").ok);
    session.Tick(15.0f);
    RF_EXPECT_FALSE(session.HasAffliction(AfflictionType::Wet));
    RF_EXPECT_TRUE(session.HasMilestone("M03_FIRST_RAIN"));
}

RF_TEST(Ticket02_WetColdHypothermiaAndStewCure) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    // Advance to night (1925s) in Clear weather, then Rain 60s -> Wet, then ColdSnap 600s -> Hypothermia
    session.Tick(1925.0f);
    session.SetWeather(WeatherType::Rain);
    session.Tick(60.0f);
    RF_EXPECT_TRUE(session.HasAffliction(AfflictionType::Wet));
    session.SetWeather(WeatherType::ColdSnap);
    session.Tick(600.0f);
    RF_EXPECT_TRUE(session.HasAffliction(AfflictionType::Hypothermia));
    RF_EXPECT_TRUE(session.GetAwakener().vitals.health < 100.0f);

    // Drinking hot ginger stew grants ColdResist buff and clears hypothermia
    RF_EXPECT_TRUE(session.AddItem("stew_ginger_meat", 1).ok);
    RF_EXPECT_TRUE(session.ConsumeItem("stew_ginger_meat").ok);
    RF_EXPECT_EQ(static_cast<int>(session.GetAwakener().activeStewBuff), static_cast<int>(StewBuffType::ColdResist));
    session.Tick(10.0f);
    RF_EXPECT_FALSE(session.HasAffliction(AfflictionType::Hypothermia));
}

RF_TEST(Ticket02_BleedingFractureInfectionRemediesAndFireRainShield) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("med_bandage", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("med_splint", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("stew_herb_tea", 1).ok);

    // Bleeding -> bandage
    RF_EXPECT_TRUE(session.InflictBleeding(15.0f).ok);
    RF_EXPECT_TRUE(session.HasAffliction(AfflictionType::Bleeding));
    RF_EXPECT_TRUE(session.ConsumeItem("med_bandage").ok);
    RF_EXPECT_FALSE(session.HasAffliction(AfflictionType::Bleeding));

    // Fracture -> splint
    RF_EXPECT_TRUE(session.ApplyFallDamage(4.5f).ok);
    RF_EXPECT_TRUE(session.HasAffliction(AfflictionType::Fracture));
    RF_EXPECT_TRUE(session.ConsumeItem("med_splint").ok);
    RF_EXPECT_FALSE(session.HasAffliction(AfflictionType::Fracture));

    // Raw water infection -> cured by herb tea + tick
    RF_EXPECT_TRUE(session.DrinkRawWater().ok);
    RF_EXPECT_TRUE(session.HasAffliction(AfflictionType::Infection));
    RF_EXPECT_TRUE(session.ConsumeItem("stew_herb_tea").ok);
    session.Tick(20.0f);
    RF_EXPECT_FALSE(session.HasAffliction(AfflictionType::Infection));

    // Unroofed campfire burns out in heavy rain, stone hearth survives rain
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 15).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 6).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 2).ok);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_campfire", { 10.0f, 0.0f, 0.0f }, 5, 0, 0, "open_fire").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("fac_stone_hearth", { 20.0f, 0.0f, 0.0f }, 10, 0, 0, "hearth1").ok);
    session.SetWeather(WeatherType::Rain);
    session.Tick(120.0f);
    for (const auto& s : session.GetStructures()) {
        if (s.placedId == "open_fire") RF_EXPECT_NEAR(s.fuelRemainingSec, 0.0f, 0.01f);
        if (s.placedId == "hearth1") RF_EXPECT_TRUE(s.fuelRemainingSec > 0.0f);
    }
}

RF_RUN_ALL_TESTS()
