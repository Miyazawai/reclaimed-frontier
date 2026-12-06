#include "ReclaimedFrontier/SurvivalSession.h"
#include "ReclaimedFrontier/CheckpointCodec.h"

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

    int freeSlotsNeeded = (remaining + std::max(1, def.maxStack) - 1) / std::max(1, def.maxStack);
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

bool TransferStackToSlots(std::vector<InventorySlot>& dst, const ItemDef& def, const ItemStack& srcStack, int moveCount) {
    if (moveCount <= 0) return true;
    if (def.maxStack > 1) {
        return TryAddStackToSlots(dst, def, moveCount, srcStack.durability);
    }
    for (auto& s : dst) {
        if (!s.occupied) {
            s.occupied = true;
            s.stack = srcStack;
            s.stack.count = moveCount;
            return true;
        }
    }
    return false;
}

bool MoveItemsPreservingMeta(std::vector<InventorySlot>& src, std::vector<InventorySlot>& dst, const ItemDef& def, int count) {
    int remaining = count;
    for (auto& s : src) {
        if (!s.occupied || s.stack.itemId != def.id) continue;
        int take = std::min(remaining, s.stack.count);
        if (!TransferStackToSlots(dst, def, s.stack, take)) return false;
        s.stack.count -= take;
        remaining -= take;
        if (s.stack.count <= 0) s = InventorySlot{};
        if (remaining == 0) return true;
    }
    return remaining == 0;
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
    signalRestored_ = false;
    pendingAttractionRaid_ = false;
    attractionRaidCount_ = 0;
    lastAttractionRaidGameSec_ = -1e9;
    nextIdCounter_ = 1;
    stats_ = SessionStats{};
    ++stateEpoch_;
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

    resourceNodes_.push_back({ "node_south_stick", "mat_stick", 3, { 5.0f, -200.0f, 0.0f }, false, 0.0, 1, 1 });
    resourceNodes_.push_back({ "node_camp_pine", "mat_log", 4, { 10.0f, -200.0f, 0.0f }, false, 0.0, 4, 4 });
    resourceNodes_.push_back({ "node_wild_berry", "mat_berry", 3, { 100.0f, -200.0f, 0.0f }, false, 0.0, 1, 1 });
    resourceNodes_.push_back({ "node_wild_herb", "mat_herb", 3, { -85.0f, -150.0f, 0.0f }, false, 0.0, 1, 1 });
    resourceNodes_.push_back({ "node_wild_ore", "mat_iron_ore", 3, { 120.0f, 220.0f, 20.0f }, false, 0.0, 4, 4 });
    resourceNodes_.push_back({ "node_south_fir_1", "mat_log", 4, { -12.0f, -188.0f, 0.0f }, false, 0.0, 4, 4 });
    resourceNodes_.push_back({ "node_south_fir_2", "mat_log", 4, { 16.0f, -186.0f, 0.0f }, false, 0.0, 4, 4 });
    resourceNodes_.push_back({ "node_south_boulder", "mat_stone", 4, { -18.0f, -208.0f, 0.0f }, false, 0.0, 3, 3 });
    resourceNodes_.push_back({ "node_creek_pine", "mat_log", 4, { -32.0f, -45.0f, 0.0f }, false, 0.0, 4, 4 });

    RevealCartographyAround(awakener_.position, 2);
    UnlockMilestone("M01_WAKE");
    EmitEvent("WokeFromCryoVault", "Cryo-Vault 14 hatch opened on South Bank");

    return { true, "Awakened" };
}

