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

RF_TEST(Ticket05_DeerStealthHuntingAndWolfTorchRepel) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("wpn_simple_bow", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("ammo_bone_arrow", 5).ok);
    RF_EXPECT_TRUE(session.AddItem("tool_torch", 1).ok);

    RF_EXPECT_TRUE(session.SpawnWildlife("wild_deer", { 50.0f, -150.0f, 0.0f }, "deer1").ok);
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_deer", { 80.0f, -150.0f, 0.0f }, "deer2").ok);

    // Standing approach within 14m alerts deer1 (distance+posture stealth, no wind-scent check)
    session.SetCrouching(false);
    session.SetPlayerPosition({ 36.0f, -150.0f, 0.0f });
    session.Tick(1.0f);
    for (const auto& w : session.GetWildlife()) {
        if (w.entityId == "deer1") {
            RF_EXPECT_TRUE(w.alerted);
            RF_EXPECT_TRUE(w.fleeing);
        }
    }

    // Crouch approach to 12m keeps deer2 unalerted; first bow shot wounds & leaves blood trail, second kills
    session.SetCrouching(true);
    session.SetPlayerPosition({ 68.0f, -150.0f, 0.0f });
    session.Tick(1.0f);
    for (const auto& w : session.GetWildlife()) {
        if (w.entityId == "deer2") {
            RF_EXPECT_FALSE(w.alerted);
            RF_EXPECT_FALSE(w.fleeing);
        }
    }
    RF_EXPECT_TRUE(session.AttackWildlife("deer2", "wpn_simple_bow", 12.0f).ok);
    for (const auto& w : session.GetWildlife()) {
        if (w.entityId == "deer2") {
            RF_EXPECT_TRUE(w.alive);
            RF_EXPECT_TRUE(w.wounded);
            RF_EXPECT_TRUE(w.bloodTrailActive);
            RF_EXPECT_TRUE(w.fleeing);
        }
    }
    RF_EXPECT_TRUE(session.AttackWildlife("deer2", "wpn_simple_bow", 20.0f).ok);
    for (const auto& w : session.GetWildlife()) {
        if (w.entityId == "deer2") {
            RF_EXPECT_FALSE(w.alive);
        }
    }
    RF_EXPECT_EQ(session.GetItemCount("mat_raw_meat"), 4);
    RF_EXPECT_EQ(session.GetItemCount("mat_hide"), 2);
    RF_EXPECT_EQ(session.GetItemCount("mat_bone"), 2);

    // Wolf pack repelled by lit torch
    session.SetPlayerPosition({ 0.0f, -200.0f, 0.0f });
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_wolf", { 8.0f, -200.0f, 0.0f }, "wolf1").ok);
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_wolf", { 12.0f, -200.0f, 0.0f }, "wolf2").ok);
    session.SetHoldingLitTorch(true);
    RF_EXPECT_TRUE(session.RepelWolvesWithTorch().ok);
    for (const auto& w : session.GetWildlife()) {
        if (w.speciesId == "wild_wolf") {
            RF_EXPECT_TRUE(w.fleeing);
        }
    }
}

RF_TEST(Ticket05_AttractionRaidAndShelterSanctuaryRegrowth) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_FALSE(session.GetResourceNodes().empty());

    RF_EXPECT_TRUE(session.AddItem("mat_log", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 12).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_vine", 6).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_rope", 2).ok);

    // Place lean-to at (10, -200) -> 25m Sanctuary covers node_camp_pine, does NOT cover node_wild_berry at (100, -200)
    RF_EXPECT_TRUE(session.PlaceStructure("bp_lean_to", { 10.0f, -200.0f, 0.0f }, 5, -100, 0, "camp_lean").ok);
    RF_EXPECT_TRUE(session.IsPositionInSanctuary({ 10.0f, -200.0f, 0.0f }));
    RF_EXPECT_FALSE(session.IsPositionInSanctuary({ 100.0f, -200.0f, 0.0f }));

    RF_EXPECT_TRUE(session.GatherWorldNode("node_camp_pine").ok);
    RF_EXPECT_TRUE(session.GatherWorldNode("node_wild_berry").ok);

    // Advance 3.5 game days (10080s): wild berry regrows, sanctuary pine stays depleted
    session.Tick(10080.0f);
    for (const auto& n : session.GetResourceNodes()) {
        if (n.id == "node_camp_pine") RF_EXPECT_TRUE(n.harvested);
        if (n.id == "node_wild_berry") RF_EXPECT_FALSE(n.harvested);
    }

    // Bring fresh hunt meat to drying rack outdoors -> high attraction triggers nocturnal probe once per 2-day cooldown
    RF_EXPECT_TRUE(session.AddItem("mat_raw_meat", 6).ok);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_drying_rack", { 11.0f, -200.0f, 0.0f }, 6, -100, 0, "rack1").ok);
    RF_EXPECT_TRUE(session.StoreRawMeatInRack("rack1", 4).ok);
    RF_EXPECT_TRUE(session.GetCampAttractionScore() >= 40.0f);

    // Advance from 3.5 days (phase 0.50) +600s -> phase 0.71 (Night window >= 0.6667)
    session.Tick(600.0f);
    RF_EXPECT_TRUE(session.IsNight());
    RF_EXPECT_TRUE(session.HasPendingAttractionRaid());
    RF_EXPECT_EQ(session.GetAttractionRaidCount(), 1);

    // Advance 1.0 more game day (2880s): still under 2.0-day cooldown, raid count stays 1!
    session.Tick(2880.0f);
    RF_EXPECT_EQ(session.GetAttractionRaidCount(), 1);
}

