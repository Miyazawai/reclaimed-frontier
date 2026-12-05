#include "ReclaimedFrontier/SurvivalSession.h"

#include <algorithm>
#include <cmath>

namespace ReclaimedFrontier {

namespace {

float Distance2D(WorldPosition a, WorldPosition b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

bool TryAddStackToSlots(
    std::vector<InventorySlot>& slots,
    const ItemDef& def,
    int count,
    int durabilityOverride = -1) {
    if (count <= 0) return true;
    int remaining = count;

    if (def.maxStack > 1) {
        for (auto& s : slots) {
            if (s.occupied && s.stack.itemId == def.id && s.stack.count < def.maxStack) {
                int add = std::min(remaining, def.maxStack - s.stack.count);
                s.stack.count += add;
                remaining -= add;
                if (remaining == 0) return true;
            }
        }
    }

    int freeSlotsNeeded = (remaining + def.maxStack - 1) / std::max(1, def.maxStack);
    int freeSlots = 0;
    for (const auto& s : slots) {
        if (!s.occupied) ++freeSlots;
    }
    if (freeSlots < freeSlotsNeeded) {
        // Rollback check: only partial merge might have occurred if we weren't careful;
        // check total capacity first in AddItem before mutating!
        return false;
    }

    for (auto& s : slots) {
        if (!s.occupied) {
            int add = std::min(remaining, std::max(1, def.maxStack));
            s.occupied = true;
            s.stack.itemId = def.id;
            s.stack.count = add;
            s.stack.durability = (durabilityOverride >= 0) ? durabilityOverride : def.maxDurability;
            s.stack.damaged = false;
            s.stack.ageSec = 0.0f;
            remaining -= add;
            if (remaining == 0) return true;
        }
    }
    return remaining == 0;
}

bool HasCapacityFor(
    const std::vector<InventorySlot>& slots,
    const ItemDef& def,
    int count) {
    if (count <= 0) return true;
    int cap = 0;
    for (const auto& s : slots) {
        if (!s.occupied) {
            cap += std::max(1, def.maxStack);
        } else if (def.maxStack > 1 && s.stack.itemId == def.id && s.stack.count < def.maxStack) {
            cap += (def.maxStack - s.stack.count);
        }
    }
    return cap >= count;
}

bool ConsumeFromSlots(std::vector<InventorySlot>& slots, const std::string& itemId, int count) {
    if (count <= 0) return true;
    int total = 0;
    for (const auto& s : slots) {
        if (s.occupied && s.stack.itemId == itemId) total += s.stack.count;
    }
    if (total < count) return false;

    int remaining = count;
    for (auto& s : slots) {
        if (s.occupied && s.stack.itemId == itemId) {
            int take = std::min(remaining, s.stack.count);
            s.stack.count -= take;
            remaining -= take;
            if (s.stack.count <= 0) {
                s = InventorySlot{};
            }
            if (remaining == 0) return true;
        }
    }
    return true;
}

} // namespace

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
    awakener_.vitals.ambientTempC = GetAmbientTempC();

    cartography_ = CartographyState{};
    cartography_.revealedTiles.assign(
        static_cast<size_t>(cartography_.gridWidth * cartography_.gridHeight), false);

    relics_.push_back({ "relic_bridge_tarp", "relic_waterproof_tarp", { 0.0f, 180.0f, 0.0f }, false, true });

    RevealCartographyAround(awakener_.position, 2);
    UnlockMilestone("M01_WAKE");
    EmitEvent("WokeFromCryoVault", "Cryo-Vault 14 hatch opened on South Bank");

