#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiverValleyWorld.generated.h"

class AReclaimedFrontierGameMode;
class UAudioComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UVolumetricCloudComponent;

namespace ReclaimedFrontier {
class SurvivalSession;
struct WorldPosition;
}

USTRUCT()
struct FArchiveBeaconVisual
{
    GENERATED_BODY()

    UPROPERTY()
    FString Id;

    UPROPERTY()
    FString LocationLabel;

    UPROPERTY()
    FVector WorldPosCm = FVector::ZeroVector;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
};

struct FStructureVisualGroup
{
    TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    TArray<TObjectPtr<UStaticMeshComponent>> CropPlants;
    TArray<TObjectPtr<UStaticMeshComponent>> SmokePlanes;
    TArray<FVector> SmokeBaseLocs;
    TObjectPtr<UStaticMeshComponent> RoastRack = nullptr;
    TObjectPtr<UStaticMeshComponent> RoastMeats[2] = { nullptr, nullptr };
    TObjectPtr<UPointLightComponent> Light = nullptr;
    TObjectPtr<UAudioComponent> LoopAudio = nullptr;
    TObjectPtr<UStaticMeshComponent> DoorPanel = nullptr;
};

struct FWildlifeVisualGroup
{
    TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    TArray<FVector> LocalOffsets;
    TArray<FRotator> LocalRots;
    TObjectPtr<UStaticMeshComponent> BodyPart = nullptr;
    TObjectPtr<UStaticMeshComponent> HeadPart = nullptr;
    TObjectPtr<UStaticMeshComponent> LegParts[4] = { nullptr, nullptr, nullptr, nullptr };
    FVector HeadOffset = FVector::ZeroVector;
    FVector LegOffsets[4];
    bool bIsArticulated = false;
    bool bDeadPoseApplied = false;
    FVector PrevLocation = FVector::ZeroVector;
    float CurrentYaw = 0.0f;
    float WalkPhase = 0.0f;
    float IdleTime = 0.0f;
    TArray<TObjectPtr<UStaticMeshComponent>> BloodDrops;
};

struct FWorldDebrisPiece
{
    TObjectPtr<UStaticMeshComponent> Comp = nullptr;
    FVector VelCm = FVector::ZeroVector;
    float AgeSec = 0.0f;
    float MaxAgeSec = 0.9f;
    bool bGrowSplash = false;
};

struct FWorldArrowProjectile
{
    TObjectPtr<UStaticMeshComponent> Comp = nullptr;
    FVector VelCm = FVector::ZeroVector;
    bool bStuck = false;
    bool bCanRetrieve = true;
    float AgeSec = 0.0f;
};

UCLASS()
class RECLAIMEDFRONTIER_API ARiverValleyWorld : public AActor
{
    GENERATED_BODY()

public:
    ARiverValleyWorld();

    virtual void Tick(float DeltaSeconds) override;

    static float GetValleyHeightMeters(float Xm, float Ym);
    static FVector MetersToUE(const ReclaimedFrontier::WorldPosition& Pos);
    static ReclaimedFrontier::WorldPosition UEToMeters(const FVector& PosCm);

    static FVector GetWatchtowerTopPosCm();
    static FVector GetRadioConsolePosCm();
    static FVector GetBridgeGapPosCm();
    static FVector GetBridgeRelicPosCm();

    void UpdateFromSession(const ReclaimedFrontier::SurvivalSession& Session);
    void UpdateRainAnchor(const FVector& PlayerLocCm, bool bIsRaining);

    void TriggerNodeHitEffect(const FString& NodeId, const FVector& HitPosCm, bool bIsWood, bool bFelled);
    void SpawnSplashEffect(const FVector& PosCm);
    void SpawnBloodHitEffect(const FVector& PosCm);
    void SpawnArrowProjectile(const FVector& StartCm, const FVector& AimDir, float PowerFrac);
    bool FindNearestStuckArrow(const FVector& PlayerLocCm, float MaxDistCm, int32& OutIndex) const;
    void CollectStuckArrow(int32 Index);

    UStaticMesh* GetWeaponBowMesh() const { return WeaponBowMesh; }
    UStaticMesh* GetWeaponArrowMesh() const { return WeaponArrowMesh; }
    UStaticMesh* GetWeaponSpearMesh() const { return WeaponSpearMesh; }
    UStaticMesh* GetWaterCanteenMesh() const { return WaterCanteenMesh; }
    UStaticMesh* GetBandageRollMesh() const { return BandageRollMesh; }
    UStaticMesh* GetRoastMeatMesh() const { return RoastMeatMesh; }
    UStaticMesh* GetFelledLogMesh() const { return FelledLogMesh; }