RF_TEST(Ticket06_WatchtowerCartographyCustomMarkersAndBridgeRelic) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    auto countRevealed = [&]() {
        int count = 0;
        for (bool b : session.GetCartography().revealedTiles) {
            if (b) ++count;
        }
        return count;
    };

    const int initialRevealed = countRevealed();
    RF_EXPECT_TRUE(initialRevealed > 0);

    // Exploring reveals new cartography tiles around Awakener
    session.SetPlayerPosition({ 180.0f, -120.0f, 5.0f });
    const int afterExploreRevealed = countRevealed();
    RF_EXPECT_TRUE(afterExploreRevealed > initialRevealed);

    // Watchtower climb reveals panoramic tiles & completes South Bank onboarding M06_WATCHTOWER
    RF_EXPECT_FALSE(session.HasClimbedWatchtower());
    RF_EXPECT_TRUE(session.ClimbWatchtower().ok);
    RF_EXPECT_TRUE(session.HasClimbedWatchtower());
    RF_EXPECT_TRUE(session.HasMilestone("M06_WATCHTOWER"));
    RF_EXPECT_TRUE(countRevealed() > afterExploreRevealed);

    // Relic on north end of Collapsed Highway Bridge requires crossing first, and can only be collected once
    RF_EXPECT_FALSE(session.HasCrossedBridge());
    RF_EXPECT_FALSE(session.CollectRelic("relic_bridge_tarp").ok);
    RF_EXPECT_TRUE(session.CrossCollapsedBridge().ok);
    RF_EXPECT_TRUE(session.HasCrossedBridge());
    RF_EXPECT_TRUE(session.CollectRelic("relic_bridge_tarp").ok);
    RF_EXPECT_EQ(session.GetItemCount("relic_waterproof_tarp"), 1);
    RF_EXPECT_TRUE(session.HasMilestone("F01_BRIDGE_RELIC"));
    RF_EXPECT_FALSE(session.CollectRelic("relic_bridge_tarp").ok);
    RF_EXPECT_EQ(session.GetItemCount("relic_waterproof_tarp"), 1);

    // Discover all 8 River Valley archives without duplication
    const char* arcIds[8] = {
        "ARC_RV_01", "ARC_RV_02", "ARC_RV_03", "ARC_RV_04",
        "ARC_RV_05", "ARC_RV_06", "ARC_RV_07", "ARC_RV_08"
    };
    for (const char* id : arcIds) {
        RF_EXPECT_TRUE(session.DiscoverArchive(id).ok);
    }
    RF_EXPECT_TRUE(session.DiscoverArchive("ARC_RV_01").ok);
    RF_EXPECT_EQ(static_cast<int>(session.GetDiscoveredArchives().size()), 8);
    RF_EXPECT_FALSE(session.DiscoverArchive("ARC_DOES_NOT_EXIST").ok);

    // Custom Map Markers
    RF_EXPECT_TRUE(session.AddMapMarker("South Camp", { 10.0f, -200.0f, 0.0f }).ok);
    RF_EXPECT_EQ(static_cast<int>(session.GetCartography().markers.size()), 1);
    RF_EXPECT_EQ(session.GetCartography().markers[0].label, std::string("South Camp"));
    const std::string markerId = session.GetCartography().markers[0].id;
    RF_EXPECT_TRUE(session.RemoveMapMarker(markerId).ok);
    RF_EXPECT_TRUE(session.GetCartography().markers.empty());
    RF_EXPECT_FALSE(session.RemoveMapMarker(markerId).ok);
}