void SurvivalSession::Tick(float deltaSeconds) {
    if (gameOver_ || deltaSeconds <= 0.0f) return;

    // Step in manageable sub-chunks so 1-min soak / 15-sec dry / fire transitions stay accurate
    const int startEpoch = stateEpoch_;
    const bool hadCheckpoint = !lastCheckpointJson_.empty();
    float remaining = deltaSeconds;
    while (remaining > 0.0f && !gameOver_ && !(hadCheckpoint && stateEpoch_ != startEpoch)) {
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
void SurvivalSession::SetPlayerPosition(WorldPosition pos) {
    awakener_.position = pos;
    RevealCartographyAround(pos, 1);
}
void SurvivalSession::SetCrouching(bool crouching) { awakener_.crouching = crouching; }
void SurvivalSession::SetHoldingLitTorch(bool lit) { awakener_.holdingLitTorch = lit; }

bool SurvivalSession::ConsumeStamina(float amount) {
    if (amount <= 0.0f) return true;
    const float adjusted = amount * awakener_.vitals.staminaCostMultiplier;
    if (awakener_.vitals.stamina < adjusted) {
        return false;
    }
    awakener_.vitals.stamina = std::max(0.0f, awakener_.vitals.stamina - adjusted);
    return true;
}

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
    ++stats_.deathCount;
    if (permadeath_) {
        gameOver_ = true;
        EmitEvent("Permadeath", "Awakener perished in Permadeath mode");
        return { true, "Permadeath game over" };
    }
    if (!lastCheckpointJson_.empty()) {
        const std::string snap = lastCheckpointJson_;
        std::string err;
        if (CheckpointCodec::DeserializeCheckpoint(snap, registry_, *this, &err)) {
            ++stateEpoch_;
            EmitEvent("RolledBackToCheckpoint", "Rolled back to last shelter checkpoint");
            return { true, "Rolled back to last shelter checkpoint" };
        }
    }
    ++stateEpoch_;
    awakener_.position = { 0.0f, -200.0f, 0.0f };
    awakener_.vitals.health = 70.0f;
    awakener_.vitals.hunger = std::max(awakener_.vitals.hunger, 70.0f);
    awakener_.vitals.thirst = std::max(awakener_.vitals.thirst, 70.0f);
    awakener_.afflictions.clear();
    EmitEvent("RespawnedAtVault", "Respawned at Cryo-Vault 14 without checkpoint");
    return { true, "Respawned" };
}

ActionResult SurvivalSession::PlaceStructure(
    const std::string& structureId,
    WorldPosition worldPos,
    int gridX,
    int gridY,
    int gridZ,
    const std::string& customId,
    float facingYawDeg,
    bool startAsBlueprintGhost) {

    const StructureDef* def = registry_.FindStructure(structureId);
    if (!def) return { false, "Unknown structure: " + structureId };

    if (!CheckLoadBearing(*def, gridX, gridY, gridZ)) {
        return { false, "Insufficient structural support" };
    }

    int totalSteps = 0;
    for (const auto& cost : def->costs) {
        totalSteps += std::max(0, cost.count);
        if (!startAsBlueprintGhost && GetItemCount(cost.itemId) < cost.count) {
            return { false, "Missing material: " + cost.itemId };
        }
    }
    if (!startAsBlueprintGhost) {
        for (const auto& cost : def->costs) {
            ConsumeFromSlots(awakener_.slots, cost.itemId, cost.count);
        }
    }

    PlacedStructure ps;
    ps.placedId = customId.empty() ? ("str_" + std::to_string(nextIdCounter_++)) : customId;
    ps.structureId = structureId;
    ps.position = worldPos;
    ps.gridX = gridX;
    ps.gridY = gridY;
    ps.gridZ = gridZ;
    ps.facingYawDeg = facingYawDeg;
    ps.maxDurability = 100.0f;
    ps.durability = 100.0f;
    ps.underConstruction = startAsBlueprintGhost && (totalSteps > 0);
    ps.buildStepsTotal = std::max(1, totalSteps);
    ps.buildStepsCompleted = ps.underConstruction ? 0 : ps.buildStepsTotal;

    if (def->kind == StructureKind::Campfire ||
        def->kind == StructureKind::Hearth ||
        def->kind == StructureKind::Fireplace) {
        if (!ps.underConstruction) {
            ps.fuelRemainingSec = registry_.tuning.fireFullBurnMinutes * 60.0f;
        }
        if (def->kind == StructureKind::Campfire) {
            ps.cookSlots.resize(2);
        }
    }
    if (def->kind == StructureKind::FarmPlot) {
        ps.farmSlots.resize(4);
    }

    structures_.push_back(std::move(ps));
    if (!startAsBlueprintGhost) {
        ++stats_.structuresBuilt;
        if (structureId == "bp_lean_to") {
            UnlockMilestone("M04_LEAN_TO");
        }
        if ((def->kind == StructureKind::Campfire ||
             def->kind == StructureKind::Hearth ||
             def->kind == StructureKind::Fireplace) &&
            (GetItemCount("tool_fire_drill") > 0 || GetItemCount("tool_torch") > 0)) {
            UnlockMilestone("M02_FIRST_FIRE");
        }
    }
    EmitEvent(startAsBlueprintGhost ? "BlueprintGhostPlaced" : "StructurePlaced", structureId);
    return { true, startAsBlueprintGhost ? "Blueprint ghost placed" : "Placed" };
}

ActionResult SurvivalSession::ContributeStructureMaterial(const std::string& placedId) {
    for (auto& ps : structures_) {
        if (ps.placedId != placedId) continue;
        if (!ps.underConstruction) return { false, "Structure already complete" };
        const StructureDef* def = registry_.FindStructure(ps.structureId);
        if (!def) return { false, "Unknown structure def" };

        int cum = 0;
        std::string reqItem;
        for (const auto& cost : def->costs) {
            cum += cost.count;
            if (ps.buildStepsCompleted < cum) {
                reqItem = cost.itemId;
                break;
            }
        }
        if (reqItem.empty()) {
            ps.underConstruction = false;
            return { true, "Completed" };
        }
        if (GetItemCount(reqItem) < 1) {
            return { false, "Missing material: " + reqItem };
        }
        ConsumeFromSlots(awakener_.slots, reqItem, 1);
        ++ps.buildStepsCompleted;
        if (ps.buildStepsCompleted >= ps.buildStepsTotal) {
            ps.underConstruction = false;
            ++stats_.structuresBuilt;
            if (ps.structureId == "bp_lean_to") UnlockMilestone("M04_LEAN_TO");
            if ((def->kind == StructureKind::Campfire ||
                 def->kind == StructureKind::Hearth ||
                 def->kind == StructureKind::Fireplace)) {
                ps.fuelRemainingSec = registry_.tuning.fireFullBurnMinutes * 60.0f;
                if (GetItemCount("tool_fire_drill") > 0 || GetItemCount("tool_torch") > 0) {
                    UnlockMilestone("M02_FIRST_FIRE");
                }
            }
            EmitEvent("StructureCompleted", ps.placedId);
            return { true, "Structure completed" };
        }
        EmitEvent("StructureMaterialAdded", ps.placedId);
        return { true, "Material added" };
    }
    return { false, "Structure not found" };
}

ActionResult SurvivalSession::GatherResource(const std::string& itemId, int count, bool useAxe) {
    const ItemDef* def = registry_.FindItem(itemId);
    if (!def || count <= 0) return { false, "Unknown item or invalid count" };
    if (!HasCapacityFor(awakener_.slots, *def, count)) {
        return { false, "Inventory slots full" };
    }
    if (useAxe) {
        int axeSlot = -1;
        for (int i = 0; i < awakener_.slotCount; ++i) {
            const auto& s = awakener_.slots[i];
            if (s.occupied && !s.stack.damaged &&
                (s.stack.itemId == "tool_stone_axe" ||
                 s.stack.itemId == "tool_iron_axe" ||
                 s.stack.itemId == "tool_alloy_saw_axe")) {
                axeSlot = i;
                break;
            }
        }
        if (axeSlot < 0) return { false, "No usable axe" };
        UseToolDurability(axeSlot, 2);
    }
    return AddItem(itemId, count);
}

ActionResult SurvivalSession::GatherWorldNode(const std::string& nodeId) {
    for (auto& node : resourceNodes_) {
        if (node.id != nodeId) continue;
        if (node.harvested) {
            return { false, "Node depleted" };
        }
        ActionResult addRes = AddItem(node.itemId, node.yieldCount);
        if (!addRes.ok) {
            return addRes;
        }
        node.hitsRemaining = 0;
        node.harvested = true;
        const double dayLenSec = static_cast<double>(registry_.tuning.dayLengthRealMinutes) * 60.0;
        node.respawnAtSec = IsPositionInSanctuary(node.position)
            ? -1.0
            : (gameTimeSeconds_ + 3.0 * dayLenSec);
        EmitEvent("NodeGathered", nodeId);
        return { true, "Gathered world node" };
    }
    return { false, "Resource node not found" };
}

ActionResult SurvivalSession::HitWorldNode(const std::string& nodeId, int hitDamage, bool useAxe) {
    for (auto& node : resourceNodes_) {
        if (node.id != nodeId) continue;
        if (node.harvested) {
            return { false, "Node depleted" };
        }
        if (useAxe) {
            int toolSlot = -1;
            for (int i = 0; i < awakener_.slotCount; ++i) {
                const auto& s = awakener_.slots[i];
                if (s.occupied && !s.stack.damaged &&
                    (s.stack.itemId == "tool_stone_axe" ||
                     s.stack.itemId == "tool_iron_axe" ||
                     s.stack.itemId == "tool_alloy_saw_axe" ||
                     s.stack.itemId == "tool_iron_pick")) {
                    toolSlot = i;
                    break;
                }
            }
            if (toolSlot >= 0) {
                UseToolDurability(toolSlot, 1);
                if (awakener_.slots[toolSlot].stack.itemId == "tool_alloy_saw_axe") {
                    hitDamage = std::max(hitDamage, 2);
                }
            }
        }
        ConsumeStamina(6.0f);
        node.hitsRemaining = std::max(0, node.hitsRemaining - std::max(1, hitDamage));
        if (node.hitsRemaining > 0) {
            EmitEvent("NodeStruck", nodeId);
            return { true, "Node hit" };
        }
        ActionResult addRes = AddItem(node.itemId, node.yieldCount);
        if (!addRes.ok) {
            node.hitsRemaining = 1;
            return addRes;
        }
        if (node.itemId == "mat_log") {
            AddItem("mat_stick", 2);
            ++stats_.treesFelled;
            EmitEvent("NodeFelled", nodeId);
        } else {
            EmitEvent("NodeMined", nodeId);
        }
        node.harvested = true;
        const double dayLenSec = static_cast<double>(registry_.tuning.dayLengthRealMinutes) * 60.0;
        node.respawnAtSec = IsPositionInSanctuary(node.position)
            ? -1.0
            : (gameTimeSeconds_ + 3.0 * dayLenSec);
        return { true, node.itemId == "mat_log" ? "Tree felled and harvested" : "Node depleted and harvested" };
    }
    return { false, "Resource node not found" };
}

ActionResult SurvivalSession::EquipPack(const std::string& itemId) {
    int targetSlots = 0;
    if (itemId == "gear_grass_pack") targetSlots = registry_.tuning.grassPackSlots;
    else if (itemId == "gear_leather_pack") targetSlots = registry_.tuning.leatherPackSlots;
    else return { false, "Not a backpack item" };

    if (!ConsumeFromSlots(awakener_.slots, itemId, 1)) {
        return { false, "Backpack not in inventory" };
    }
    if (targetSlots > awakener_.slotCount) {
        awakener_.slotCount = targetSlots;
        awakener_.slots.resize(static_cast<size_t>(targetSlots));
    }
    EmitEvent("PackEquipped", itemId);
    return { true, "Pack equipped" };
}

ActionResult SurvivalSession::UnlockWoodSled() {
    awakener_.woodSledUnlocked = true;
    if (static_cast<int>(awakener_.sledSlots.size()) < registry_.tuning.woodSledSlots) {
        awakener_.sledSlots.resize(static_cast<size_t>(registry_.tuning.woodSledSlots));
    }
    EmitEvent("WoodSledUnlocked", "18 cargo slots unlocked");
    return { true, "Wood sled unlocked" };
}

ActionResult SurvivalSession::StoreInSled(const std::string& itemId, int count) {
    if (!awakener_.woodSledUnlocked) return { false, "Wood sled not unlocked" };
    const ItemDef* def = registry_.FindItem(itemId);
    if (!def || count <= 0) return { false, "Invalid item or count" };
    if (GetItemCount(itemId) < count) return { false, "Not enough items in inventory" };
    if (!HasCapacityFor(awakener_.sledSlots, *def, count)) return { false, "Wood sled full" };
    MoveItemsPreservingMeta(awakener_.slots, awakener_.sledSlots, *def, count);
    return { true, "Stored in sled" };
}

ActionResult SurvivalSession::RetrieveFromSled(const std::string& itemId, int count) {
    if (!awakener_.woodSledUnlocked) return { false, "Wood sled not unlocked" };
    const ItemDef* def = registry_.FindItem(itemId);
    if (!def || count <= 0) return { false, "Invalid item or count" };
    int inSled = 0;
    for (const auto& s : awakener_.sledSlots) {
        if (s.occupied && s.stack.itemId == itemId) inSled += s.stack.count;
    }
    if (inSled < count) return { false, "Not enough items in sled" };
    if (!HasCapacityFor(awakener_.slots, *def, count)) return { false, "Inventory slots full" };
    MoveItemsPreservingMeta(awakener_.sledSlots, awakener_.slots, *def, count);
    return { true, "Retrieved from sled" };
}

ActionResult SurvivalSession::CraftRecipe(const std::string& recipeId) {
    const RecipeDef* rcp = registry_.FindRecipe(recipeId);
    if (!rcp) return { false, "Unknown recipe: " + recipeId };
    if (rcp->passive) return { false, "Passive recipe requires StartPassiveJob" };
    if (!HasStationAvailable(rcp->station)) return { false, "Required crafting station unavailable" };

    const ItemDef* outDef = registry_.FindItem(rcp->outputItem);
    if (!outDef) return { false, "Unknown output item" };

    for (const auto& ing : rcp->ingredients) {
        if (GetItemCount(ing.itemId) < ing.count) {
            return { false, "Missing ingredient: " + ing.itemId };
        }
    }
    std::vector<InventorySlot> previewSlots = awakener_.slots;
    for (const auto& ing : rcp->ingredients) {
        ConsumeFromSlots(previewSlots, ing.itemId, ing.count);
    }
    if (!HasCapacityFor(previewSlots, *outDef, rcp->outputCount)) {
        return { false, "Inventory slots full" };
    }
    TryAddStackToSlots(previewSlots, *outDef, rcp->outputCount);
    awakener_.slots = std::move(previewSlots);
    if (recipeId == "rcp_fire_drill" && HasLitFireNearPlayer(8.0f)) {
        UnlockMilestone("M02_FIRST_FIRE");
    }
    EmitEvent("Crafted", recipeId);
    return { true, "Crafted" };
}

ActionResult SurvivalSession::QuickRepairItem(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= awakener_.slotCount) return { false, "Invalid slot" };
    auto& slot = awakener_.slots[static_cast<size_t>(slotIndex)];
    if (!slot.occupied) return { false, "Empty slot" };
    const ItemDef* def = registry_.FindItem(slot.stack.itemId);
    if (!def || def->maxDurability <= 0 || def->repairMat.empty() || def->repairCount <= 0) {
        return { false, "Item not repairable" };
    }
    if (GetItemCount(def->repairMat) < def->repairCount) {
        return { false, "Missing repair material: " + def->repairMat };
    }
    ConsumeFromSlots(awakener_.slots, def->repairMat, def->repairCount);
    int restore = std::max(1, def->maxDurability / 2);
    slot.stack.durability = std::min(def->maxDurability, slot.stack.durability + restore);
    slot.stack.damaged = false;
    EmitEvent("RepairedItem", slot.stack.itemId);
    return { true, "Repaired" };
}