    const TArray<FArchiveBeaconVisual>& GetArchiveBeacons() const { return ArchiveBeacons; }
    int32 GetPineTreeInstanceCount() const;
    int32 GetBoulderInstanceCount() const;
    const UStaticMeshComponent* GetBridgePlankWalkway() const { return BridgePlankWalkway; }
    UStaticMesh* GetPreviewMeshForBlueprint(const FString& BpId, FVector& OutScale, float& OutZOffsetCm) const;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> TerrainMesh;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> WaterRibbon;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> TallConiferHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> MedConiferHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PineTreeHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PineMedHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SaplingHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PineSaplingHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> JacarandaHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> FernHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> BroadleafPlantHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> AnthuriumHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> ForestFlowerHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> GrassHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> BoulderHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> MossRockHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CoastRockHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> FallenLogHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> DryBranchHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> BroadleafTreeHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SecondaryTreeHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> ShrubHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> GrassDetailHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> NettleHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> StumpHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> RootHISM;

    UPROPERTY()
    TObjectPtr<UDirectionalLightComponent> SunLight;

    UPROPERTY()
    TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

    UPROPERTY()
    TObjectPtr<UVolumetricCloudComponent> VolumetricCloud;

    UPROPERTY()
    TObjectPtr<USkyLightComponent> SkyLight;

    UPROPERTY()
    TObjectPtr<UExponentialHeightFogComponent> ValleyFog;

    UPROPERTY()
    TObjectPtr<UPostProcessComponent> PostProcess;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> CryoVaultBeaconLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> WatchtowerLanternLight;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BridgePlankWalkway;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> RelicTarpMesh;

    UPROPERTY()
    TObjectPtr<USceneComponent> RainAnchorRoot;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> RainStreakPlanes;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> DustMotePlanes;

    UPROPERTY()
    TArray<FVector> DustMoteBasePos;

    void BuildForestDustMotes();

    UPROPERTY()
    TArray<TObjectPtr<UAudioComponent>> CreekAudioComps;

    UPROPERTY()
    TArray<FArchiveBeaconVisual> ArchiveBeacons;

    // Basic fallback meshes
    UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> ConeMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> BaseShapeMat;

    // Loaded CC0 photogrammetry meshes
    UPROPERTY() TObjectPtr<UStaticMesh> FirTreeMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FirMedMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FirSaplingMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FernMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> GrassMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> BoulderMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CoastRockMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CliffMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> DeadLogMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CoveredCarMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CoveredCarWheelMesh[4];
    UPROPERTY() TObjectPtr<UStaticMesh> BarrelMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> BarrelStoveMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CeramicPotMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MetalToolboxMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MetalToolboxLidMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MedicalBoxMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MedicalBoxLidMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> HammerMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> HandsawMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> HatchetMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CrowbarMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> LanternMesh;

    // Expanded 3A Forest, Cliffs, Architecture & Survival Props
    UPROPERTY() TObjectPtr<UStaticMesh> IslandTree01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> IslandTree02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> SmallTree02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Shrub02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Shrub03Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> NettleMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Grass02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Stump01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Stump02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PineRootsMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PineTree01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PineMedMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PineSaplingMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> JacarandaMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CalatheaMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> AnthuriumMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PeriwinkleMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RootCluster01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> DeadLog02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> DryBranchesMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RockMoss01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MountainsideMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RockFace01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RockFace02Mesh;

    UPROPERTY() TObjectPtr<UStaticMesh> FortGateMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FortWallThickMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FortWallThin01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FortWallThin03Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FortPierEndMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FortTowerMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RollerShutterMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RollerShutterGraffitiMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> AirductBendMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PipeValveLargeMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PowerBoxMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> SecurityLightMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Barrier01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Barrier02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PierSec01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PierSec02Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PierPlanksMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PierPolesMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> Ladder01Mesh;
    UPROPERTY() TObjectPtr<UStaticMesh> StoneFirePitMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MilitaryCrateMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MilitaryCrateLidMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MilitaryCrateClothMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> AmmoBoxMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PropaneTankMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PlanterBoxMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> MasonryHeaterMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WoodenTableMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> EnamelPotBaseMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> EnamelPotLidMesh;

    // Bespoke Blender 3D Landmarks, Workshop Stations, Log Cabin Kit & Wildlife
    UPROPERTY() TObjectPtr<UStaticMesh> CustomWatchtowerMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomCryoVaultMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomLeanToMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomBloomeryMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomStoneForgeMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomClayKilnMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomRainCollectorMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomCabinFoundationMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomCabinWallMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomCabinWindowMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomCabinDoorwayMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomCabinRoofMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomDeerMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomWolfMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomRabbitMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomBridgeSegmentMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomBridgeBrokenEndMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomBridgeFallenSlabMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomBridgePierMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CustomBridgeCatwalkMesh;