RF_TEST(Ticket07_CheckpointRoundTripDeathRollbackAndPermadeath) {
    DataRegistry reg = LoadSliceRegistry();

    // 1. Rich standard-mode session -> save checkpoint -> deserialize round-trip
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("gear_grass_pack", 1).ok);
    RF_EXPECT_TRUE(session.EquipPack("gear_grass_pack").ok);
    RF_EXPECT_TRUE(session.AddItem("tool_stone_axe", 1).ok);
    RF_EXPECT_TRUE(session.UseToolDurability(0, 15).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 9).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 20).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_vine", 6).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_seed_pack", 2).ok);

    WorldPosition campPos{ 12.0f, -190.0f, 0.0f };
    session.SetPlayerPosition(campPos);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_lean_to", campPos, 6, -95, 0, "lean1").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_farm_plot", campPos, 6, -96, 0, "farm1").ok);
    RF_EXPECT_TRUE(session.PlantCrop("farm1", 0, "crop_fiber").ok);
    RF_EXPECT_TRUE(session.ClimbWatchtower().ok);
    RF_EXPECT_TRUE(session.DiscoverArchive("ARC_RV_01").ok);
    RF_EXPECT_TRUE(session.AddMapMarker("Main Shelter", campPos).ok);
    session.SetWeather(WeatherType::Rain);
    session.Tick(120.0f);

    // Move back inside Lean-To and rest & save checkpoint
    session.SetPlayerPosition(campPos);
    std::string savedJson;
    RF_EXPECT_TRUE(session.RestAndSaveCheckpoint(&savedJson).ok);
    RF_EXPECT_FALSE(savedJson.empty());
    RF_EXPECT_TRUE(session.HasCheckpoint());

    SurvivalSession restored(reg);
    std::string err;
    RF_EXPECT_TRUE(CheckpointCodec::DeserializeCheckpoint(savedJson, reg, restored, &err));
    RF_EXPECT_EQ(restored.GetAwakener().slotCount, 20);
    RF_EXPECT_EQ(restored.GetItemCount("mat_stone"), 5);
    RF_EXPECT_EQ(static_cast<int>(restored.GetWeather()), static_cast<int>(WeatherType::Rain));
    RF_EXPECT_TRUE(restored.HasMilestone("M06_WATCHTOWER"));
    RF_EXPECT_TRUE(restored.HasClimbedWatchtower());
    RF_EXPECT_EQ(static_cast<int>(restored.GetDiscoveredArchives().size()), 1);
    RF_EXPECT_EQ(static_cast<int>(restored.GetCartography().markers.size()), 1);
    RF_EXPECT_EQ(static_cast<int>(restored.GetStructures().size()), 2);

    // 2. Standard-mode death rolls back to checkpoint snapshot
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 5).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_stone"), 10);
    session.SetPlayerPosition({ 150.0f, 50.0f, 20.0f });
    RF_EXPECT_TRUE(session.ApplyFallDamage(25.0f).ok);
    RF_EXPECT_FALSE(session.IsGameOver());
    RF_EXPECT_TRUE(session.GetAwakener().vitals.health > 0.0f);
    RF_EXPECT_EQ(session.GetItemCount("mat_stone"), 5);
    RF_EXPECT_NEAR(session.GetAwakener().position.x, campPos.x, 0.1f);

    // 3. Permadeath mode locks game on fatal injury & disallows resting afterward
    SurvivalSession pd(reg);
    RF_EXPECT_TRUE(pd.WakeFromCryoVault(true).ok);
    RF_EXPECT_TRUE(pd.IsPermadeath());
    RF_EXPECT_TRUE(pd.ApplyFallDamage(25.0f).ok);
    RF_EXPECT_TRUE(pd.IsGameOver());
    RF_EXPECT_NEAR(pd.GetAwakener().vitals.health, 0.0f, 0.01f);
    RF_EXPECT_FALSE(pd.RestAndSaveCheckpoint().ok);

    // Locked Permadeath save cannot be reopened via CheckpointCodec
    const std::string lockedPd = CheckpointCodec::SerializeCheckpoint(pd);
    SurvivalSession reopened(reg);
    RF_EXPECT_FALSE(CheckpointCodec::DeserializeCheckpoint(lockedPd, reg, reopened, &err));
}