ActionResult SurvivalSession::UseToolDurability(int slotIndex, int amount) {
    if (slotIndex < 0 || slotIndex >= awakener_.slotCount || amount < 0) return { false, "Invalid slot" };
    auto& slot = awakener_.slots[static_cast<size_t>(slotIndex)];
    if (!slot.occupied) return { false, "Empty slot" };
    const ItemDef* def = registry_.FindItem(slot.stack.itemId);
    if (!def || def->maxDurability <= 0) return { false, "No durability" };

    slot.stack.durability = std::max(0, slot.stack.durability - amount);
    if (slot.stack.durability == 0) {
        slot.stack.damaged = true;
        if (def->relicGear) {
            EmitEvent("RelicGearDamaged", slot.stack.itemId);
        }
    }
    return { true, "Durability updated" };
}

ActionResult SurvivalSession::StartPassiveJob(const std::string& stationPlacedId, const std::string& recipeId) {
    const RecipeDef* rcp = registry_.FindRecipe(recipeId);
    if (!rcp || !rcp->passive) return { false, "Invalid passive recipe" };

    const PlacedStructure* stationPtr = nullptr;
    for (const auto& s : structures_) {
        if (s.placedId == stationPlacedId) { stationPtr = &s; break; }
    }
    if (!stationPtr) return { false, "Station not found" };

    bool stationMatches =
        (rcp->station == CraftingStation::TanningRack && stationPtr->structureId == "bp_tanning_rack") ||
        (rcp->station == CraftingStation::DryingRack && stationPtr->structureId == "bp_drying_rack") ||
        (rcp->station == CraftingStation::CharcoalKiln && stationPtr->structureId == "fac_charcoal_kiln") ||
        (rcp->station == CraftingStation::ClayKiln && stationPtr->structureId == "fac_clay_kiln") ||
        (rcp->station == CraftingStation::Smelter && stationPtr->structureId == "fac_smelter");
    if (!stationMatches) return { false, "Station mismatch for recipe" };

    for (const auto& ing : rcp->ingredients) {
        if (GetItemCount(ing.itemId) < ing.count) {
            return { false, "Missing ingredient: " + ing.itemId };
        }
    }
    for (const auto& ing : rcp->ingredients) {
        ConsumeFromSlots(awakener_.slots, ing.itemId, ing.count);
    }

    PassiveJob job;
    job.jobId = "job_" + std::to_string(nextIdCounter_++);
    job.stationPlacedId = stationPlacedId;
    job.recipeId = recipeId;
    job.durationSec = rcp->durationSec;
    passiveJobs_.push_back(std::move(job));
    return { true, "Passive job started" };
}

ActionResult SurvivalSession::CollectPassiveOutputs(const std::string& stationPlacedId) {
    int collectedCount = 0;
    for (auto& s : structures_) {
        if (s.placedId == stationPlacedId && s.storedRawMeatCount > 0 &&
            (s.structureId == "bp_fish_trap" || s.structureId == "bp_rain_collector")) {
            const std::string itemId = (s.structureId == "bp_rain_collector") ? "food_clean_water" : "mat_raw_meat";
            const ItemDef* def = registry_.FindItem(itemId);
            if (!def || !HasCapacityFor(awakener_.slots, *def, s.storedRawMeatCount)) {
                return { false, "Inventory slots full" };
            }
            TryAddStackToSlots(awakener_.slots, *def, s.storedRawMeatCount);
            collectedCount += s.storedRawMeatCount;
            s.storedRawMeatCount = 0;
        }
    }
    for (auto& job : passiveJobs_) {
        if (job.stationPlacedId == stationPlacedId && job.completed && !job.collected) {
            const RecipeDef* rcp = registry_.FindRecipe(job.recipeId);
            if (!rcp) continue;
            const ItemDef* outDef = registry_.FindItem(rcp->outputItem);
            if (!outDef) continue;
            if (!HasCapacityFor(awakener_.slots, *outDef, rcp->outputCount)) {
                return { false, "Inventory slots full" };
            }
            TryAddStackToSlots(awakener_.slots, *outDef, rcp->outputCount);
            job.collected = true;
            ++collectedCount;
        }
    }
    if (collectedCount == 0) return { false, "No completed outputs" };
    return { true, "Collected passive outputs" };
}
ActionResult SurvivalSession::DismantleStructure(const std::string& placedId) {
    for (size_t i = 0; i < structures_.size(); ++i) {
        if (structures_[i].placedId != placedId) continue;
        std::vector<InventorySlot> previewSlots = awakener_.slots;
        const StructureDef* def = registry_.FindStructure(structures_[i].structureId);
        if (!structures_[i].underConstruction && def) {
            for (const auto& cost : def->costs) {
                const ItemDef* cdef = registry_.FindItem(cost.itemId);
                if (!cdef || !HasCapacityFor(previewSlots, *cdef, cost.count)) {
                    return { false, "Inventory slots full for 100% refund" };
                }
                TryAddStackToSlots(previewSlots, *cdef, cost.count);
            }
        } else if (structures_[i].underConstruction && def && structures_[i].buildStepsCompleted > 0) {
            int rem = structures_[i].buildStepsCompleted;
            for (const auto& cost : def->costs) {
                int refund = std::min(rem, cost.count);
                if (refund > 0) {
                    const ItemDef* cdef = registry_.FindItem(cost.itemId);
                    if (cdef && HasCapacityFor(previewSlots, *cdef, refund)) {
                        TryAddStackToSlots(previewSlots, *cdef, refund);
                    }
                    rem -= refund;
                }
            }
        }
        if (structures_[i].storedRawMeatCount > 0 && structures_[i].structureId != "bp_rain_collector") {
            const ItemDef* mdef = registry_.FindItem("mat_raw_meat");
            if (!mdef || !HasCapacityFor(previewSlots, *mdef, structures_[i].storedRawMeatCount)) {
                return { false, "Inventory slots full for stored meat refund" };
            }
            TryAddStackToSlots(previewSlots, *mdef, structures_[i].storedRawMeatCount);
        }
        awakener_.slots = std::move(previewSlots);
        structures_.erase(structures_.begin() + static_cast<ptrdiff_t>(i));
        passiveJobs_.erase(
            std::remove_if(passiveJobs_.begin(), passiveJobs_.end(),
                [&](const PassiveJob& j) { return j.stationPlacedId == placedId; }),
            passiveJobs_.end());
        EmitEvent("StructureDismantled", placedId);
        return { true, "Dismantled with 100% refund" };
    }
    return { false, "Structure not found" };
}