    // Milestone 1 Articulated Wildlife Sub-Meshes & Gameplay Props
    UPROPERTY() TObjectPtr<UStaticMesh> DeerBodyMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> DeerHeadMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> DeerLegMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WolfBodyMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WolfHeadMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WolfLegMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RabbitBodyMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RabbitHeadMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RabbitLegMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WeaponBowMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WeaponArrowMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WeaponSpearMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> CampfireRoastRackMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> RoastMeatMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WaterCanteenMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> BandageRollMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> WoodChipMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> FelledLogMesh;

    // Milestone 2 Micro-POI Hero Meshes (4A & 4B)
    UPROPERTY() TObjectPtr<UStaticMesh> PoiHunterCabinMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PoiMineEntranceMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PoiDownedPylonMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PoiHeliWreckMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PoiBoneAltarMesh;
    UPROPERTY() TObjectPtr<UStaticMesh> PoiRadioConsoleMesh;

    UPROPERTY() TObjectPtr<UPointLightComponent> HeliBeaconLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> RadioBeaconLight;
    UPROPERTY() TObjectPtr<USoundBase> ThunderSound;
    float LightningTimerSec = 14.0f;
    float LightningFlashRemaining = 0.0f;
    float PendingThunderTimer = -1.0f;
    bool bWorldRaining = false;

    // Loaded Master Materials & Material Instances + MPC
    UPROPERTY() TObjectPtr<UMaterialParameterCollection> WeatherMPC;
    UPROPERTY() TObjectPtr<UMaterialInterface> TerrainMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> WaterMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> FlameMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> SmokeMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> DustMoteMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> GhostMasterMat;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RainStreakMat;

    UPROPERTY() TObjectPtr<UMaterialInterface> MI_ConcreteMoss;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_CorrugatedIron;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_TimberPlanks;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_BarkLog;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_LeatherTarp;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_RelicTarp;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_RockCliff;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_GrassGround;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_MeatRaw;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_MeatCooked;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_MeatBurnt;
    UPROPERTY() TObjectPtr<UMaterialInterface> MI_BloodDrop;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BlueprintGhostMID;

    // Audio
    UPROPERTY() TObjectPtr<USoundBase> CreekSound;
    UPROPERTY() TObjectPtr<USoundBase> FireSound;

    UPROPERTY()
    TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> CachedTintMaterials;

    UPROPERTY()
    TMap<FString, TObjectPtr<UStaticMeshComponent>> NodeVisuals;

    TMap<FString, FWildlifeVisualGroup> WildlifeGroups;
    TMap<FString, FStructureVisualGroup> StructureGroups;

    UPROPERTY()
    TMap<FString, FString> StructureDescriptors;

    TMap<FString, float> NodeShakeTimers;
    TMap<FString, float> FellingProgress;
    TArray<FWorldDebrisPiece> ActiveDebris;
    TArray<FWorldArrowProjectile> ActiveArrows;

    float VisualTimeAccum = 0.0f;
    float AmbienceTransformAccum = 0.0f;
    bool bAssetsLoaded = false;

    // OPT-1: Cached atmosphere state to prevent per-0.1s VSM shadow invalidation & SkyLight recaptures
    bool bAtmosphereInitialized = false;
    float LastSunPitch = 999.0f;
    float LastSunYaw = 999.0f;
    float LastSkyRecapturePitch = 999.0f;
    bool bLastNightState = false;
    int32 LastWeatherEnum = -1;

    void LoadAssets();
    UMaterialInstanceDynamic* GetOrCreateTintMaterial(const FLinearColor& Color);
    UStaticMeshComponent* SpawnMeshPart(
        UStaticMesh* Mesh,
        const FVector& LocationCm,
        const FVector& Scale,
        const FRotator& Rotation,
        UMaterialInterface* MatOverride,
        bool bEnableCollision);
    UStaticMeshComponent* SpawnMeshCentered(
        UStaticMesh* Mesh,
        const FVector& GroundPosCm,
        const FVector& Scale,
        const FRotator& Rotation,
        UMaterialInterface* MatOverride,
        bool bEnableCollision);
    UStaticMeshComponent* SpawnBoxPart(
        const FVector& LocationCm,
        const FVector& ScaleUnits,
        const FRotator& Rotation,
        UMaterialInterface* Mat,
        bool bEnableCollision);

    void SpawnCoveredCar(const FVector& LocationCm, const FRotator& Rotation);
    void BuildTerrainAndWater();
    void BuildForestAndRocksHISM();
    void BuildLandmarksAndArchives();
    void BuildRainRig();
    void BuildStructureVisual(const FString& IdStr, const FString& StructId, const FVector& BasePosCm, float YawDeg, bool bGhostMode, FStructureVisualGroup& OutGroup);
    void BuildWildlifeVisual(const FString& SpeciesId, const FVector& BasePosCm, FWildlifeVisualGroup& OutGroup);
    void UpdateAtmosphere(const ReclaimedFrontier::SurvivalSession& Session);
    void SyncDynamicEntities(const ReclaimedFrontier::SurvivalSession& Session);
};