RF_TEST(Ticket08_ReviewP0FixesFishTrapClayKilnAndNightWatch) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);

    // 1. fac_clay_kiln -> tool_clay_pot -> stew_ginger_meat
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 20).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_clay", 14).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 4).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_raw_meat", 2).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_ginger", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("food_clean_water", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("proc_charcoal", 4).ok);
    RF_EXPECT_TRUE(session.PlaceStructure("fac_clay_kiln", { 2.0f, -200.0f, 0.0f }, 1, -100, 0, "ckiln").ok);
    RF_EXPECT_TRUE(session.PlaceStructure("fac_stone_hearth", { 3.0f, -200.0f, 0.0f }, 2, -100, 0, "hearth1").ok);
    RF_EXPECT_TRUE(session.StartPassiveJob("ckiln", "rcp_clay_pot").ok);
    session.Tick(1500.0f);
    RF_EXPECT_TRUE(session.CollectPassiveOutputs("ckiln").ok);
    RF_EXPECT_TRUE(session.RefuelFire("hearth1", 16.0f).ok);
    RF_EXPECT_TRUE(session.CraftRecipe("rcp_stew_ginger").ok);
    RF_EXPECT_EQ(session.GetItemCount("stew_ginger_meat"), 1);

    // 2. Fish trap passive capture over 0.5 game days (1440s)
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_vine", 6).ok);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_fish_trap", { 0.0f, 0.0f, 0.0f }, 0, 0, 0, "trap1").ok);
    session.Tick(1500.0f);
    RF_EXPECT_TRUE(session.CollectPassiveOutputs("trap1").ok);
    RF_EXPECT_TRUE(session.GetItemCount("mat_raw_meat") >= 2);

    // 3. Dismantle refuses safely without losing structure when all 12 slots are full of tools
    SurvivalSession fullBagSession(reg);
    RF_EXPECT_TRUE(fullBagSession.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(fullBagSession.AddItem("mat_stone", 5).ok);
    RF_EXPECT_TRUE(fullBagSession.AddItem("mat_stick", 6).ok);
    RF_EXPECT_TRUE(fullBagSession.PlaceStructure("bp_campfire", { 0.0f, -200.0f, 0.0f }, 0, -100, 0, "fullcamp").ok);
    for (int i = 0; i < 12; ++i) {
        RF_EXPECT_TRUE(fullBagSession.AddItem("tool_stone_axe", 1).ok);
    }
    RF_EXPECT_FALSE(fullBagSession.DismantleStructure("fullcamp").ok);
    RF_EXPECT_EQ(static_cast<int>(fullBagSession.GetStructures().size()), 1);

    // 4. Wolf torch repel unlocks F04_NIGHT_WATCH
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_wolf", { 6.0f, -195.0f, 0.0f }, "nw_wolf").ok);
    session.SetHoldingLitTorch(true);
    RF_EXPECT_TRUE(session.RepelWolvesWithTorch().ok);
    RF_EXPECT_TRUE(session.HasMilestone("F04_NIGHT_WATCH"));
}