ActionResult SurvivalSession::ToggleDoor(const std::string& placedId, bool open) {
    for (auto& s : structures_) {
        if (s.placedId != placedId) continue;
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (!def || def->kind != StructureKind::Doorway) {
            return { false, "Not a doorway" };
        }
        s.doorOpen = open;
        return { true, open ? "Door opened" : "Door closed" };
    }
    return { false, "Structure not found" };
}

ActionResult SurvivalSession::RefuelFire(const std::string& placedId, float burnMinutes) {
    for (auto& s : structures_) {
        if (s.placedId == placedId) {
            s.fuelRemainingSec += burnMinutes * 60.0f;
            return { true, "Refueled" };
        }
    }
    return { false, "Structure not found" };
}

ActionResult SurvivalSession::RepairStructure(const std::string& placedId) {
    for (auto& s : structures_) {
        if (s.placedId != placedId) continue;
        if (s.durability >= s.maxDurability) {
            return { true, "Already at full durability" };
        }
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (def && !def->costs.empty()) {
            const std::string& matId = def->costs.front().itemId;
            if (GetItemCount(matId) < 1) {
                return { false, "Missing repair material: " + matId };
            }
            ConsumeFromSlots(awakener_.slots, matId, 1);
        }
        s.durability = s.maxDurability;
        EmitEvent("StructureRepaired", placedId);
        return { true, "Structure repaired" };
    }
    return { false, "Structure not found" };
}

ActionResult SurvivalSession::StoreRawMeatInRack(const std::string& rackPlacedId, int count) {
    if (count <= 0) return { false, "Count must be positive" };
    if (GetItemCount("mat_raw_meat") < count) {
        return { false, "Not enough mat_raw_meat" };
    }
    for (auto& s : structures_) {
        if (s.placedId != rackPlacedId) continue;
        if (s.structureId != "bp_drying_rack" && s.structureId != "fac_storage_rack") {
            return { false, "Not a drying rack or storage rack" };
        }
        ConsumeFromSlots(awakener_.slots, "mat_raw_meat", count);
        s.storedRawMeatCount += count;
        EmitEvent("StoredRawMeat", rackPlacedId);
        return { true, "Stored raw meat on rack" };
    }
    return { false, "Rack not found" };
}

ActionResult SurvivalSession::PlaceRawMeatOnFire(const std::string& firePlacedId) {
    if (GetItemCount("mat_raw_meat") < 1) {
        return { false, "Missing mat_raw_meat" };
    }
    for (auto& s : structures_) {
        if (s.placedId != firePlacedId) continue;
        if (s.structureId != "bp_campfire" || s.underConstruction) {
            return { false, "Not a built campfire" };
        }
        if (s.fuelRemainingSec <= 0.0f) {
            return { false, "Campfire is unlit" };
        }
        if (s.cookSlots.size() < 2) s.cookSlots.resize(2);
        for (auto& slot : s.cookSlots) {
            if (!slot.occupied) {
                ConsumeFromSlots(awakener_.slots, "mat_raw_meat", 1);
                slot = CookSlot{};
                slot.occupied = true;
                EmitEvent("MeatPlacedOnFire", firePlacedId);
                return { true, "Placed raw meat on roast rack" };
            }
        }
        return { false, "Roast rack slots full" };
    }
    return { false, "Campfire not found" };
}

ActionResult SurvivalSession::TakeMeatFromFire(const std::string& firePlacedId) {
    for (auto& s : structures_) {
        if (s.placedId != firePlacedId) continue;
        if (s.structureId != "bp_campfire") return { false, "Not a campfire" };
        // Prefer cooked first, then burnt, then raw
        int pickIdx = -1;
        for (int i = 0; i < static_cast<int>(s.cookSlots.size()); ++i) {
            if (s.cookSlots[static_cast<size_t>(i)].occupied &&
                s.cookSlots[static_cast<size_t>(i)].cooked &&
                !s.cookSlots[static_cast<size_t>(i)].burnt) {
                pickIdx = i;
                break;
            }
        }
        if (pickIdx < 0) {
            for (int i = 0; i < static_cast<int>(s.cookSlots.size()); ++i) {
                if (s.cookSlots[static_cast<size_t>(i)].occupied) {
                    pickIdx = i;
                    break;
                }
            }
        }
        if (pickIdx < 0) return { false, "Roast rack empty" };
        CookSlot& slot = s.cookSlots[static_cast<size_t>(pickIdx)];
        const std::string outItem = slot.burnt
            ? "proc_charcoal"
            : (slot.cooked ? "food_cooked_meat" : "mat_raw_meat");
        ActionResult addRes = AddItem(outItem, 1);
        if (!addRes.ok) return addRes;
        const bool wasCooked = slot.cooked && !slot.burnt;
        slot = CookSlot{};
        if (wasCooked &&
            awakener_.vitals.hunger >= registry_.tuning.wellFedThreshold * 100.0f &&
            awakener_.vitals.thirst >= registry_.tuning.wellFedThreshold * 100.0f) {
            UnlockMilestone("M05_FIRST_MEAL");
        }
        EmitEvent("MeatTakenFromFire", outItem);
        return { true, wasCooked ? "Collected cooked meat" : (outItem == "proc_charcoal" ? "Collected burnt charcoal" : "Retrieved raw meat") };
    }
    return { false, "Campfire not found" };
}

ActionResult SurvivalSession::PlantCrop(
    const std::string& farmPlacedId,
    int slotIndex,
    const std::string& cropId) {

    const CropDef* cropDef = registry_.FindCrop(cropId);
    if (!cropDef) return { false, "Unknown crop: " + cropId };
    if (GetItemCount("mat_seed_pack") < 1) return { false, "Missing mat_seed_pack" };

    for (auto& s : structures_) {
        if (s.placedId != farmPlacedId) continue;
        const StructureDef* sdef = registry_.FindStructure(s.structureId);
        if (!sdef || sdef->kind != StructureKind::FarmPlot) {
            return { false, "Not a farm plot" };
        }
        if (slotIndex < 0 || slotIndex >= static_cast<int>(s.farmSlots.size())) {
            return { false, "Invalid farm slot" };
        }
        auto& slot = s.farmSlots[static_cast<size_t>(slotIndex)];
        if (slot.occupied) {
            return { false, "Farm slot already occupied" };
        }
        ConsumeFromSlots(awakener_.slots, "mat_seed_pack", 1);
        slot.occupied = true;
        slot.cropId = cropId;
        slot.progress = 0.0f;
        slot.readyToHarvest = false;
        UnlockMilestone("F03_FIRST_FARM");
        EmitEvent("CropPlanted", cropId);
        return { true, "Crop planted" };
    }
    return { false, "Farm plot not found" };
}

