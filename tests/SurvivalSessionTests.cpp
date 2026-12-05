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

RF_TEST(Ticket03_McSlotsPackExpansionAndHaulerSled) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    // 12 slots * 8 logs/slot = 96 logs (no kg weight rejection)
    RF_EXPECT_TRUE(session.AddItem("mat_log", 96).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_log"), 96);
    // 97th log fails because all 12 slots are full
    RF_EXPECT_FALSE(session.AddItem("mat_log", 1).ok);

    // Equip grass pack (20 slots) & leather pack (30 slots)
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("gear_grass_pack", 1).ok);
    RF_EXPECT_TRUE(session.EquipPack("gear_grass_pack").ok);
    RF_EXPECT_EQ(session.GetAwakener().slotCount, 20);

    RF_EXPECT_TRUE(session.AddItem("gear_leather_pack", 1).ok);
    RF_EXPECT_TRUE(session.EquipPack("gear_leather_pack").ok);
    RF_EXPECT_EQ(session.GetAwakener().slotCount, 30);

    // Unlock Wood Sled (18 slots) and transfer logs back and forth
    RF_EXPECT_TRUE(session.AddItem("mat_log", 16).ok);
    RF_EXPECT_TRUE(session.UnlockWoodSled().ok);
    RF_EXPECT_TRUE(session.StoreInSled("mat_log", 16).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_log"), 0);
    RF_EXPECT_TRUE(session.RetrieveFromSled("mat_log", 8).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_log"), 8);
}

RF_TEST(Ticket03_FourTierCraftingIronworkingChainAndRelicRepair) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    // Tier 1 crafting + campfire cooking unlocks M02_FIRST_FIRE & M05_FIRST_MEAL
    RF_EXPECT_TRUE(session.GatherResource("mat_vine", 6).ok);
    RF_EXPECT_TRUE(session.GatherResource("mat_stick", 11).ok);
    RF_EXPECT_TRUE(session.GatherResource("mat_stone", 8).ok);
    RF_EXPECT_TRUE(session.CraftRecipe("rcp_rope").ok);
    RF_EXPECT_TRUE(session.CraftRecipe("rcp_stone_axe").ok);
    RF_EXPECT_TRUE(session.CraftRecipe("rcp_fire_drill").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_campfire", session.GetAwakener().position, 0, 0, 0, "camp").ok);
    RF_EXPECT_TRUE(session.HasMilestone("M02_FIRST_FIRE"));

    RF_EXPECT_TRUE(session.AddItem("mat_raw_meat", 1).ok);
    RF_EXPECT_TRUE(session.CraftRecipe("rcp_cook_meat").ok);
    RF_EXPECT_TRUE(session.ConsumeItem("food_cooked_meat").ok);
    RF_EXPECT_TRUE(session.HasMilestone("M05_FIRST_MEAL"));

    // Tier 3 complete ironworking chain: CharcoalKiln -> Smelter(iron_ore + charcoal) -> Iron Ingot -> Forge(crowbar)
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 40).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 8).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_clay", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_iron_ore", 8).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 6).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_rope", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_tanned_hide", 4).ok);

    RF_EXPECT_TRUE(session.PlaceStructure("fac_charcoal_kiln", { 2.0f, -200.0f, 0.0f }, 1, 0, 0, "kiln").ok);
    RF_EXPECT_TRUE(session.StartPassiveJob("kiln", "rcp_charcoal").ok);
    session.Tick(750.0f);
    RF_EXPECT_TRUE(session.CollectPassiveOutputs("kiln").ok);
    RF_EXPECT_TRUE(session.StartPassiveJob("kiln", "rcp_charcoal").ok);
    session.Tick(750.0f);
    RF_EXPECT_TRUE(session.CollectPassiveOutputs("kiln").ok);
    RF_EXPECT_EQ(session.GetItemCount("proc_charcoal"), 8);

    RF_EXPECT_TRUE(session.PlaceStructure("fac_smelter", { 4.0f, -200.0f, 0.0f }, 2, 0, 0, "smelter").ok);
    for (int i = 0; i < 4; ++i) {
        RF_EXPECT_TRUE(session.StartPassiveJob("smelter", "rcp_iron_ingot").ok);
        session.Tick(750.0f);
        RF_EXPECT_TRUE(session.CollectPassiveOutputs("smelter").ok);
    }
    RF_EXPECT_EQ(session.GetItemCount("proc_iron_ingot"), 4);

    RF_EXPECT_TRUE(session.PlaceStructure("fac_forge", { 6.0f, -200.0f, 0.0f }, 3, 0, 0, "forge").ok);
    RF_EXPECT_TRUE(session.CraftRecipe("rcp_iron_crowbar").ok);
    RF_EXPECT_EQ(session.GetItemCount("tool_iron_crowbar"), 1);

    // Relic-Forged Gear at 0 durability enters Damaged state (never vanishes!) and repairs cleanly
    RF_EXPECT_TRUE(session.AddItem("tool_alloy_saw_axe", 1).ok);
    int relicSlot = -1;
    for (int i = 0; i < session.GetAwakener().slotCount; ++i) {
        if (session.GetAwakener().slots[i].occupied &&
            session.GetAwakener().slots[i].stack.itemId == "tool_alloy_saw_axe") {
            relicSlot = i;
            break;
        }
    }
    RF_EXPECT_TRUE(relicSlot >= 0);
    RF_EXPECT_TRUE(session.UseToolDurability(relicSlot, 100).ok);
    RF_EXPECT_EQ(session.GetItemCount("tool_alloy_saw_axe"), 1);
    RF_EXPECT_TRUE(session.GetAwakener().slots[relicSlot].stack.damaged);
    RF_EXPECT_TRUE(session.QuickRepairItem(relicSlot).ok);
    RF_EXPECT_FALSE(session.GetAwakener().slots[relicSlot].stack.damaged);
    RF_EXPECT_TRUE(session.GetAwakener().slots[relicSlot].stack.durability > 0);
}