RF_TEST(Ticket09_Milestone1CoreMechanicsAndRoundTrip) {
    DataRegistry reg = LoadSliceRegistry();
    SurvivalSession session(reg);
    RF_EXPECT_TRUE(session.WakeFromCryoVault(false).ok);
    RF_EXPECT_TRUE(session.AddItem("tool_stone_axe", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("wpn_simple_bow", 1).ok);
    RF_EXPECT_TRUE(session.AddItem("ammo_bone_arrow", 4).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stone", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_stick", 10).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_log", 4).ok);
    RF_EXPECT_TRUE(session.AddItem("mat_vine", 8).ok);

    // 1A: Multi-hit tree felling
    RF_EXPECT_TRUE(session.HitWorldNode("node_camp_pine", 1, true).ok);
    RF_EXPECT_EQ(session.GetStats().treesFelled, 0);
    for (int i = 0; i < 3; ++i) {
        RF_EXPECT_TRUE(session.HitWorldNode("node_camp_pine", 1, true).ok);
    }
    RF_EXPECT_EQ(session.GetStats().treesFelled, 1);
    RF_EXPECT_TRUE(session.GetItemCount("mat_log") >= 8);

    // 2B: Deferred skinning, blood trail, herd flee
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_deer", { 50.0f, -150.0f, 0.0f }, "d_lead").ok);
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_deer", { 56.0f, -150.0f, 0.0f }, "d_mate").ok);
    session.SetPlayerPosition({ 38.0f, -150.0f, 0.0f });
    RF_EXPECT_TRUE(session.AttackWildlife("d_lead", "wpn_simple_bow", 12.0f, true).ok);
    session.Tick(3.0f);
    for (const auto& w : session.GetWildlife()) {
        if (w.entityId == "d_lead") {
            RF_EXPECT_TRUE(w.wounded && w.bloodTrailActive);
            RF_EXPECT_TRUE(w.bloodTrailPoints.size() >= 2);
        }
        if (w.entityId == "d_mate") {
            RF_EXPECT_TRUE(w.fleeing);
        }
    }
    RF_EXPECT_TRUE(session.AttackWildlife("d_lead", "wpn_simple_bow", 25.0f, true).ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_raw_meat"), 0);
    RF_EXPECT_TRUE(session.SkinWildlifeCarcass("d_lead").ok);
    RF_EXPECT_EQ(session.GetItemCount("mat_raw_meat"), 4);

    // 2A: Wildlife attack block mitigation
    RF_EXPECT_TRUE(session.SpawnWildlife("wild_wolf", { 39.0f, -150.0f, 0.0f }, "w_blk").ok);
    float hpBefore = session.GetAwakener().vitals.health;
    RF_EXPECT_TRUE(session.ApplyWildlifeAttack("w_blk", true).ok);
    RF_EXPECT_FALSE(session.HasAffliction(AfflictionType::Bleeding));
    RF_EXPECT_NEAR(hpBefore - session.GetAwakener().vitals.health, 4.5f, 0.01f);

    // 3A: Campfire roast rack cook -> burnt
    RF_EXPECT_TRUE(session.PlaceStructure("bp_campfire", { 1.0f, -200.0f, 0.0f }, 0, -100, 0, "roast_fire", 45.0f, false).ok);
    RF_EXPECT_TRUE(session.PlaceRawMeatOnFire("roast_fire").ok);
    session.Tick(19.0f);
    RF_EXPECT_TRUE(session.TakeMeatFromFire("roast_fire").ok);
    RF_EXPECT_EQ(session.GetItemCount("food_cooked_meat"), 1);

    RF_EXPECT_TRUE(session.PlaceRawMeatOnFire("roast_fire").ok);
    session.Tick(50.0f);
    RF_EXPECT_TRUE(session.TakeMeatFromFire("roast_fire").ok);
    RF_EXPECT_TRUE(session.GetItemCount("proc_charcoal") >= 1);

    // 3C: Step-by-step ghost construction & Watchtower signal
    WorldPosition ghostPos{ 1.0f, -200.0f, 0.0f };
    session.SetPlayerPosition(ghostPos);
    RF_EXPECT_TRUE(session.PlaceStructure("bp_lean_to", ghostPos, 0, -100, 0, "ghost_lean", 90.0f, true).ok);
    RF_EXPECT_FALSE(session.IsPlayerInShelter());
    for (int step = 0; step < 12; ++step) {
        RF_EXPECT_TRUE(session.ContributeStructureMaterial("ghost_lean").ok);
    }
    RF_EXPECT_TRUE(session.IsPlayerInShelter());
    RF_EXPECT_TRUE(session.ClimbWatchtower().ok);
    RF_EXPECT_TRUE(session.RestoreWatchtowerSignal().ok);
    RF_EXPECT_TRUE(session.IsWatchtowerSignalRestored());

    // Round-trip serialization of new fields
    std::string json;
    RF_EXPECT_TRUE(session.RestAndSaveCheckpoint(&json).ok);
    SurvivalSession copy(reg);
    std::string err;
    RF_EXPECT_TRUE(CheckpointCodec::DeserializeCheckpoint(json, reg, copy, &err));
    RF_EXPECT_TRUE(copy.IsWatchtowerSignalRestored());
    RF_EXPECT_EQ(copy.GetStats().treesFelled, 1);
    bool foundYawFire = false;
    for (const auto& s : copy.GetStructures()) {
        if (s.placedId == "roast_fire") {
            RF_EXPECT_NEAR(s.facingYawDeg, 45.0f, 0.01f);
            foundYawFire = true;
        }
    }
    RF_EXPECT_TRUE(foundYawFire);
}

RF_RUN_ALL_TESTS()
