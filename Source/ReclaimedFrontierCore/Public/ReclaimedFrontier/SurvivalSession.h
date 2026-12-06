#pragma once

#include "ReclaimedFrontier/CoreExport.h"
#include "ReclaimedFrontier/DataRegistry.h"
#include "ReclaimedFrontier/DomainTypes.h"

#include <string>
#include <vector>

namespace ReclaimedFrontier {

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4251)
#endif
class RECLAIMEDFRONTIERCORE_API SurvivalSession {
public:
    explicit SurvivalSession(DataRegistry registry);

    ActionResult WakeFromCryoVault(bool permadeath = false);
    void Tick(float deltaSeconds);

    void SetWeather(WeatherType weather);
    void SetElevationMeters(float meters);
    void SetPlayerPosition(WorldPosition pos);
    void SetCrouching(bool crouching);
    void SetHoldingLitTorch(bool lit);

    ActionResult GatherResource(const std::string& itemId, int count = 1, bool useAxe = false);
    ActionResult GatherWorldNode(const std::string& nodeId);
    ActionResult HitWorldNode(const std::string& nodeId, int hitDamage = 1, bool useAxe = false);
    ActionResult AddItem(const std::string& itemId, int count = 1);
    bool ConsumeStamina(float amount);
    ActionResult ConsumeItem(const std::string& itemId);
    ActionResult DrinkRawWater();
    ActionResult ApplyFallDamage(float heightMeters);
    ActionResult InflictBleeding(float healthDamage);
    ActionResult TriggerDeath();

    ActionResult EquipPack(const std::string& itemId);
    ActionResult UnlockWoodSled();
    ActionResult StoreInSled(const std::string& itemId, int count);
    ActionResult RetrieveFromSled(const std::string& itemId, int count);
    ActionResult CraftRecipe(const std::string& recipeId);
    ActionResult QuickRepairItem(int slotIndex);
    ActionResult UseToolDurability(int slotIndex, int amount);
    ActionResult StartPassiveJob(const std::string& stationPlacedId, const std::string& recipeId);
    ActionResult CollectPassiveOutputs(const std::string& stationPlacedId);

    ActionResult PlaceStructure(
        const std::string& structureId,
        WorldPosition worldPos,
        int gridX,
        int gridY,
        int gridZ,
        const std::string& customId = "",
        float facingYawDeg = 0.0f,
        bool startAsBlueprintGhost = false);
    ActionResult ContributeStructureMaterial(const std::string& placedId);
    ActionResult DismantleStructure(const std::string& placedId);
    ActionResult ToggleDoor(const std::string& placedId, bool open);
    ActionResult RefuelFire(const std::string& placedId, float burnMinutes);
    ActionResult RepairStructure(const std::string& placedId);
    ActionResult StoreRawMeatInRack(const std::string& placedId, int count);
    ActionResult PlaceRawMeatOnFire(const std::string& firePlacedId);
    ActionResult TakeMeatFromFire(const std::string& firePlacedId);

    ActionResult PlantCrop(const std::string& farmPlotId, int slotIdx, const std::string& cropId);
    ActionResult HarvestCrop(const std::string& farmPlotId, int slotIdx);

    ActionResult SpawnWildlife(const std::string& speciesId, WorldPosition pos, const std::string& customId = "");
    ActionResult AttackWildlife(
        const std::string& entityId,
        const std::string& weaponItemId,
        float distanceMeters,
        bool deferDropsForSkinning = false);
    ActionResult SkinWildlifeCarcass(const std::string& entityId);
    ActionResult ApplyWildlifeAttack(const std::string& entityId, bool playerBlocking = false);
    ActionResult RepelWolvesWithTorch();

    ActionResult ClimbWatchtower();
    ActionResult RestoreWatchtowerSignal();
    ActionResult CrossCollapsedBridge();
    ActionResult CollectRelic(const std::string& relicId);
    ActionResult DiscoverArchive(const std::string& archiveId);
    ActionResult AddMapMarker(const std::string& label, WorldPosition pos);
    ActionResult RemoveMapMarker(const std::string& markerId);
    ActionResult RestAndSaveCheckpoint(std::string* outSerializedJson = nullptr);