ActionResult SurvivalSession::HarvestCrop(const std::string& farmPlacedId, int slotIndex) {
    for (auto& s : structures_) {
        if (s.placedId != farmPlacedId) continue;
        const StructureDef* sdef = registry_.FindStructure(s.structureId);
        if (!sdef || sdef->kind != StructureKind::FarmPlot) {
            return { false, "Not a farm plot" };
        }
        if (slotIndex < 0 || slotIndex >= static_cast<int>(s.farmSlots.size())) {
            return { false, "Invalid farm slot" };
        }
        auto& slot = s.farmSlots[static_cast<size_t>(slotIndex)];
        if (!slot.occupied || !slot.readyToHarvest) {
            return { false, "Crop not ready" };
        }
        const CropDef* cropDef = registry_.FindCrop(slot.cropId);
        if (!cropDef) return { false, "Unknown crop def" };
        const ItemDef* yieldDef = registry_.FindItem(cropDef->yieldItem);
        std::vector<InventorySlot> previewSlots = awakener_.slots;
        if (!yieldDef || !HasCapacityFor(previewSlots, *yieldDef, cropDef->yieldCount)) {
            return { false, "Inventory slots full" };
        }
        TryAddStackToSlots(previewSlots, *yieldDef, cropDef->yieldCount);
        if (cropDef->seedBonusMax > 0) {
            if (const ItemDef* seedDef = registry_.FindItem("mat_seed_pack")) {
                if (HasCapacityFor(previewSlots, *seedDef, cropDef->seedBonusMax)) {
                    TryAddStackToSlots(previewSlots, *seedDef, cropDef->seedBonusMax);
                }
            }
        }
        awakener_.slots = std::move(previewSlots);
        if (cropDef->regrowGameDays > 0.0f) {
            slot.progress = 0.0f;
            slot.readyToHarvest = false;
        } else {
            slot = PlantedCrop{};
        }
        EmitEvent("CropHarvested", cropDef->id);
        return { true, "Harvested" };
    }
    return { false, "Farm plot not found" };
}

ActionResult SurvivalSession::SpawnWildlife(
    const std::string& speciesId,
    WorldPosition pos,
    const std::string& customId) {

    const WildlifeDef* def = registry_.FindWildlife(speciesId);
    if (!def) return { false, "Unknown species: " + speciesId };

    WildlifeEntity entity;
    entity.entityId = customId.empty() ? ("wild_" + std::to_string(nextIdCounter_++)) : customId;
    entity.speciesId = speciesId;
    entity.position = pos;
    entity.homePosition = pos;
    entity.health = def->maxHealth;
    entity.alive = true;
    entity.skinned = false;
    wildlife_.push_back(std::move(entity));
    return { true, "Spawned wildlife" };
}

ActionResult SurvivalSession::AttackWildlife(
    const std::string& entityId,
    const std::string& weaponItemId,
    float distanceMeters,
    bool deferDropsForSkinning) {

    WildlifeEntity* target = nullptr;
    for (auto& w : wildlife_) {
        if (w.entityId == entityId) { target = &w; break; }
    }
    if (!target || !target->alive) {
        return { false, "Target not alive" };
    }
    const WildlifeDef* def = registry_.FindWildlife(target->speciesId);
    if (!def) return { false, "Unknown species def" };

    float damage = 10.0f;
    float maxRange = 3.0f;
    if (!weaponItemId.empty()) {
        if (GetItemCount(weaponItemId) < 1) {
            return { false, "Missing weapon: " + weaponItemId };
        }
        if (weaponItemId == "wpn_simple_bow") {
            if (GetItemCount("ammo_bone_arrow") < 1) {
                return { false, "Missing ammo_bone_arrow" };
            }
            ConsumeFromSlots(awakener_.slots, "ammo_bone_arrow", 1);
            damage = 35.0f;
            maxRange = 60.0f;
        } else if (weaponItemId == "wpn_wood_spear") {
            damage = 25.0f;
            maxRange = 5.0f;
        } else if (weaponItemId == "tool_iron_axe" || weaponItemId == "tool_stone_axe") {
            damage = 22.0f;
            maxRange = 4.0f;
        } else if (weaponItemId == "tool_alloy_saw_axe") {
            damage = 45.0f;
            maxRange = 4.0f;
        }
    }
    if (distanceMeters > maxRange) {
        return { false, "Out of weapon range" };
    }

    target->health = std::max(0.0f, target->health - damage);
    if (target->health <= 0.0f) {
        target->alive = false;
        target->fleeing = false;
        target->bloodTrailActive = false;
        ++stats_.wildlifeKilled;
        const double dayLenSec = static_cast<double>(registry_.tuning.dayLengthRealMinutes) * 60.0;
        target->respawnAtSec = IsPositionInSanctuary(target->position)
            ? -1.0
            : (gameTimeSeconds_ + static_cast<double>(def->respawnGameDays) * dayLenSec);
        if (!deferDropsForSkinning) {
            target->skinned = true;
            for (const auto& drop : def->drops) {
                AddItem(drop.itemId, drop.count);
            }
        } else {
            target->skinned = false;
        }
        EmitEvent("WildlifeKilled", target->speciesId);
        if (target->speciesId == "wild_wolf") {
            const WorldPosition deadPos = target->position;
            for (auto& packmate : wildlife_) {
                if (packmate.alive && packmate.speciesId == "wild_wolf" &&
                    Distance2D(packmate.position, deadPos) <= 25.0f) {
                    packmate.fleeing = true;
                    packmate.alerted = false;
                }
            }
            UnlockMilestone("F04_NIGHT_WATCH");
        }
        return { true, deferDropsForSkinning ? "Target felled; ready to skin" : "Target killed and looted" };
    }

    target->wounded = true;
    target->bloodTrailActive = true;
    target->bloodTrailPoints.push_back(target->position);
    target->alerted = true;
    if (!def->hostile) {
        target->fleeing = true;
        if (target->speciesId == "wild_deer") {
            const WorldPosition spookPos = target->position;
            for (auto& herdMate : wildlife_) {
                if (herdMate.alive && herdMate.speciesId == "wild_deer" &&
                    &herdMate != target &&
                    Distance2D(herdMate.position, spookPos) <= 16.0f) {
                    herdMate.alerted = true;
                    herdMate.fleeing = true;
                }
            }
        }
    } else if (target->speciesId == "wild_wolf" && target->health <= 25.0f) {
        target->fleeing = true;
        UnlockMilestone("F04_NIGHT_WATCH");
    }
    EmitEvent("WildlifeWounded", target->speciesId);
    return { true, "Target wounded" };
}

ActionResult SurvivalSession::SkinWildlifeCarcass(const std::string& entityId) {
    for (auto& w : wildlife_) {
        if (w.entityId != entityId) continue;
        if (w.alive) return { false, "Target still alive" };
        if (w.skinned) return { false, "Carcass already skinned" };
        const WildlifeDef* def = registry_.FindWildlife(w.speciesId);
        if (!def) return { false, "Unknown species def" };
        for (const auto& drop : def->drops) {
            AddItem(drop.itemId, drop.count);
        }
        w.skinned = true;
        EmitEvent("WildlifeSkinned", w.speciesId);
        return { true, "Skinned carcass" };
    }
    return { false, "Wildlife not found" };
}

ActionResult SurvivalSession::ApplyWildlifeAttack(const std::string& entityId, bool playerBlocking) {
    const WildlifeEntity* attacker = nullptr;
    for (const auto& w : wildlife_) {
        if (w.entityId == entityId && w.alive) {
            attacker = &w;
            break;
        }
    }
    if (!attacker) return { false, "Attacker not alive" };

    const bool canBlock = playerBlocking && ConsumeStamina(12.0f);
    const float dmg = canBlock ? 4.5f : 15.0f;
    awakener_.vitals.health = std::max(0.0f, awakener_.vitals.health - dmg);
    if (!canBlock) {
        AddAffliction(AfflictionType::Bleeding);
    }
    EmitEvent(canBlock ? "WildlifeAttackBlocked" : "WildlifeAttackHit", attacker->speciesId);
    if (awakener_.vitals.health <= 0.0f) {
        return TriggerDeath();
    }
    return { true, canBlock ? "Blocked attack" : "Injured by wildlife" };
}

ActionResult SurvivalSession::RepelWolvesWithTorch() {
    if (!awakener_.holdingLitTorch && !HasLitFireNearPlayer(8.0f)) {
        return { false, "Requires lit torch or nearby fire" };
    }
    int repelled = 0;
    for (auto& w : wildlife_) {
        if (!w.alive) continue;
        const WildlifeDef* def = registry_.FindWildlife(w.speciesId);
        if (!def || !def->fearsTorch) continue;
        if (Distance2D(w.position, awakener_.position) <= 25.0f) {
            float dx = w.position.x - awakener_.position.x;
            float dy = w.position.y - awakener_.position.y;
            float len = std::sqrt(dx * dx + dy * dy);
            if (len < 0.01f) { dx = 1.0f; dy = 0.0f; len = 1.0f; }
            w.fleeing = true;
            w.alerted = false;
            w.position.x += (dx / len) * 25.0f;
            w.position.y += (dy / len) * 25.0f;
            ++repelled;
        }
    }
    if (repelled == 0) {
        return { false, "No wolves in repel range" };
    }
    UnlockMilestone("F04_NIGHT_WATCH");
    EmitEvent("WolvesRepelled", std::to_string(repelled));
    return { true, "Wolves repelled" };
}
ActionResult SurvivalSession::ClimbWatchtower() {
    watchtowerClimbed_ = true;
    RevealCartographyAround({ -160.0f, -60.0f, 40.0f }, 6);
    UnlockMilestone("M06_WATCHTOWER");
    EmitEvent("WatchtowerClimbed", "Panoramic South & River cartography revealed");
    return { true, "Climbed watchtower and sketched panorama" };
}

