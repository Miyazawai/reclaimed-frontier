#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiverValleyWorld.generated.h"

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
    TObjectPtr<UPointLightComponent> Light = nullptr;
    TObjectPtr<UAudioComponent> LoopAudio = nullptr;
    TObjectPtr<UStaticMeshComponent> DoorPanel = nullptr;
};

struct FWildlifeVisualGroup
{
    TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    TArray<FVector> LocalOffsets;
    TArray<FRotator> LocalRots;
    TArray<int32> LegIndices;
    FVector PrevLocation = FVector::ZeroVector;
    float CurrentYaw = 0.0f;
    float WalkPhase = 0.0f;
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
    static FVector GetBridgeGapPosCm();
    static FVector GetBridgeRelicPosCm();

    void UpdateFromSession(const ReclaimedFrontier::SurvivalSession& Session);
    void UpdateRainAnchor(const FVector& PlayerLocCm, bool bIsRaining);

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
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SaplingHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> FernHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> GrassHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> BoulderHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CoastRockHISM;

    UPROPERTY()
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> FallenLogHISM;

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

    // Loaded Master Materials & Material Instances + MPC
    UPROPERTY() TObjectPtr<UMaterialParameterCollection> WeatherMPC;
    UPROPERTY() TObjectPtr<UMaterialInterface> TerrainMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> WaterMat;
    UPROPERTY() TObjectPtr<UMaterialInterface> FlameMat;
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

    float VisualTimeAccum = 0.0f;
    bool bAssetsLoaded = false;

    void LoadAssets();
    UMaterialInstanceDynamic* GetOrCreateTintMaterial(const FLinearColor& Color);
    UStaticMeshComponent* SpawnMeshPart(
        UStaticMesh* Mesh,
        const FVector& LocationCm,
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
    void BuildStructureVisual(const FString& IdStr, const FString& StructId, const FVector& BasePosCm, FStructureVisualGroup& OutGroup);
    void BuildWildlifeVisual(const FString& SpeciesId, const FVector& BasePosCm, FWildlifeVisualGroup& OutGroup);
    void UpdateAtmosphere(const ReclaimedFrontier::SurvivalSession& Session);
    void SyncDynamicEntities(const ReclaimedFrontier::SurvivalSession& Session);
};