    const AwakenerState& GetAwakener() const { return awakener_; }
    const DataRegistry& GetRegistry() const { return registry_; }
    WeatherType GetWeather() const { return weather_; }
    float GetElevationMeters() const { return elevationMeters_; }
    double GetGameTimeSeconds() const { return gameTimeSeconds_; }
    bool IsNight() const;
    float GetAmbientTempC() const;
    bool IsPlayerInShelter() const;
    int GetCurrentShelterComfort() const;
    bool IsPositionInSanctuary(WorldPosition pos) const;
    float GetCampAttractionScore() const;
    bool HasPendingAttractionRaid() const { return pendingAttractionRaid_; }
    int GetAttractionRaidCount() const { return attractionRaidCount_; }
    bool HasCrossedBridge() const { return bridgeCrossed_; }
    bool HasClimbedWatchtower() const { return watchtowerClimbed_; }
    bool IsWatchtowerSignalRestored() const { return signalRestored_; }
    const SessionStats& GetStats() const { return stats_; }
    const std::vector<PlacedStructure>& GetStructures() const { return structures_; }
    const std::vector<WildlifeEntity>& GetWildlife() const { return wildlife_; }
    const std::vector<ResourceNode>& GetResourceNodes() const { return resourceNodes_; }
    const std::vector<RelicNode>& GetRelics() const { return relics_; }
    const CartographyState& GetCartography() const { return cartography_; }
    const std::vector<std::string>& GetUnlockedMilestones() const { return unlockedMilestones_; }
    const std::vector<std::string>& GetDiscoveredArchives() const { return discoveredArchives_; }
    const std::vector<PassiveJob>& GetPassiveJobs() const { return passiveJobs_; }
    const std::vector<WorldEvent>& GetEvents() const { return events_; }
    int GetItemCount(const std::string& itemId) const;
    bool HasAffliction(AfflictionType type) const;
    bool HasMilestone(const std::string& id) const;
    bool IsPermadeath() const { return permadeath_; }
    bool IsGameOver() const { return gameOver_; }
    bool HasCheckpoint() const { return !lastCheckpointJson_.empty(); }
    const std::string& GetLastCheckpointJson() const { return lastCheckpointJson_; }
    int GetStateEpoch() const { return stateEpoch_; }

private:
    friend class CheckpointCodec;

    DataRegistry registry_;
    AwakenerState awakener_;
    WeatherType weather_ = WeatherType::Clear;
    float elevationMeters_ = 60.0f;
    double gameTimeSeconds_ = 0.0;
    double lastAttractionRaidGameSec_ = -1e9;
    bool pendingAttractionRaid_ = false;
    int attractionRaidCount_ = 0;
    bool bridgeCrossed_ = false;
    bool watchtowerClimbed_ = false;
    bool signalRestored_ = false;
    bool permadeath_ = false;
    bool gameOver_ = false;
    int nextIdCounter_ = 1;
    int stateEpoch_ = 0;
    SessionStats stats_;
    std::string lastCheckpointJson_;

    std::vector<PlacedStructure> structures_;
    std::vector<WildlifeEntity> wildlife_;
    std::vector<ResourceNode> resourceNodes_;
    std::vector<RelicNode> relics_;
    std::vector<PassiveJob> passiveJobs_;
    CartographyState cartography_;
    std::vector<std::string> unlockedMilestones_;
    std::vector<std::string> discoveredArchives_;
    std::vector<WorldEvent> events_;

    void UnlockMilestone(const std::string& id);
    void EmitEvent(const std::string& code, const std::string& detail);
    void RevealCartographyAround(WorldPosition pos, int tileRadius);
    bool HasLitFireNearPlayer(float radiusMeters = 8.0f) const;
    bool HasStationAvailable(CraftingStation station) const;
    void AddAffliction(AfflictionType type);
    void RemoveAffliction(AfflictionType type);
    void UpdateVitalsAndWeather(float dt);
    void UpdatePassiveJobs(float dt);
    void UpdateItemSpoilage(float dt);
    void UpdateCrops(float dt);
    void UpdateRegrowthAndWildlife(float dt);
    int EvaluateShelterComfort(bool* outEnclosed = nullptr) const;
    bool CheckLoadBearing(const StructureDef& def, int gx, int gy, int gz) const;
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif

} // namespace ReclaimedFrontier