ActionResult SurvivalSession::RestoreWatchtowerSignal() {
    if (!watchtowerClimbed_) {
        return { false, "Climb Watchtower first" };
    }
    if (signalRestored_) {
        return { true, "Signal already restored" };
    }
    signalRestored_ = true;
    UnlockMilestone("F05_RADIO_SIGNAL");
    EmitEvent("WatchtowerSignalRestored", "Emergency VHF relay restored");
    return { true, "Emergency radio signal restored" };
}

ActionResult SurvivalSession::CrossCollapsedBridge() {
    bridgeCrossed_ = true;
    RevealCartographyAround({ 0.0f, 180.0f, 0.0f }, 3);
    EmitEvent("BridgeCrossed", "Collapsed highway bridge crossed to North Bank");
    return { true, "Crossed collapsed highway bridge" };
}

ActionResult SurvivalSession::CollectRelic(const std::string& relicId) {
    for (auto& relic : relics_) {
        if (relic.id != relicId) continue;
        if (relic.collected) {
            return { false, "Relic already collected" };
        }
        if (relic.requiresBridgeCrossed && !bridgeCrossed_) {
            return { false, "Bridge crossing required before collecting this relic" };
        }
        ActionResult addRes = AddItem(relic.itemId, 1);
        if (!addRes.ok) return addRes;
        relic.collected = true;
        if (relicId == "relic_bridge_tarp") {
            UnlockMilestone("F01_BRIDGE_RELIC");
        }
        EmitEvent("RelicCollected", relic.itemId);
        return { true, "Collected relic" };
    }
    return { false, "Relic not found" };
}

ActionResult SurvivalSession::DiscoverArchive(const std::string& archiveId) {
    bool foundInRegistry = false;
    for (const auto& entry : registry_.archives) {
        if (entry.id == archiveId) {
            foundInRegistry = true;
            break;
        }
    }
    if (!foundInRegistry) {
        return { false, "Unknown archive entry: " + archiveId };
    }
    if (std::find(discoveredArchives_.begin(), discoveredArchives_.end(), archiveId) ==
        discoveredArchives_.end()) {
        discoveredArchives_.push_back(archiveId);
        EmitEvent("ArchiveDiscovered", archiveId);
    }
    return { true, "Archive recorded" };
}

ActionResult SurvivalSession::AddMapMarker(const std::string& label, WorldPosition pos) {
    if (label.empty()) return { false, "Marker label cannot be empty" };
    MapMarker marker;
    marker.id = "mkr_" + std::to_string(nextIdCounter_++);
    marker.label = label;
    marker.position = pos;
    cartography_.markers.push_back(std::move(marker));
    EmitEvent("MapMarkerAdded", label);
    return { true, "Map marker added" };
}

ActionResult SurvivalSession::RemoveMapMarker(const std::string& markerId) {
    for (size_t i = 0; i < cartography_.markers.size(); ++i) {
        if (cartography_.markers[i].id == markerId) {
            cartography_.markers.erase(cartography_.markers.begin() + static_cast<ptrdiff_t>(i));
            return { true, "Map marker removed" };
        }
    }
    return { false, "Map marker not found" };
}

ActionResult SurvivalSession::RestAndSaveCheckpoint(std::string* outSerializedJson) {
    if (gameOver_) {
        return { false, "Game over" };
    }
    if (!IsPlayerInShelter()) {
        return { false, "Must rest inside shelter" };
    }
    const int comfort = GetCurrentShelterComfort();
    float durationSec = 0.0f;
    float coldBonus = 0.0f;
    float regenAdd = 0.0f;
    float costMult = 1.0f;
    switch (comfort) {
        case 0: break;
        case 1: durationSec = 900.0f; coldBonus = 0.0f; regenAdd = 0.10f; costMult = 1.0f; break;
        case 2: durationSec = 1200.0f; coldBonus = 2.0f; regenAdd = 0.15f; costMult = 1.0f; break;
        case 3: durationSec = 1500.0f; coldBonus = 3.0f; regenAdd = 0.20f; costMult = 0.85f; break;
        default: durationSec = 1800.0f; coldBonus = 5.0f; regenAdd = 0.25f; costMult = 0.75f; break;
    }
    awakener_.vitals.wellRestedComfortLevel = comfort;
    awakener_.vitals.wellRestedRemainingSec = durationSec;
    awakener_.vitals.wellRestedColdBonusC = coldBonus;
    const float wellFedRegenMult = awakener_.vitals.wellFedActive ? (1.0f + registry_.tuning.wellFedStaminaRegenBonus) : 1.0f;
    awakener_.vitals.staminaRegenMultiplier = wellFedRegenMult + regenAdd;
    awakener_.vitals.staminaCostMultiplier = costMult;
    awakener_.vitals.stamina = awakener_.vitals.maxStamina;
    awakener_.vitals.health = std::min(100.0f, awakener_.vitals.health + 20.0f);

    if (comfort >= 2) {
        UnlockMilestone("F02_MODULAR_CABIN");
    }

    lastCheckpointJson_ = CheckpointCodec::SerializeCheckpoint(*this);
    if (outSerializedJson) {
        *outSerializedJson = lastCheckpointJson_;
    }
    EmitEvent("CheckpointSaved", std::to_string(comfort));
    return { true, "Rested and saved checkpoint" };
}

