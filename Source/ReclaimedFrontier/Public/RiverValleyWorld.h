#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReclaimedFrontier/DomainTypes.h"
#include "RiverValleyWorld.generated.h"

class UProceduralMeshComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UPointLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;

namespace ReclaimedFrontier {
class SurvivalSession;
}

USTRUCT()
struct FArchiveBeaconVisual
{
    GENERATED_BODY()

    FString Id;
    FString LocationLabel;
    FVector WorldPosCm = FVector::ZeroVector;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
};

UCLASS()
class RECLAIMEDFRONTIER_API ARiverValleyWorld : public AActor
{
    GENERATED_BODY()

public:
    ARiverValleyWorld();

    // Deterministic heightfield for the 1x1 km River Valley (inputs & output in meters).
    static float GetValleyHeightMeters(float Xm, float Ym);
    static FVector MetersToUE(const ReclaimedFrontier::WorldPosition& Pos);
    static ReclaimedFrontier::WorldPosition UEToMeters(const FVector& PosCm);

    void UpdateFromSession(const ReclaimedFrontier::SurvivalSession& Session);
    const TArray<FArchiveBeaconVisual>& GetArchiveBeacons() const { return ArchiveBeacons; }
    static FVector GetWatchtowerTopPosCm();
    static FVector GetBridgeGapPosCm();
    static FVector GetBridgeRelicPosCm();

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProceduralMeshComponent> TerrainMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> WaterRibbon;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PineTrunkHISM;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PineCanopyLowerHISM;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PineCanopyUpperHISM;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> BoulderHISM;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDirectionalLightComponent> SunLight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkyLightComponent> SkyLight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UExponentialHeightFogComponent> ValleyFog;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> BridgePlankWalkway;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> RelicTarpMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPointLightComponent> CryoVaultBeaconLight;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ConeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PlaneMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseShapeMat;

    UPROPERTY()
    TArray<FArchiveBeaconVisual> ArchiveBeacons;

    TMap<FString, TObjectPtr<UStaticMeshComponent>> NodeVisuals;
    TMap<FString, TObjectPtr<UStaticMeshComponent>> WildlifeVisuals;
    TMap<FString, TObjectPtr<UStaticMeshComponent>> StructureVisuals;
    TMap<FString, TObjectPtr<UPointLightComponent>> FireLights;

    UMaterialInstanceDynamic* CreateTintMaterial(const FLinearColor& Color);
    UStaticMeshComponent* SpawnBoxPart(
        const FString& Name,
        const FVector& LocationCm,
        const FVector& ScaleUnits,
        const FRotator& Rotation,
        UMaterialInterface* Mat,
        bool bEnableCollision);

    void LoadBasicAssets();
    void BuildTerrainAndWater();
    void BuildForestAndRocksHISM();
    void BuildLandmarksAndArchives();
    void UpdateAtmosphere(const ReclaimedFrontier::SurvivalSession& Session);
    void SyncDynamicEntities(const ReclaimedFrontier::SurvivalSession& Session);
};