RF_TEST(Ticket03_PassiveProcessingAndLowFrustrationSpoilage) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    RF_EXPECT_TRUE(session.AddItem("mat_stick", 20).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_rope", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_hide", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_raw_meat", 4).ok);
    RF_EXPECT_TRUE(session.AddItem("food_cooked_meat", 1).ok);

    RF_EXPECT_TRUE(session.PlaceStructure("bp_tanning_rack", { 1.0f, -200.0f, 0.0f }, 1, 0, 0, "tan").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_drying_rack", { 2.0f, -200.0f, 0.0f }, 2, 0, 0, "dry").ok);
    RF_EXPECT_TRUE(session.StartPassiveJob("tan", "rcp_tan_hide").ok);
    RF_EXPECT_TRUE(session.StartPassiveJob("dry", "rcp_make_jerky").ok);

    // 0.5 game day = 1440s -> tanned hide done; raw meat (2 left in bag) not yet spoiled
    session.Tick(1500.0f);
    RF_EXPECT_TRUE(session.CollectPassiveOutputs("tan").ok);
    RF_EXPECT_EQ(session.GetItemCount("proc_tanned_hide"), 1);
    RF_EXPECT_EQ(session.GetItemCount("mat_raw_meat"), 2);

    // Another 3000s (total 4500s > 1.5 game days = 4320s): raw meat spoils, jerky finishes & NEVER spoils
    session.Tick(3000.0f);
    RF_EXPECT_TRUE(session.CollectPassiveOutputs("dry").ok);
    RF_EXPECT_EQ(session.GetItemCount("food_jerky"), 2);
    RF_EXPECT_EQ(session.GetItemCount("mat_raw_meat"), 0);
    RF_EXPECT_EQ(session.GetItemCount("food_cooked_meat"), 1);

    // Tick past 4 game days total: cooked meat spoils (>3d = 8640s), jerky still stays!
    session.Tick(5000.0f);
    RF_EXPECT_EQ(session.GetItemCount("food_cooked_meat"), 0);
    RF_EXPECT_EQ(session.GetItemCount("food_jerky"), 2);
}

RF_TEST(Ticket04_DualTrackBuildingLoadBearingAndFullRefundDismantle) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 32).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 32).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 32).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_vine", 16).ok);

    // Emergency Lean-To unlocks M04_LEAN_TO and shelters player, Comfort Lv 0
    RF_EXPECT_TRUE(session.PlaceStructure("bp_lean_to", session.GetAwakener().position, 0, 0, 0, "leanto1").ok);
    RF_EXPECT_TRUE(session.HasMilestone("M04_LEAN_TO"));
    RF_EXPECT_TRUE(session.IsPlayerInShelter());
    RF_EXPECT_EQ(session.GetCurrentShelterComfort(), 0);

    // Floating wall with no foundation below fails load-bearing
    RF_EXPECT_FALSE(session.PlaceStructure("mod_wall", { 10.0f, 0.0f, 0.0f }, 5, 0, 0, "float_wall").ok);

    // Foundation -> wall -> dismantle wall refunds 100% of materials
    RF_EXPECT_TRUE(session.PlaceStructure("mod_foundation", { 10.0f, 0.0f, 0.0f }, 5, 0, 0, "f1").ok);
    int logsBeforeWall = session.GetItemCount("mat_log");
    RF_EXPECT_TRUE(session.PlaceStructure("mod_wall", { 10.0f, 0.0f, 3.0f }, 5, 0, 1, "w1").ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_log"), logsBeforeWall - 3);
    RF_EXPECT_TRUE(session.DismantleStructure("w1").ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_log"), logsBeforeWall);
}

RF_TEST(Ticket04_EnclosedShelterComfortLevelsAndRelicTarpImmunity) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.EquipPack("gear_leather_pack").ok || session.AddItem("gear_leather_pack", 1).ok);
    if (session.GetAwakener().slotCount < 30) {
        RF_EXPECT_TRUE(session.EquipPack("gear_leather_pack").ok);
    }

    RF_EXPECT_TRUE(session.AddItem("mat_log", 32).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 32).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 32).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_rope", 16).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_tanned_hide", 8).ok);
    RF_EXPECT_TRUE(session.AddItem("relic_waterproof_tarp", 1).ok);

    WorldPosition cabinPos{ 20.0f, 20.0f, 0.0f };
    session.SetPlayerPosition(cabinPos);

    // Build 1x1 enclosed cabin: foundation + 3 walls + closed doorway + wood roof + tarp roof comparison
    RF_EXPECT_TRUE(session.PlaceStructure("mod_foundation", cabinPos, 10, 10, 0, "cf").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_wall", cabinPos, 10, 10, 1, "cw1").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_wall", { 20.0f, 21.0f, 0.0f }, 10, 11, 1, "cw2").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_window_wall", { 21.0f, 20.0f, 0.0f }, 11, 10, 1, "cw3").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_doorway", { 19.0f, 20.0f, 0.0f }, 9, 10, 1, "cdoor").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_roof", cabinPos, 10, 10, 2, "croof").ok);

    RF_EXPECT_TRUE(session.IsPlayerInShelter());
    RF_EXPECT_EQ(session.GetCurrentShelterComfort(), 1);

    // Open door breaks enclosure
    RF_EXPECT_TRUE(session.ToggleDoor("cdoor", true).ok);
    RF_EXPECT_FALSE(session.IsPlayerInShelter());
    RF_EXPECT_TRUE(session.ToggleDoor("cdoor", false).ok);
    RF_EXPECT_TRUE(session.IsPlayerInShelter());

    // Add indoor hearth (Lv2, no chimney required) -> hide bed (Lv3) -> 2 storage racks (Lv4, no daylight required)
    RF_EXPECT_TRUE(session.PlaceStructure("fac_stone_hearth", cabinPos, 10, 10, 0, "chearth").ok);
    RF_EXPECT_EQ(session.GetCurrentShelterComfort(), 2);
    RF_EXPECT_TRUE(session.PlaceStructure("fac_hide_bed", cabinPos, 10, 10, 0, "cbed").ok);
    RF_EXPECT_EQ(session.GetCurrentShelterComfort(), 3);
    RF_EXPECT_TRUE(session.PlaceStructure("fac_storage_rack", cabinPos, 10, 10, 0, "crack1").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("fac_storage_rack", cabinPos, 10, 10, 0, "crack2").ok);
    RF_EXPECT_EQ(session.GetCurrentShelterComfort(), 4);

    // Rest grants 30-min (1800s) Well-Rested buff and unlocks F02_MODULAR_CABIN
    RF_EXPECT_TRUE(session.RestAndSaveCheckpoint().ok);
    RF_EXPECT_TRUE(session.HasMilestone("F02_MODULAR_CABIN"));
    RF_EXPECT_EQ(session.GetAwakener().vitals.wellRestedComfortLevel, 4);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.wellRestedRemainingSec, 1800.0f, 1.0f);
    RF_EXPECT_NEAR(session.GetAwakener().vitals.staminaCostMultiplier, 0.75f, 0.01f);

    // Rain wears wood roof durability, while Relic Tarp roof stays at 100%
    RF_EXPECT_TRUE(session.PlaceStructure("mod_foundation", { 30.0f, 20.0f, 0.0f }, 15, 10, 0, "tf").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_wall", { 30.0f, 20.0f, 0.0f }, 15, 10, 1, "tw").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("mod_tarp_roof", { 30.0f, 20.0f, 0.0f }, 15, 10, 2, "troof").ok);
    session.SetWeather(WeatherType::Rain);
    session.Tick(600.0f);
    for (const auto& s : session.GetStructures()) {
        if (s.placedId == "croof") RF_EXPECT_TRUE(s.durability < 100.0f);
        if (s.placedId == "troof") RF_EXPECT_NEAR(s.durability, 100.0f, 0.01f);
    }
}