bool SurvivalSession::IsNight() const {
    const double dayLenSec = static_cast<double>(registry_.tuning.dayLengthRealMinutes) * 60.0;
    if (dayLenSec <= 0.0) return false;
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
        if (s.underConstruction) continue;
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

int SurvivalSession::GetCurrentShelterComfort() const {
    bool enclosed = false;
    return EvaluateShelterComfort(&enclosed);
}
bool SurvivalSession::IsPositionInSanctuary(WorldPosition pos) const {
    const float radius = registry_.tuning.shelterSanctuaryRadiusMeters;
    for (const auto& s : structures_) {
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (!def) continue;
        if ((def->kind == StructureKind::Campfire ||
             def->kind == StructureKind::LeanTo ||
             def->kind == StructureKind::Foundation ||
             def->kind == StructureKind::Hearth ||
             def->kind == StructureKind::Fireplace ||
             def->kind == StructureKind::Bed) &&
            Distance2D(s.position, pos) <= radius) {
            return true;
        }
    }
    return false;
}

float SurvivalSession::GetCampAttractionScore() const {
    float score = 0.0f;
    score += static_cast<float>(GetItemCount("mat_raw_meat")) * 10.0f;
    for (const auto& s : structures_) {
        if (s.structureId == "bp_drying_rack") {
            score += static_cast<float>(s.storedRawMeatCount) * 12.0f;
        } else if ((s.structureId == "bp_campfire" || s.structureId == "fac_stone_hearth" || s.structureId == "fac_fireplace") &&
                   s.fuelRemainingSec > 0.0f) {
            score -= 20.0f;
        } else if (s.structureId == "mod_spike_fence" || (s.structureId == "mod_doorway" && !s.doorOpen)) {
            score -= 25.0f;
        }
    }
    for (const auto& w : wildlife_) {
        if (w.alive && w.bloodTrailActive && Distance2D(w.position, awakener_.position) <= 40.0f) {
            score += 15.0f;
        }
    }
    return std::max(0.0f, score);
}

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
    if (cartography_.gridWidth <= 0 || cartography_.gridHeight <= 0 || cartography_.worldExtentMeters <= 0.0f) return;
    const size_t totalTiles = static_cast<size_t>(cartography_.gridWidth) * static_cast<size_t>(cartography_.gridHeight);
    if (cartography_.revealedTiles.size() != totalTiles) {
        cartography_.revealedTiles.resize(totalTiles, false);
    }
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
        if (s.underConstruction) continue;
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

bool SurvivalSession::HasStationAvailable(CraftingStation station) const {
    if (station == CraftingStation::Hand) return true;
    if (station == CraftingStation::Campfire) return HasLitFireNearPlayer(8.0f);
    if (station == CraftingStation::Hearth) {
        if (GetItemCount("tool_clay_pot") <= 0) return false;
        for (const auto& s : structures_) {
            if ((s.structureId == "fac_stone_hearth" || s.structureId == "fac_fireplace") &&
                s.fuelRemainingSec > 0.0f &&
                Distance2D(s.position, awakener_.position) <= 8.0f) {
                return true;
            }
        }
        return false;
    }
    std::string reqStructure;
    switch (station) {
        case CraftingStation::Workbench: reqStructure = "fac_workbench"; break;
        case CraftingStation::TanningRack: reqStructure = "bp_tanning_rack"; break;
        case CraftingStation::DryingRack: reqStructure = "bp_drying_rack"; break;
        case CraftingStation::CharcoalKiln: reqStructure = "fac_charcoal_kiln"; break;
        case CraftingStation::ClayKiln: reqStructure = "fac_clay_kiln"; break;
        case CraftingStation::Smelter: reqStructure = "fac_smelter"; break;
        case CraftingStation::Forge: reqStructure = "fac_forge"; break;
        default: break;
    }
    for (const auto& s : structures_) {
        if (s.underConstruction) continue;
        if (s.structureId == reqStructure && Distance2D(s.position, awakener_.position) <= 10.0f) {
            return true;
        }
    }
    return false;
}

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
        if (def->kind == StructureKind::Roof && !def->rainImmune && weather_ == WeatherType::Rain) {
            s.durability = std::max(0.0f, s.durability - 0.005f * dt);
        }
        if (def->kind == StructureKind::Campfire ||
            def->kind == StructureKind::Hearth ||
            def->kind == StructureKind::Fireplace) {
            if (s.fuelRemainingSec > 0.0f) {
                s.fuelRemainingSec = std::max(0.0f, s.fuelRemainingSec - dt);
                if (weather_ == WeatherType::Rain && def->kind == StructureKind::Campfire && !def->rainImmune) {
                    // Check if sheltered by nearby LeanTo or Roof
                    bool shielded = false;
                    for (const auto& other : structures_) {
                        if (other.underConstruction) continue;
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
                for (auto& cslot : s.cookSlots) {
                    if (!cslot.occupied) continue;
                    cslot.cookProgressSec += dt;
                    if (!cslot.cooked && cslot.cookProgressSec >= 18.0f) {
                        cslot.cooked = true;
                        EmitEvent("MeatCooked", s.placedId);
                    }
                    if (!cslot.burnt && cslot.cookProgressSec >= 48.0f) {
                        cslot.burnt = true;
                        EmitEvent("MeatBurnt", s.placedId);
                    }
                }
            }
        }
    }

    // 2. Hunger & thirst drain (100 -> 0 over configured minutes)
    const float hungerDrainPerSec = 100.0f / std::max(60.0f, registry_.tuning.hungerFullToWarnMinutes * 60.0f);
    const float thirstDrainPerSec = 100.0f / std::max(60.0f, registry_.tuning.thirstFullToWarnMinutes * 60.0f);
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

void SurvivalSession::UpdatePassiveJobs(float dt) {
    for (auto& job : passiveJobs_) {
        if (!job.completed) {
            job.elapsedSec += dt;
            if (job.elapsedSec >= job.durationSec) {
                job.elapsedSec = job.durationSec;
                job.completed = true;
                EmitEvent("PassiveJobCompleted", job.recipeId);
            }
        }
    }
    const float halfDaySec = std::max(60.0f, registry_.tuning.dayLengthRealMinutes * 30.0f);
    for (auto& s : structures_) {
        if (s.structureId == "bp_fish_trap" && s.storedRawMeatCount < 4) {
            s.fuelRemainingSec += dt;
            if (s.fuelRemainingSec >= halfDaySec) {
                s.fuelRemainingSec -= halfDaySec;
                ++s.storedRawMeatCount;
                EmitEvent("FishTrapCaught", s.placedId);
            }
        } else if (s.structureId == "bp_rain_collector" && weather_ == WeatherType::Rain && s.storedRawMeatCount < 4) {
            s.fuelRemainingSec += dt;
            if (s.fuelRemainingSec >= 180.0f) {
                s.fuelRemainingSec -= 180.0f;
                ++s.storedRawMeatCount;
            }
        }
    }
}

void SurvivalSession::UpdateItemSpoilage(float dt) {
    const float gameDaySec = std::max(60.0f, registry_.tuning.dayLengthRealMinutes * 60.0f);
    for (auto& s : awakener_.slots) {
        if (!s.occupied) continue;
        const ItemDef* def = registry_.FindItem(s.stack.itemId);
        if (!def || def->spoilGameDays <= 0.0f) continue;
        s.stack.ageSec += dt;
        if (s.stack.ageSec >= def->spoilGameDays * gameDaySec) {
            EmitEvent("ItemSpoiled", s.stack.itemId);
            s = InventorySlot{};
        }
    }
}
void SurvivalSession::UpdateCrops(float dt) {
    const float gameDaySec = registry_.tuning.dayLengthRealMinutes * 60.0f;
    if (gameDaySec <= 0.0f) return;

    for (auto& s : structures_) {
        const StructureDef* def = registry_.FindStructure(s.structureId);
        if (!def || def->kind != StructureKind::FarmPlot) continue;

        bool irrigated = (weather_ == WeatherType::Rain) || (std::abs(s.position.y) <= 25.0f);
        if (!irrigated) {
            for (const auto& other : structures_) {
                if (other.structureId == "bp_rain_collector" && Distance2D(s.position, other.position) <= 10.0f) {
                    irrigated = true;
                    break;
                }
            }
        }
        const float speed = irrigated ? 1.0f : 0.35f;

        for (auto& slot : s.farmSlots) {
            if (!slot.occupied || slot.readyToHarvest) continue;
            const CropDef* cropDef = registry_.FindCrop(slot.cropId);
            if (!cropDef) continue;
            const float effectiveDays = std::max(0.1f, cropDef->growGameDays);
            slot.progress += (dt * speed) / (effectiveDays * gameDaySec);
            if (slot.progress >= 1.0f) {
                slot.progress = 1.0f;
                slot.readyToHarvest = true;
                EmitEvent("CropReady", slot.cropId);
            }
        }
    }
}

void SurvivalSession::UpdateRegrowthAndWildlife(float dt) {
    const double dayLenSec = static_cast<double>(registry_.tuning.dayLengthRealMinutes) * 60.0;

    // 1. Resource node regrowth strictly outside Shelter Sanctuary (25m)
    for (auto& node : resourceNodes_) {
        if (node.harvested && node.respawnAtSec > 0.0 && gameTimeSeconds_ >= node.respawnAtSec) {
            if (!IsPositionInSanctuary(node.position)) {
                node.harvested = false;
                node.hitsRemaining = std::max(1, node.maxHits);
                node.respawnAtSec = 0.0;
                EmitEvent("NodeRegrown", node.id);
            }
        }
    }

    // 2. Wildlife stealth awareness, herd flee, blood trail tracking, wolf prowl & respawn
    for (size_t wi = 0; wi < wildlife_.size(); ++wi) {
        auto& w = wildlife_[wi];
        if (!w.alive) {
            if (w.respawnAtSec > 0.0 && gameTimeSeconds_ >= w.respawnAtSec && !IsPositionInSanctuary(w.position)) {
                const WildlifeDef* def = registry_.FindWildlife(w.speciesId);
                w.alive = true;
                w.alerted = false;
                w.fleeing = false;
                w.wounded = false;
                w.bloodTrailActive = false;
                w.skinned = false;
                w.bloodTrailPoints.clear();
                w.position = w.homePosition;
                w.health = def ? def->maxHealth : 20.0f;
                w.respawnAtSec = 0.0;
            }
            continue;
        }
        w.aiStateTimerSec += dt;
        if (w.speciesId == "wild_deer") {
            if (!w.fleeing) {
                const float alertRadius = awakener_.crouching ? 8.0f : 18.0f;
                if (Distance2D(w.position, awakener_.position) < alertRadius) {
                    w.alerted = true;
                    w.fleeing = true;
                    EmitEvent("DeerSpooked", w.entityId);
                    // Herd flee: alert nearby deer within 14m
                    for (size_t oj = 0; oj < wildlife_.size(); ++oj) {
                        if (oj != wi && wildlife_[oj].alive && wildlife_[oj].speciesId == "wild_deer" &&
                            !wildlife_[oj].fleeing && Distance2D(wildlife_[oj].position, w.position) <= 14.0f) {
                            wildlife_[oj].alerted = true;
                            wildlife_[oj].fleeing = true;
                        }
                    }
                } else {
                    // Gentle ambient grazing circle around homePosition
                    const float ang = w.aiStateTimerSec * 0.14f + static_cast<float>(wi) * 1.3f;
                    w.position.x = w.homePosition.x + std::cos(ang) * 3.5f;
                    w.position.y = w.homePosition.y + std::sin(ang) * 3.5f;
                }
            }
            if (w.fleeing) {
                float dx = w.position.x - awakener_.position.x;
                float dy = w.position.y - awakener_.position.y;
                float len = std::sqrt(dx * dx + dy * dy);
                if (len < 0.01f) { dx = 1.0f; dy = 0.0f; len = 1.0f; }
                const float speed = w.wounded ? 2.4f : 5.2f;
                if (len < 55.0f) {
                    w.position.x += (dx / len) * speed * dt;
                    w.position.y += (dy / len) * speed * dt;
                } else if (!w.wounded) {
                    w.fleeing = false;
                    w.alerted = false;
                }
                if (w.wounded && w.bloodTrailActive) {
                    if (w.bloodTrailPoints.empty() || Distance2D(w.bloodTrailPoints.back(), w.position) >= 3.2f) {
                        w.bloodTrailPoints.push_back(w.position);
                        if (w.bloodTrailPoints.size() > 12) {
                            w.bloodTrailPoints.erase(w.bloodTrailPoints.begin());
                        }
                    }
                    w.health = std::max(0.0f, w.health - 0.55f * dt);
                    if (w.health <= 0.0f) {
                        w.alive = false;
                        w.fleeing = false;
                        w.bloodTrailActive = false;
                        w.skinned = false;
                        ++stats_.wildlifeKilled;
                        const WildlifeDef* def = registry_.FindWildlife(w.speciesId);
                        w.respawnAtSec = gameTimeSeconds_ + (def ? static_cast<double>(def->respawnGameDays) * dayLenSec : dayLenSec);
                        EmitEvent("WildlifeBledOut", w.speciesId);
                    }
                }
            }
        } else if (w.speciesId == "wild_rabbit") {
            const float dist = Distance2D(w.position, awakener_.position);
            if (dist < (awakener_.crouching ? 5.0f : 11.0f)) {
                w.fleeing = true;
                float dx = w.position.x - awakener_.position.x;
                float dy = w.position.y - awakener_.position.y;
                float len = std::sqrt(dx * dx + dy * dy);
                if (len < 0.01f) { dx = 1.0f; dy = 0.0f; len = 1.0f; }
                w.position.x += (dx / len) * 3.8f * dt;
                w.position.y += (dy / len) * 3.8f * dt;
            } else {
                w.fleeing = false;
                const float ang = w.aiStateTimerSec * 0.25f + static_cast<float>(wi);
                w.position.x = w.homePosition.x + std::cos(ang) * 2.2f;
                w.position.y = w.homePosition.y + std::sin(ang) * 2.2f;
            }
        } else if (w.speciesId == "wild_wolf") {
            if (!w.fleeing && (HasLitFireNearPlayer(12.0f) || awakener_.holdingLitTorch) && Distance2D(w.position, awakener_.position) <= 12.0f) {
                w.fleeing = true;
                w.alerted = false;
                UnlockMilestone("F04_NIGHT_WATCH");
            }
            if (w.fleeing) {
                float dx = w.position.x - awakener_.position.x;
                float dy = w.position.y - awakener_.position.y;
                float len = std::sqrt(dx * dx + dy * dy);
                if (len < 0.01f) { dx = 1.0f; dy = 0.0f; len = 1.0f; }
                w.position.x += (dx / len) * 3.5f * dt;
                w.position.y += (dy / len) * 3.5f * dt;
                if (len > 42.0f) {
                    w.fleeing = false;
                }
            } else {
                const float dist = Distance2D(w.position, awakener_.position);
                const bool stalkActive = IsNight() || pendingAttractionRaid_ || dist < 24.0f;
                if (stalkActive && dist < 38.0f) {
                    w.alerted = true;
                    float dx = awakener_.position.x - w.position.x;
                    float dy = awakener_.position.y - w.position.y;
                    float len = std::sqrt(dx * dx + dy * dy);
                    if (len > 2.2f) {
                        // Circle around player before closing in
                        const float dirX = dx / len;
                        const float dirY = dy / len;
                        const float strafe = (len > 10.0f) ? 0.55f : 0.15f;
                        w.position.x += (dirX * 0.85f - dirY * strafe) * 3.0f * dt;
                        w.position.y += (dirY * 0.85f + dirX * strafe) * 3.0f * dt;
                    }
                } else {
                    const float ang = w.aiStateTimerSec * 0.18f + static_cast<float>(wi);
                    w.position.x = w.homePosition.x + std::cos(ang) * 5.0f;
                    w.position.y = w.homePosition.y + std::sin(ang) * 5.0f;
                }
            }
        }
    }

    // 3. Nocturnal Attraction Probe ("诱因试探") with 2-game-day cooldown
    const double cooldownSec = static_cast<double>(registry_.tuning.attractionRaidCooldownGameDays) * dayLenSec;
    if (IsNight() &&
        GetCampAttractionScore() >= registry_.tuning.attractionRaidThreshold &&
        (gameTimeSeconds_ - lastAttractionRaidGameSec_) >= cooldownSec) {
        pendingAttractionRaid_ = true;
        lastAttractionRaidGameSec_ = gameTimeSeconds_;
        ++attractionRaidCount_;
        SpawnWildlife("wild_wolf", { awakener_.position.x + 28.0f, awakener_.position.y, awakener_.position.z });
        EmitEvent("AttractionRaidTriggered", std::to_string(attractionRaidCount_));
    }
}

int SurvivalSession::EvaluateShelterComfort(bool* outEnclosed) const {
    if (outEnclosed) *outEnclosed = false;
    for (const auto& roof : structures_) {
        if (roof.underConstruction) continue;
        const StructureDef* rdef = registry_.FindStructure(roof.structureId);
        if (!rdef || rdef->kind != StructureKind::Roof) continue;
        if (Distance2D(roof.position, awakener_.position) > 4.5f) continue;

        bool openDoor = false;
        int wallOrClosedDoorCount = 0;
        bool hasWarmth = false;
        bool hasBed = false;
        int decorOrStorageCount = 0;

        for (const auto& s : structures_) {
            if (s.underConstruction) continue;
            const StructureDef* sdef = registry_.FindStructure(s.structureId);
            if (!sdef) continue;
            if (Distance2D(s.position, roof.position) > 5.0f) continue;

            if (sdef->kind == StructureKind::Doorway) {
                if (s.doorOpen) {
                    openDoor = true;
                } else {
                    ++wallOrClosedDoorCount;
                }
            } else if (sdef->kind == StructureKind::Wall) {
                ++wallOrClosedDoorCount;
            } else if (sdef->kind == StructureKind::Hearth || sdef->kind == StructureKind::Fireplace) {
                hasWarmth = true;
            } else if (sdef->kind == StructureKind::Bed) {
                hasBed = true;
            } else if (sdef->kind == StructureKind::Storage ||
                       sdef->comfortTag == "Decor" ||
                       sdef->comfortTag == "decor" ||
                       sdef->comfortTag == "Storage" ||
                       sdef->comfortTag == "storage") {
                ++decorOrStorageCount;
            }
        }

        if (!openDoor && wallOrClosedDoorCount >= 4) {
            if (outEnclosed) *outEnclosed = true;
            int comfort = 1;
            if (hasWarmth) comfort = 2;
            if (hasWarmth && hasBed) comfort = 3;
            if (hasWarmth && hasBed && decorOrStorageCount >= 2) comfort = 4;
            return comfort;
        }
    }
    return 0;
}

bool SurvivalSession::CheckLoadBearing(const StructureDef& def, int gx, int gy, int gz) const {
    if (def.supportRequired <= 0) return true;
    for (const auto& s : structures_) {
        const StructureDef* sdef = registry_.FindStructure(s.structureId);
        if (!sdef || sdef->supportProvided < def.supportRequired) continue;
        const int manhattanXY = std::abs(s.gridX - gx) + std::abs(s.gridY - gy);
        if (s.gridZ == gz - 1 && manhattanXY <= 1) {
            return true;
        }
    }
    return false;
}

} // namespace ReclaimedFrontier
