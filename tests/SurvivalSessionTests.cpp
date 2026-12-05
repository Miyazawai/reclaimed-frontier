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

RF_RUN_ALL_TESTS()