RF_TEST(Ticket04_OutdoorWildernessFarmingWithDrySlowdownAndZeroWithering) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_tanned_hide", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_rope", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_seed_pack", 4).ok);

    RF_EXPECT_TRUE(session.PlaceStructure("bp_farm_plot", { 5.0f, -200.0f, 0.0f }, 2, 0, 0, "farm1").ok);
    RF_EXPECT_TRUE(session.PlantCrop("farm1", 0, "crop_fiber").ok);
    RF_EXPECT_TRUE(session.PlantCrop("farm1", 1, "crop_berry").ok);
    RF_EXPECT_TRUE(session.HasMilestone("F03_FIRST_FARM"));

    // Dry weather for 1.0 game day (2880s): grows at 35% -> ~0.35 progress, NEVER withers!
    session.SetWeather(WeatherType::Clear);
    session.Tick(2880.0f);
    for (const auto& s : session.GetStructures()) {
        if (s.placedId == "farm1") {
            RF_EXPECT_NEAR(s.farmSlots[0].progress, 0.35f, 0.05f);
            RF_EXPECT_FALSE(s.farmSlots[0].readyToHarvest);
        }
    }

    // Add RainCollector nearby (100% irrigated speed) and tick 0.65 game days (~1872s) -> fiber ready, harvest yields 4 vines!
    RF_EXPECT_TRUE(session.PlaceStructure("bp_rain_collector", { 6.0f, -200.0f, 0.0f }, 3, 0, 0, "raincol").ok);
    session.Tick(1900.0f);
    RF_EXPECT_TRUE(session.HarvestCrop("farm1", 0).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_vine"), 4);

    // Berry crop matures at 2.0 days (needs ~0.99 more irrigated days after 1.01 effective days) and regrows after harvest!
    session.Tick(3000.0f);
    RF_EXPECT_TRUE(session.HarvestCrop("farm1", 1).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_berry"), 4);
    for (const auto& s : session.GetStructures()) {
        if (s.placedId == "farm1") {
            RF_EXPECT_TRUE(s.farmSlots[1].occupied);
            RF_EXPECT_FALSE(s.farmSlots[1].readyToHarvest);
        }
    }
}

RF_RUN_ALL_TESTS()
