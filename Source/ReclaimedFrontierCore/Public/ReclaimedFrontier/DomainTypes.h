#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ReclaimedFrontier {

struct WorldPosition {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

enum class WeatherType : uint8_t {
    Clear = 0,
    Fog,
    Rain,
    ColdSnap
};

enum class StewBuffType : uint8_t {
    None = 0,
    ColdResist,
    CureAccelerate
};

enum class AfflictionType : uint8_t {
    Wet = 0,
    Hypothermia,
    Bleeding,
    Fracture,
    Infection
};

enum class ItemCategory : uint8_t {
    RawMaterial = 0,
    Processed,
    Food,
    Drink,
    Stew,
    Medical,
    Tool,
    Weapon,
    Ammo,
    Gear,
    Relic
};

enum class CraftingStation : uint8_t {
    Hand = 0,
    Campfire,
    Workbench,
    Hearth,
    TanningRack,
    DryingRack,
    CharcoalKiln,
    ClayKiln,
    Smelter,
    Forge
};

enum class StructureTrack : uint8_t {
    FieldBlueprint = 0,
    Modular,
    RelicModular,
    Facility
};

enum class StructureKind : uint8_t {
    LeanTo = 0,
    Campfire,
    Station,
    FishTrap,
    FarmPlot,
    RainCollector,
    Foundation,
    Wall,
    Railing,
    Floor,
    Stairs,
    Doorway,
    Roof,
    Fence,
    Hearth,
    Fireplace,
    Bed,
    Storage
};

struct GlobalTuning {
    float dayLengthRealMinutes = 48.0f;
    float dayRatio = 0.6666667f;
    float hungerFullToWarnMinutes = 72.0f;
    float thirstFullToWarnMinutes = 48.0f;
    float wellFedThreshold = 0.70f;
    float wellFedMaxStaminaBonus = 0.20f;
    float wellFedStaminaRegenBonus = 0.25f;
    float rainSoakMinutes = 1.0f;
    float wetColdHypothermiaMinutes = 10.0f;
    float fireDrySeconds = 15.0f;
    int baseInventorySlots = 12;
    int grassPackSlots = 20;
    int leatherPackSlots = 30;
    int woodSledSlots = 18;
    float fireFullBurnMinutes = 16.0f;
    float shelterSanctuaryRadiusMeters = 25.0f;
    float attractionRaidThreshold = 40.0f;
    float attractionRaidCooldownGameDays = 2.0f;
};

struct IngredientSpec {
    std::string itemId;
    int count = 1;
};

struct ItemDef {
    std::string id;
    std::string name;
    ItemCategory category = ItemCategory::RawMaterial;
    int maxStack = 1;
    float spoilGameDays = 0.0f;
    int maxDurability = 0;
    int tier = 1;
    bool relicGear = false;
    float hungerGain = 0.0f;
    float thirstGain = 0.0f;
    StewBuffType stewBuff = StewBuffType::None;
    float stewDurationSec = 0.0f;
    bool attractsPredators = false;
    std::string repairMat;
    int repairCount = 0;
};

struct ItemStack {
    std::string itemId;
    int count = 0;
    int durability = 0;
    bool damaged = false;
    float ageSec = 0.0f;
};

struct InventorySlot {
    bool occupied = false;
    ItemStack stack;
};

struct RecipeDef {
    std::string id;
    std::string outputItem;
    int outputCount = 1;
    int tier = 1;
    CraftingStation station = CraftingStation::Hand;
    float durationSec = 0.0f;
    bool passive = false;
    std::vector<IngredientSpec> ingredients;
};

struct StructureDef {
    std::string id;
    std::string name;
    StructureTrack track = StructureTrack::FieldBlueprint;
    StructureKind kind = StructureKind::LeanTo;
    int supportProvided = 0;
    int supportRequired = 0;
    bool rainImmune = false;
    bool enablesRest = false;
    std::string comfortTag;
    std::vector<IngredientSpec> costs;
};

struct PlantedCrop {
    bool occupied = false;
    std::string cropId;
    float progress = 0.0f; // 0..1
    bool readyToHarvest = false;
};

struct CookSlot {
    bool occupied = false;
    float cookProgressSec = 0.0f;
    bool cooked = false;
    bool burnt = false;
};

struct PlacedStructure {
    std::string placedId;
    std::string structureId;
    WorldPosition position;
    int gridX = 0;
    int gridY = 0;
    int gridZ = 0;
    float facingYawDeg = 0.0f;
    float durability = 100.0f;
    float maxDurability = 100.0f;
    float fuelRemainingSec = 0.0f;
    bool doorOpen = false;
    bool underConstruction = false;
    int buildStepsCompleted = 0;
    int buildStepsTotal = 0;
    int storedRawMeatCount = 0;
    std::vector<CookSlot> cookSlots;
    std::vector<PlantedCrop> farmSlots;
};

struct CropDef {
    std::string id;
    std::string name;
    float growGameDays = 1.0f;
    float regrowGameDays = 0.0f;
    std::string yieldItem;
    int yieldCount = 1;
    int seedBonusMin = 0;
    int seedBonusMax = 1;
};

struct WildlifeDef {
    std::string id;
    std::string name;
    float maxHealth = 10.0f;
    bool hostile = false;
    bool fearsTorch = false;
    float respawnGameDays = 1.0f;
    std::vector<IngredientSpec> drops;
};

struct WildlifeEntity {
    std::string entityId;
    std::string speciesId;
    WorldPosition position;
    WorldPosition homePosition;
    float health = 10.0f;
    bool alive = true;
    bool alerted = false;
    bool fleeing = false;
    bool wounded = false;
    bool bloodTrailActive = false;
    bool skinned = false;
    float aiStateTimerSec = 0.0f;
    double respawnAtSec = 0.0;
    std::vector<WorldPosition> bloodTrailPoints;
};

struct JournalMilestoneDef {
    std::string id;
    std::string phase;
    std::string title;
    std::string note;
};

struct ArchiveEntryDef {
    std::string id;
    int zone = 1;
    std::string location;
    std::string text;
};

struct MapMarker {
    std::string id;
    std::string label;
    WorldPosition position;
};

struct CartographyState {
    int gridWidth = 20;
    int gridHeight = 20;
    float worldExtentMeters = 1000.0f;
    std::vector<bool> revealedTiles;
    std::vector<MapMarker> markers;
};

struct PassiveJob {
    std::string jobId;
    std::string stationPlacedId;
    std::string recipeId;
    float elapsedSec = 0.0f;
    float durationSec = 0.0f;
    bool completed = false;
    bool collected = false;
};

struct ResourceNode {
    std::string id;
    std::string itemId;
    int yieldCount = 1;
    WorldPosition position;
    bool harvested = false;
    double respawnAtSec = 0.0;
    int hitsRemaining = 1;
    int maxHits = 1;
};

struct SessionStats {
    int treesFelled = 0;
    int wildlifeKilled = 0;
    int structuresBuilt = 0;
    int deathCount = 0;
};

struct RelicNode {
    std::string id;
    std::string itemId;
    WorldPosition position;
    bool collected = false;
    bool requiresBridgeCrossed = false;
};

struct VitalState {
    float health = 100.0f;
    float maxHealth = 100.0f;
    float stamina = 100.0f;
    float maxStamina = 100.0f;
    float hunger = 100.0f;
    float thirst = 100.0f;
    float bodyTempC = 37.0f;
    float ambientTempC = 18.0f;
    float staminaRegenMultiplier = 1.0f;
    float staminaCostMultiplier = 1.0f;
    bool wellFedActive = false;
    float wellRestedRemainingSec = 0.0f;
    int wellRestedComfortLevel = 0;
    float wellRestedColdBonusC = 0.0f;
    float wetProgressSec = 0.0f;
    float dryProgressSec = 0.0f;
    float hypothermiaProgressSec = 0.0f;
    float infectionProgressSec = 0.0f;
};

struct AwakenerState {
    WorldPosition position{0.0f, -200.0f, 0.0f};
    bool crouching = false;
    bool holdingLitTorch = false;
    int slotCount = 12;
    std::vector<InventorySlot> slots;
    bool woodSledUnlocked = false;
    std::vector<InventorySlot> sledSlots;
    float furCoatDurability = 0.0f;
    StewBuffType activeStewBuff = StewBuffType::None;
    float stewBuffRemainingSec = 0.0f;
    VitalState vitals;
    std::vector<AfflictionType> afflictions;
};

struct WorldEvent {
    double timestampSec = 0.0;
    std::string code;
    std::string detail;
};

struct ActionResult {
    bool ok = false;
    std::string reason;
};

} // namespace ReclaimedFrontier
