#include "ReclaimedFrontier/SurvivalSession.h"

#include <algorithm>
#include <cmath>

namespace ReclaimedFrontier {

SurvivalSession::SurvivalSession(DataRegistry registry)
    : registry_(std::move(registry)) {}

ActionResult SurvivalSession::WakeFromCryoVault(bool permadeath) {
    permadeath_ = permadeath;
    gameOver_ = false;
    gameTimeSeconds_ = 0.0;
    weather_ = WeatherType::Clear;
    elevationMeters_ = 60.0f;
    bridgeCrossed_ = false;
    watchtowerClimbed_ = false;
    pendingAttractionRaid_ = false;
    attractionRaidCount_ = 0;
    lastAttractionRaidGameSec_ = -1e9;
    nextIdCounter_ = 1;
    lastCheckpointJson_.clear();

    structures_.clear();
    wildlife_.clear();
    resourceNodes_.clear();
    relics_.clear();
    passiveJobs_.clear();
    unlockedMilestones_.clear();
    discoveredArchives_.clear();
    events_.clear();

    awakener_ = AwakenerState{};
    awakener_.position = { 0.0f, -200.0f, 0.0f };
    awakener_.slotCount = registry_.tuning.baseInventorySlots;
    awakener_.slots.assign(static_cast<size_t>(awakener_.slotCount), InventorySlot{});
    awakener_.sledSlots.assign(static_cast<size_t>(registry_.tuning.woodSledSlots), InventorySlot{});
    awakener_.vitals = VitalState{};
    awakener_.vitals.maxStamina = 100.0f * (1.0f + registry_.tuning.wellFedMaxStaminaBonus);
    awakener_.vitals.stamina = awakener_.vitals.maxStamina;
    awakener_.vitals.staminaRegenMultiplier = 1.0f + registry_.tuning.wellFedStaminaRegenBonus;
    awakener_.vitals.wellFedActive = true;

    cartography_ = CartographyState{};
    cartography_.revealedTiles.assign(
        static_cast<size_t>(cartography_.gridWidth * cartography_.gridHeight), false);

    // Seed initial River Valley relic & resource nodes
    relics_.push_back({ "relic_bridge_tarp", "relic_waterproof_tarp", { 0.0f, 180.0f, 0.0f }, false, true });

    RevealCartographyAround(awakener_.position, 2);
    UnlockMilestone("M01_WAKE");
    EmitEvent("WokeFromCryoVault", "Cryo-Vault 14 hatch opened on South Bank");

    return { true, "Awakened" };
}

void SurvivalSession::Tick(float) {}
void SurvivalSession::SetWeather(WeatherType weather) { weather_ = weather; }
void SurvivalSession::SetElevationMeters(float meters) { elevationMeters_ = meters; }
void SurvivalSession::SetPlayerPosition(WorldPosition pos) { awakener_.position = pos; }
void SurvivalSession::SetCrouching(bool crouching) { awakener_.crouching = crouching; }
void SurvivalSession::SetHoldingLitTorch(bool lit) { awakener_.holdingLitTorch = lit; }
ActionResult SurvivalSession::GatherResource(const std::string&, int, bool) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::GatherWorldNode(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::AddItem(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::ConsumeItem(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::DrinkRawWater() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::ApplyFallDamage(float) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::InflictBleeding(float) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::TriggerDeath() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::EquipPack(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::UnlockWoodSled() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::StoreInSled(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RetrieveFromSled(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::CraftRecipe(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::QuickRepairItem(int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::UseToolDurability(int, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::StartPassiveJob(const std::string&, const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::CollectPassiveOutputs(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::PlaceStructure(const std::string&, WorldPosition, int, int, int, const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::DismantleStructure(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::ToggleDoor(const std::string&, bool) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RefuelFire(const std::string&, float) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RepairStructure(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::StoreRawMeatInRack(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::PlantCrop(const std::string&, int, const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::HarvestCrop(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::SpawnWildlife(const std::string&, WorldPosition, const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::AttackWildlife(const std::string&, const std::string&, float) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RepelWolvesWithTorch() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::ClimbWatchtower() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::CrossCollapsedBridge() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::CollectRelic(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::DiscoverArchive(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::AddMapMarker(const std::string&, WorldPosition) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RemoveMapMarker(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RestAndSaveCheckpoint(std::string*) { return {false, "Not implemented"}; }

bool SurvivalSession::IsNight() const { return false; }
float SurvivalSession::GetAmbientTempC() const { return 18.0f; }
bool SurvivalSession::IsPlayerInShelter() const { return false; }
int SurvivalSession::GetCurrentShelterComfort() const { return 0; }
bool SurvivalSession::IsPositionInSanctuary(WorldPosition) const { return false; }
float SurvivalSession::GetCampAttractionScore() const { return 0.0f; }
int SurvivalSession::GetItemCount(const std::string&) const { return 0; }

bool SurvivalSession::HasAffliction(AfflictionType type) const {
    return std::find(awakener_.afflictions.begin(), awakener_.afflictions.end(), type)
        != awakener_.afflictions.end();
}

bool SurvivalSession::HasMilestone(const std::string& id) const {
    return std::find(unlockedMilestones_.begin(), unlockedMilestones_.end(), id)
        != unlockedMilestones_.end();
}

void SurvivalSession::UnlockMilestone(const std::string& id) {
    if (!HasMilestone(id)) {
        unlockedMilestones_.push_back(id);
        EmitEvent("MilestoneUnlocked", id);
    }
}

void SurvivalSession::EmitEvent(const std::string& code, const std::string& detail) {
    events_.push_back({ gameTimeSeconds_, code, detail });
}

void SurvivalSession::RevealCartographyAround(WorldPosition pos, int tileRadius) {
    if (cartography_.gridWidth <= 0 || cartography_.gridHeight <= 0) return;
    const float half = cartography_.worldExtentMeters * 0.5f;
    const float cellW = cartography_.worldExtentMeters / static_cast<float>(cartography_.gridWidth);
    const float cellH = cartography_.worldExtentMeters / static_cast<float>(cartography_.gridHeight);
    int cx = static_cast<int>(std::floor((pos.x + half) / cellW));
    int cy = static_cast<int>(std::floor((pos.y + half) / cellH));
    for (int dy = -tileRadius; dy <= tileRadius; ++dy) {
        for (int dx = -tileRadius; dx <= tileRadius; ++dx) {
            int tx = cx + dx;
            int ty = cy + dy;
            if (tx >= 0 && tx < cartography_.gridWidth && ty >= 0 && ty < cartography_.gridHeight) {
                if (dx * dx + dy * dy <= tileRadius * tileRadius + 1) {
                    cartography_.revealedTiles[static_cast<size_t>(ty * cartography_.gridWidth + tx)] = true;
                }
            }
        }
    }
}

bool SurvivalSession::HasLitFireNearPlayer(float) const { return false; }
bool SurvivalSession::HasStationAvailable(CraftingStation) const { return false; }
void SurvivalSession::AddAffliction(AfflictionType) {}
void SurvivalSession::RemoveAffliction(AfflictionType) {}
void SurvivalSession::UpdateVitalsAndWeather(float) {}
void SurvivalSession::UpdatePassiveJobs(float) {}
void SurvivalSession::UpdateItemSpoilage(float) {}
void SurvivalSession::UpdateCrops(float) {}
void SurvivalSession::UpdateRegrowthAndWildlife(float) {}
int SurvivalSession::EvaluateShelterComfort(bool*) const { return 0; }
bool SurvivalSession::CheckLoadBearing(const StructureDef&, int, int, int) const { return false; }

} // namespace ReclaimedFrontier