    return { true, "Awakened" };
}

void SurvivalSession::Tick(float deltaSeconds) {
    if (gameOver_ || deltaSeconds <= 0.0f) return;

    // Step in manageable sub-chunks so 1-min soak / 15-sec dry / fire transitions stay accurate
    float remaining = deltaSeconds;
    while (remaining > 0.0f && !gameOver_) {
        float dt = std::min(remaining, 5.0f);
        gameTimeSeconds_ += static_cast<double>(dt);
        UpdateVitalsAndWeather(dt);
        UpdatePassiveJobs(dt);
        UpdateItemSpoilage(dt);
        UpdateCrops(dt);
        UpdateRegrowthAndWildlife(dt);
        remaining -= dt;
    }
}

void SurvivalSession::SetWeather(WeatherType weather) { weather_ = weather; }
void SurvivalSession::SetElevationMeters(float meters) { elevationMeters_ = meters; }
void SurvivalSession::SetPlayerPosition(WorldPosition pos) { awakener_.position = pos; }
void SurvivalSession::SetCrouching(bool crouching) { awakener_.crouching = crouching; }
void SurvivalSession::SetHoldingLitTorch(bool lit) { awakener_.holdingLitTorch = lit; }

ActionResult SurvivalSession::AddItem(const std::string& itemId, int count) {
    const ItemDef* def = registry_.FindItem(itemId);
    if (!def) return { false, "Unknown item: " + itemId };
    if (count <= 0) return { false, "Count must be positive" };
    if (!HasCapacityFor(awakener_.slots, *def, count)) {
        return { false, "Inventory slots full" };
    }
    TryAddStackToSlots(awakener_.slots, *def, count);
    return { true, "Added" };
}

ActionResult SurvivalSession::ConsumeItem(const std::string& itemId) {
    const ItemDef* def = registry_.FindItem(itemId);
    if (!def) return { false, "Unknown item" };
    if (!ConsumeFromSlots(awakener_.slots, itemId, 1)) {
        return { false, "Item not in inventory" };
    }

    if (itemId == "med_bandage") {
        RemoveAffliction(AfflictionType::Bleeding);
        RemoveAffliction(AfflictionType::Infection);
        awakener_.vitals.infectionProgressSec = 0.0f;
        EmitEvent("AppliedBandage", "Stopped bleeding and cleared mild infection");
        return { true, "Bandage applied" };
    }
    if (itemId == "med_splint") {
        RemoveAffliction(AfflictionType::Fracture);
        EmitEvent("AppliedSplint", "Fracture stabilized");
        return { true, "Splint applied" };
    }

    if (def->hungerGain > 0.0f) {
        awakener_.vitals.hunger = std::min(100.0f, awakener_.vitals.hunger + def->hungerGain);
    }
    if (def->thirstGain > 0.0f) {
        awakener_.vitals.thirst = std::min(100.0f, awakener_.vitals.thirst + def->thirstGain);
    }
    if (def->stewBuff != StewBuffType::None) {
        awakener_.activeStewBuff = def->stewBuff;
        awakener_.stewBuffRemainingSec = def->stewDurationSec;
    }

    if (itemId == "food_cooked_meat" &&
        awakener_.vitals.hunger >= registry_.tuning.wellFedThreshold * 100.0f &&
        awakener_.vitals.thirst >= registry_.tuning.wellFedThreshold * 100.0f) {
        UnlockMilestone("M05_FIRST_MEAL");
    }

    return { true, "Consumed" };
}

ActionResult SurvivalSession::DrinkRawWater() {
    awakener_.vitals.thirst = std::min(100.0f, awakener_.vitals.thirst + 25.0f);
    AddAffliction(AfflictionType::Infection);
    awakener_.vitals.infectionProgressSec = 0.0f;
    EmitEvent("DrankRawWater", "Contracted raw water infection");
    return { true, "Drank raw water" };
}

ActionResult SurvivalSession::ApplyFallDamage(float heightMeters) {
    if (heightMeters <= 2.0f) return { true, "Safe landing" };
    float dmg = (heightMeters - 2.0f) * 12.0f;
    awakener_.vitals.health = std::max(0.0f, awakener_.vitals.health - dmg);
    if (heightMeters >= 4.0f) {
        AddAffliction(AfflictionType::Fracture);
    }
    if (awakener_.vitals.health <= 0.0f) {
        return TriggerDeath();
    }
    return { true, "Fall damage applied" };
}

ActionResult SurvivalSession::InflictBleeding(float healthDamage) {
    awakener_.vitals.health = std::max(0.0f, awakener_.vitals.health - healthDamage);
    AddAffliction(AfflictionType::Bleeding);
    if (awakener_.vitals.health <= 0.0f) {
        return TriggerDeath();
    }
    return { true, "Bleeding inflicted" };
}

ActionResult SurvivalSession::TriggerDeath() {
    awakener_.vitals.health = 0.0f;
    if (permadeath_) {
        gameOver_ = true;
        EmitEvent("Permadeath", "Awakener perished in Permadeath mode");
        return { true, "Permadeath game over" };
    }
    EmitEvent("Died", "Awakener died");
    return { true, "Died" };
}

ActionResult SurvivalSession::PlaceStructure(
    const std::string& structureId,
    WorldPosition worldPos,
    int gridX,
    int gridY,
    int gridZ,
    const std::string& customId) {

    const StructureDef* def = registry_.FindStructure(structureId);
    if (!def) return { false, "Unknown structure: " + structureId };

    for (const auto& cost : def->costs) {
        if (GetItemCount(cost.itemId) < cost.count) {
            return { false, "Missing material: " + cost.itemId };
        }
    }
    for (const auto& cost : def->costs) {
        ConsumeFromSlots(awakener_.slots, cost.itemId, cost.count);
    }

    PlacedStructure ps;
    ps.placedId = customId.empty() ? ("str_" + std::to_string(nextIdCounter_++)) : customId;
    ps.structureId = structureId;
    ps.position = worldPos;
    ps.gridX = gridX;
    ps.gridY = gridY;
    ps.gridZ = gridZ;
    ps.maxDurability = 100.0f;
    ps.durability = 100.0f;
    if (def->kind == StructureKind::Campfire ||
        def->kind == StructureKind::Hearth ||
        def->kind == StructureKind::Fireplace) {
        ps.fuelRemainingSec = registry_.tuning.fireFullBurnMinutes * 60.0f;
    }
    if (def->kind == StructureKind::FarmPlot) {
        ps.farmSlots.resize(4);
    }

    structures_.push_back(std::move(ps));
    return { true, "Placed" };
}

ActionResult SurvivalSession::GatherResource(const std::string&, int, bool) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::GatherWorldNode(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::EquipPack(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::UnlockWoodSled() { return {false, "Not implemented"}; }
ActionResult SurvivalSession::StoreInSled(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RetrieveFromSled(const std::string&, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::CraftRecipe(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::QuickRepairItem(int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::UseToolDurability(int, int) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::StartPassiveJob(const std::string&, const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::CollectPassiveOutputs(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::DismantleStructure(const std::string&) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::ToggleDoor(const std::string&, bool) { return {false, "Not implemented"}; }
ActionResult SurvivalSession::RefuelFire(const std::string& placedId, float burnMinutes) {
    for (auto& s : structures_) {
        if (s.placedId == placedId) {
            s.fuelRemainingSec += burnMinutes * 60.0f;
            return { true, "Refueled" };
        }
    }
    return { false, "Structure not found" };
}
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

bool SurvivalSession::IsNight() const {
    const double dayLenSec = static_cast<double>(registry_.tuning.dayLengthRealMinutes) * 60.0;
    const double dayPhase = std::fmod(gameTimeSeconds_, dayLenSec) / dayLenSec;
    return dayPhase >= static_cast<double>(registry_.tuning.dayRatio);
}

float SurvivalSession::GetAmbientTempC() const {
    float base = 20.0f;
    // Elevation lapse rate (~0.015 C per meter above 60m)
    base -= std::max(0.0f, elevationMeters_ - 60.0f) * 0.015f;
    if (IsNight()) base -= 8.0f;
    if (weather_ == WeatherType::Rain) base -= 4.0f;
    if (weather_ == WeatherType::Fog) base -= 2.0f;
    if (weather_ == WeatherType::ColdSnap) base -= 14.0f;
    if (HasLitFireNearPlayer(8.0f)) base += 16.0f;
    if (awakener_.activeStewBuff == StewBuffType::ColdResist && awakener_.stewBuffRemainingSec > 0.0f) {
        base += 8.0f;
    }
    base += awakener_.vitals.wellRestedColdBonusC;
    return base;
}

bool SurvivalSession::IsPlayerInShelter() const {
    for (const auto& s : structures_) {
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (!def) continue;
        if (def->kind == StructureKind::LeanTo && Distance2D(s.position, awakener_.position) <= 4.0f) {
            return true;
        }
    }
    bool enclosed = false;
    EvaluateShelterComfort(&enclosed);
    return enclosed;
}

int SurvivalSession::GetCurrentShelterComfort() const { return 0; }
bool SurvivalSession::IsPositionInSanctuary(WorldPosition) const { return false; }
float SurvivalSession::GetCampAttractionScore() const { return 0.0f; }

int SurvivalSession::GetItemCount(const std::string& itemId) const {
    int sum = 0;
    for (const auto& s : awakener_.slots) {
        if (s.occupied && s.stack.itemId == itemId) {
            sum += s.stack.count;
        }
    }
    return sum;
}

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

bool SurvivalSession::HasLitFireNearPlayer(float radiusMeters) const {
    for (const auto& s : structures_) {
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (!def) continue;
        if ((def->kind == StructureKind::Campfire ||
             def->kind == StructureKind::Hearth ||
             def->kind == StructureKind::Fireplace) &&
            s.fuelRemainingSec > 0.0f &&
            Distance2D(s.position, awakener_.position) <= radiusMeters) {
            return true;
        }
    }
    return false;
}

bool SurvivalSession::HasStationAvailable(CraftingStation) const { return false; }

void SurvivalSession::AddAffliction(AfflictionType type) {
    if (!HasAffliction(type)) {
        awakener_.afflictions.push_back(type);
        EmitEvent("AfflictionAdded", std::to_string(static_cast<int>(type)));
    }
}

void SurvivalSession::RemoveAffliction(AfflictionType type) {
    auto it = std::remove(awakener_.afflictions.begin(), awakener_.afflictions.end(), type);
    if (it != awakener_.afflictions.end()) {
        awakener_.afflictions.erase(it, awakener_.afflictions.end());
        EmitEvent("AfflictionCleared", std::to_string(static_cast<int>(type)));
    }
}

void SurvivalSession::UpdateVitalsAndWeather(float dt) {
    // 1. Update fire burn times & rain extinguishing on unshielded campfires
    for (auto& s : structures_) {
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (!def) continue;
        if (def->kind == StructureKind::Campfire ||
            def->kind == StructureKind::Hearth ||
            def->kind == StructureKind::Fireplace) {
            if (s.fuelRemainingSec > 0.0f) {
                s.fuelRemainingSec = std::max(0.0f, s.fuelRemainingSec - dt);
                if (weather_ == WeatherType::Rain && def->kind == StructureKind::Campfire && !def->rainImmune) {
                    // Check if sheltered by nearby LeanTo or Roof
                    bool shielded = false;
                    for (const auto& other : structures_) {
                        const StructureDef* odef = registry_.FindStructure(other.structureId);
                        if (!odef) continue;
                        if ((odef->kind == StructureKind::LeanTo || odef->kind == StructureKind::Roof) &&
                            Distance2D(s.position, other.position) <= 4.0f) {
                            shielded = true;
                            break;
                        }
                    }
                    if (!shielded) {
                        s.fuelRemainingSec = std::max(0.0f, s.fuelRemainingSec - dt * 15.0f);
                    }
                }
            }
        }
    }

    // 2. Hunger & thirst drain (100 -> 0 over configured minutes)
    const float hungerDrainPerSec = 100.0f / (registry_.tuning.hungerFullToWarnMinutes * 60.0f);
    const float thirstDrainPerSec = 100.0f / (registry_.tuning.thirstFullToWarnMinutes * 60.0f);
    awakener_.vitals.hunger = std::max(0.0f, awakener_.vitals.hunger - hungerDrainPerSec * dt);
    awakener_.vitals.thirst = std::max(0.0f, awakener_.vitals.thirst - thirstDrainPerSec * dt);

    // 3. Timed buffs countdown
    if (awakener_.stewBuffRemainingSec > 0.0f) {
        awakener_.stewBuffRemainingSec = std::max(0.0f, awakener_.stewBuffRemainingSec - dt);
        if (awakener_.stewBuffRemainingSec == 0.0f) {
            awakener_.activeStewBuff = StewBuffType::None;
        }
    }
    if (awakener_.vitals.wellRestedRemainingSec > 0.0f) {
        awakener_.vitals.wellRestedRemainingSec = std::max(0.0f, awakener_.vitals.wellRestedRemainingSec - dt);
        if (awakener_.vitals.wellRestedRemainingSec == 0.0f) {
            awakener_.vitals.wellRestedComfortLevel = 0;
            awakener_.vitals.wellRestedColdBonusC = 0.0f;
        }
    }

    // 4. Well-Fed & Well-Rested stamina modifiers
    const float thresholdPct = registry_.tuning.wellFedThreshold * 100.0f;
    awakener_.vitals.wellFedActive =
        (awakener_.vitals.hunger >= thresholdPct && awakener_.vitals.thirst >= thresholdPct);
    const float wellFedCapMult = awakener_.vitals.wellFedActive ? (1.0f + registry_.tuning.wellFedMaxStaminaBonus) : 1.0f;
    const float wellFedRegenMult = awakener_.vitals.wellFedActive ? (1.0f + registry_.tuning.wellFedStaminaRegenBonus) : 1.0f;
    float restedRegenAdd = 0.0f;
    float restedCostMult = 1.0f;
    if (awakener_.vitals.wellRestedRemainingSec > 0.0f) {
        switch (awakener_.vitals.wellRestedComfortLevel) {
            case 1: restedRegenAdd = 0.10f; break;
            case 2: restedRegenAdd = 0.15f; break;
            case 3: restedRegenAdd = 0.20f; restedCostMult = 0.85f; break;
            case 4: restedRegenAdd = 0.25f; restedCostMult = 0.75f; break;
            default: break;
        }
    }
    awakener_.vitals.maxStamina = 100.0f * wellFedCapMult;
    awakener_.vitals.staminaRegenMultiplier = wellFedRegenMult + restedRegenAdd;
    awakener_.vitals.staminaCostMultiplier = restedCostMult;
    awakener_.vitals.stamina = std::min(
        awakener_.vitals.maxStamina,
        awakener_.vitals.stamina + 10.0f * awakener_.vitals.staminaRegenMultiplier * dt);

    // 5. Rain soaking (60s outdoors) & Fire drying (15s)
    const bool inShelter = IsPlayerInShelter();
    const bool litFire = HasLitFireNearPlayer(8.0f);
    if (weather_ == WeatherType::Rain && !inShelter) {
        awakener_.vitals.dryProgressSec = 0.0f;
        awakener_.vitals.wetProgressSec += dt;
        if (awakener_.vitals.wetProgressSec >= registry_.tuning.rainSoakMinutes * 60.0f) {
            AddAffliction(AfflictionType::Wet);
        }
    } else if (litFire && HasAffliction(AfflictionType::Wet)) {
        awakener_.vitals.dryProgressSec += dt;
        if (awakener_.vitals.dryProgressSec >= registry_.tuning.fireDrySeconds) {
            awakener_.vitals.wetProgressSec = 0.0f;
            awakener_.vitals.dryProgressSec = 0.0f;
            RemoveAffliction(AfflictionType::Wet);
            UnlockMilestone("M03_FIRST_RAIN");
        }
    } else if (inShelter && HasAffliction(AfflictionType::Wet)) {
        awakener_.vitals.dryProgressSec += dt * 0.25f;
        if (awakener_.vitals.dryProgressSec >= registry_.tuning.fireDrySeconds) {
            awakener_.vitals.wetProgressSec = 0.0f;
            awakener_.vitals.dryProgressSec = 0.0f;
            RemoveAffliction(AfflictionType::Wet);
            UnlockMilestone("M03_FIRST_RAIN");
        }
    }

    // 6. Ambient temperature & Hypothermia (10m wet+cold -> Hypothermia)
    awakener_.vitals.ambientTempC = GetAmbientTempC();
    const bool coldExposure = awakener_.vitals.ambientTempC < 10.0f && !litFire;
    const bool hasColdStew =
        awakener_.activeStewBuff == StewBuffType::ColdResist && awakener_.stewBuffRemainingSec > 0.0f;

    if (HasAffliction(AfflictionType::Wet) && coldExposure && !hasColdStew) {
        awakener_.vitals.hypothermiaProgressSec += dt;
        if (awakener_.vitals.hypothermiaProgressSec >= registry_.tuning.wetColdHypothermiaMinutes * 60.0f) {
            AddAffliction(AfflictionType::Hypothermia);
        }
    } else if (litFire || hasColdStew || awakener_.vitals.ambientTempC >= 16.0f) {
        float clearRate = hasColdStew ? 80.0f : (litFire ? 60.0f : 15.0f);
        awakener_.vitals.hypothermiaProgressSec = std::max(0.0f, awakener_.vitals.hypothermiaProgressSec - dt * clearRate);
        if (awakener_.vitals.hypothermiaProgressSec <= 0.0f) {
            RemoveAffliction(AfflictionType::Hypothermia);
        }
    }

    // 7. CureAccelerate stew (herb tea clears mild infection in ~15s)
    if (HasAffliction(AfflictionType::Infection) &&
        awakener_.activeStewBuff == StewBuffType::CureAccelerate &&
        awakener_.stewBuffRemainingSec > 0.0f) {
        awakener_.vitals.infectionProgressSec += dt;
        if (awakener_.vitals.infectionProgressSec >= 15.0f) {
            awakener_.vitals.infectionProgressSec = 0.0f;
            RemoveAffliction(AfflictionType::Infection);
        }
    }

    // 8. Health drain from severe afflictions / starvation
    float hpDrain = 0.0f;
    if (HasAffliction(AfflictionType::Hypothermia)) hpDrain += 0.05f;
    if (HasAffliction(AfflictionType::Bleeding)) hpDrain += 0.25f;
    if (awakener_.vitals.hunger <= 0.0f || awakener_.vitals.thirst <= 0.0f) hpDrain += 0.15f;
    if (hpDrain > 0.0f) {
        awakener_.vitals.health = std::max(0.0f, awakener_.vitals.health - hpDrain * dt);
        if (awakener_.vitals.health <= 0.0f) {
            TriggerDeath();
        }
    }
}

void SurvivalSession::UpdatePassiveJobs(float) {}
void SurvivalSession::UpdateItemSpoilage(float) {}
void SurvivalSession::UpdateCrops(float) {}
void SurvivalSession::UpdateRegrowthAndWildlife(float) {}
int SurvivalSession::EvaluateShelterComfort(bool* outEnclosed) const {
    if (outEnclosed) *outEnclosed = false;
    return 0;
}
bool SurvivalSession::CheckLoadBearing(const StructureDef&, int, int, int) const { return false; }

} // namespace ReclaimedFrontier
