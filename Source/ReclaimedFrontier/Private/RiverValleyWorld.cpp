#include "RiverValleyWorld.h"

#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "ReclaimedFrontier/SurvivalSession.h"
#include "Sound/SoundBase.h"

namespace {

template <typename T>
T* SafeLoadAsset(const TCHAR* ObjectPath)
{
    FString ObjStr(ObjectPath);
    FString PkgName = ObjStr;
    int32 DotIdx = INDEX_NONE;
    if (PkgName.FindChar(TEXT('.'), DotIdx))
    {
        PkgName.LeftInline(DotIdx);
    }
    if (!FPackageName::DoesPackageExist(PkgName))
    {
        return nullptr;
    }
    return LoadObject<T>(nullptr, ObjectPath);
}

bool IsAudioAllowed()
{
    return !IsRunningCommandlet() && !FApp::IsUnattended() && GEngine && GEngine->UseSound();
}

void ComputeTransformedBounds(const UStaticMesh* Mesh, const FVector& Scale, const FRotator& Rotation, FVector& OutMin, FVector& OutMax)
{
    const FBox Box = Mesh->GetBoundingBox();
    const FTransform Xform(Rotation, FVector::ZeroVector, Scale);
    OutMin = FVector(FLT_MAX);
    OutMax = FVector(-FLT_MAX);
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector LocalPt(
            (Corner & 1) ? Box.Max.X : Box.Min.X,
            (Corner & 2) ? Box.Max.Y : Box.Min.Y,
            (Corner & 4) ? Box.Max.Z : Box.Min.Z);
        const FVector WorldPt = Xform.TransformPosition(LocalPt);
        OutMin = OutMin.ComponentMin(WorldPt);
        OutMax = OutMax.ComponentMax(WorldPt);
    }
}

void AddCenteredHISMInstance(
    UHierarchicalInstancedStaticMeshComponent* HISM,
    const FVector& GroundPosCm,
    const FVector& Scale,
    const FRotator& Rotation)
{
    if (!HISM) return;
    UStaticMesh* Mesh = HISM->GetStaticMesh();
    if (!Mesh) return;
    FVector MinB, MaxB;
    ComputeTransformedBounds(Mesh, Scale, Rotation, MinB, MaxB);
    const FVector AnchorWorld(0.5f * (MinB.X + MaxB.X), 0.5f * (MinB.Y + MaxB.Y), MinB.Z);
    HISM->AddInstance(FTransform(Rotation, GroundPosCm - AnchorWorld, Scale));
}

} // namespace

ARiverValleyWorld::ARiverValleyWorld()
{
    PrimaryActorTick.bCanEverTick = true;

    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    TerrainMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainMesh"));
    TerrainMesh->SetupAttachment(RootScene);
    TerrainMesh->bUseAsyncCooking = false;
    TerrainMesh->SetCastShadow(true);

    WaterRibbon = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("WaterRibbon"));
    WaterRibbon->SetupAttachment(RootScene);
    WaterRibbon->bUseAsyncCooking = false;
    WaterRibbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WaterRibbon->SetCastShadow(false);

    auto MakeHISM = [this](const TCHAR* Name, float CullMin, float CullMax, bool bCastShadow) {
        UHierarchicalInstancedStaticMeshComponent* Comp = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Name);
        Comp->SetupAttachment(RootScene);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetCullDistances(static_cast<int32>(CullMin), static_cast<int32>(CullMax));
        Comp->SetCastShadow(bCastShadow);
        return Comp;
    };

    TallConiferHISM   = MakeHISM(TEXT("TallConiferHISM"),   18000.0f, 48000.0f, true);
    MedConiferHISM    = MakeHISM(TEXT("MedConiferHISM"),    15000.0f, 44000.0f, true);
    PineTreeHISM      = MakeHISM(TEXT("PineTreeHISM"),      18000.0f, 48000.0f, true);
    PineMedHISM       = MakeHISM(TEXT("PineMedHISM"),       15000.0f, 42000.0f, true);
    BroadleafTreeHISM = MakeHISM(TEXT("BroadleafTreeHISM"), 16000.0f, 44000.0f, true);
    SecondaryTreeHISM = MakeHISM(TEXT("SecondaryTreeHISM"), 13000.0f, 36000.0f, true);
    JacarandaHISM     = MakeHISM(TEXT("JacarandaHISM"),     15000.0f, 40000.0f, true);
    SaplingHISM       = MakeHISM(TEXT("SaplingHISM"),        7000.0f, 18000.0f, false);
    PineSaplingHISM   = MakeHISM(TEXT("PineSaplingHISM"),    7000.0f, 18000.0f, false);
    ShrubHISM         = MakeHISM(TEXT("ShrubHISM"),          5500.0f, 14500.0f, false);
    FernHISM          = MakeHISM(TEXT("FernHISM"),           4500.0f, 11500.0f, false);
    BroadleafPlantHISM= MakeHISM(TEXT("BroadleafPlantHISM"), 4000.0f,  9500.0f, false);
    AnthuriumHISM     = MakeHISM(TEXT("AnthuriumHISM"),      3600.0f,  8500.0f, false);
    ForestFlowerHISM  = MakeHISM(TEXT("ForestFlowerHISM"),   2800.0f,  6200.0f, false);
    GrassHISM         = MakeHISM(TEXT("GrassHISM"),          3000.0f,  7200.0f, false);
    GrassDetailHISM   = MakeHISM(TEXT("GrassDetailHISM"),    3000.0f,  7200.0f, false);
    NettleHISM        = MakeHISM(TEXT("NettleHISM"),         2600.0f,  6400.0f, false);
    BoulderHISM       = MakeHISM(TEXT("BoulderHISM"),       14000.0f, 38000.0f, true);
    MossRockHISM      = MakeHISM(TEXT("MossRockHISM"),       7500.0f, 19000.0f, true);
    CoastRockHISM     = MakeHISM(TEXT("CoastRockHISM"),     16000.0f, 44000.0f, true);
    StumpHISM         = MakeHISM(TEXT("StumpHISM"),          8500.0f, 22000.0f, true);
    RootHISM          = MakeHISM(TEXT("RootHISM"),           5500.0f, 14500.0f, false);
    FallenLogHISM     = MakeHISM(TEXT("FallenLogHISM"),     11000.0f, 28000.0f, true);
    DryBranchHISM     = MakeHISM(TEXT("DryBranchHISM"),      3500.0f,  8000.0f, false);

    SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
    SunLight->SetupAttachment(RootScene);
    SunLight->SetRelativeRotation(FRotator(-22.0f, -38.0f, 0.0f));
    SunLight->Intensity = 9.2f;
    SunLight->bAtmosphereSunLight = true;
    SunLight->SetVolumetricScatteringIntensity(2.15f);
    SunLight->bEnableLightShaftOcclusion = true;
    SunLight->bEnableLightShaftBloom = true;
    SunLight->BloomScale = 0.24f;
    SunLight->BloomThreshold = 0.62f;

    SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
    SkyAtmosphere->SetupAttachment(RootScene);

    VolumetricCloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("VolumetricCloud"));
    VolumetricCloud->SetupAttachment(RootScene);

    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
    SkyLight->SetupAttachment(RootScene);
    SkyLight->bRealTimeCapture = true;
    SkyLight->Intensity = 1.25f;

    ValleyFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("ValleyFog"));
    ValleyFog->SetupAttachment(RootScene);
    ValleyFog->SetFogDensity(0.0022f);
    ValleyFog->SetFogHeightFalloff(0.062f);
    ValleyFog->SetVolumetricFog(true);
    ValleyFog->SetVolumetricFogScatteringDistribution(0.78f);
    ValleyFog->SetVolumetricFogExtinctionScale(1.25f);

    PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
    PostProcess->SetupAttachment(RootScene);
    PostProcess->bUnbound = true;
    PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
    PostProcess->Settings.AutoExposureMinBrightness = 0.30f;
    PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
    PostProcess->Settings.AutoExposureMaxBrightness = 2.6f;
    PostProcess->Settings.bOverride_BloomIntensity = true;
    PostProcess->Settings.BloomIntensity = 0.24f;
    PostProcess->Settings.bOverride_VignetteIntensity = true;
    PostProcess->Settings.VignetteIntensity = 0.16f;
    PostProcess->Settings.bOverride_ColorSaturation = true;
    PostProcess->Settings.ColorSaturation = FVector4(1.06f, 1.07f, 1.03f, 1.0f);
    PostProcess->Settings.bOverride_ColorContrast = true;
    PostProcess->Settings.ColorContrast = FVector4(1.07f, 1.07f, 1.07f, 1.0f);

    CryoVaultBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CryoVaultBeaconLight"));
    CryoVaultBeaconLight->SetupAttachment(RootScene);
    CryoVaultBeaconLight->SetLightColor(FLinearColor(0.38f, 0.86f, 1.0f));
    CryoVaultBeaconLight->SetIntensity(3600.0f);
    CryoVaultBeaconLight->SetAttenuationRadius(1500.0f);
    CryoVaultBeaconLight->SetCastShadows(false);

    WatchtowerLanternLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("WatchtowerLanternLight"));
    WatchtowerLanternLight->SetupAttachment(RootScene);
    WatchtowerLanternLight->SetLightColor(FLinearColor(1.0f, 0.65f, 0.24f));
    WatchtowerLanternLight->SetIntensity(4500.0f);
    WatchtowerLanternLight->SetAttenuationRadius(1800.0f);
    WatchtowerLanternLight->SetCastShadows(false);

    RainAnchorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RainAnchorRoot"));
    RainAnchorRoot->SetupAttachment(RootScene);
    RainAnchorRoot->SetVisibility(false, true);

    LoadAssets();
}

void ARiverValleyWorld::BeginPlay()
{
    Super::BeginPlay();
    LoadAssets();
    BuildTerrainAndWater();
    BuildForestAndRocksHISM();
    BuildLandmarksAndArchives();
    BuildRainRig();
}

void ARiverValleyWorld::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    VisualTimeAccum += DeltaSeconds;

    for (auto& Pair : StructureGroups)
    {
        if (Pair.Value.Light && Pair.Value.Light->IsVisible())
        {
            const float Flicker = 1.0f + 0.14f * FMath::Sin(VisualTimeAccum * 13.7f + static_cast<float>(GetTypeHash(Pair.Key) % 17));
            Pair.Value.Light->SetIntensity(4200.0f * Flicker);
        }
    }

    if (RainAnchorRoot && RainAnchorRoot->IsVisible())
    {
        for (int32 i = 0; i < RainStreakPlanes.Num(); ++i)
        {
            if (RainStreakPlanes[i])
            {
                FVector Rel = RainStreakPlanes[i]->GetRelativeLocation();
                Rel.Z -= DeltaSeconds * 1650.0f;
                if (Rel.Z < -120.0f) Rel.Z = 420.0f;
                RainStreakPlanes[i]->SetRelativeLocation(Rel);
            }
        }
    }
}

void ARiverValleyWorld::UpdateRainAnchor(const FVector& PlayerLocCm, bool bIsRaining)
{
    if (!RainAnchorRoot) return;
    RainAnchorRoot->SetWorldLocation(PlayerLocCm);
    RainAnchorRoot->SetVisibility(bIsRaining, true);
}

int32 ARiverValleyWorld::GetPineTreeInstanceCount() const
{
    const int32 Tall  = TallConiferHISM ? TallConiferHISM->GetInstanceCount() : 0;
    const int32 Med   = MedConiferHISM  ? MedConiferHISM->GetInstanceCount()  : 0;
    const int32 Pine  = PineTreeHISM    ? PineTreeHISM->GetInstanceCount()    : 0;
    const int32 Pmed  = PineMedHISM     ? PineMedHISM->GetInstanceCount()     : 0;
    return Tall + Med + Pine + Pmed;
}

int32 ARiverValleyWorld::GetBoulderInstanceCount() const
{
    return BoulderHISM ? BoulderHISM->GetInstanceCount() : 0;
}

float ARiverValleyWorld::GetValleyHeightMeters(float Xm, float Ym)
{
    const float CreekCenterY = 12.0f * FMath::Sin(Xm * 0.015f);
    const float DistToCreek = FMath::Abs(Ym - CreekCenterY);
    const float CreekCarve = -4.6f * FMath::Exp(-(DistToCreek * DistToCreek) / (16.0f * 16.0f));

    float Base = 1.2f + 0.008f * FMath::Clamp(Ym + 120.0f, 0.0f, 450.0f);
    Base += 1.6f * FMath::Sin(Xm * 0.018f) * FMath::Cos(Ym * 0.017f);
    Base += 2.2f * FMath::Pow(FMath::Abs(Xm) / 500.0f, 1.8f) * 8.0f;

    // Surrounding canyon basin mountain ridges starting past R = 230m (leaves creek exit channel lower)
    const float BasinDistM = FMath::Sqrt(Xm * Xm + (Ym + 10.0f) * (Ym + 10.0f));
    const float RimAlpha = FMath::Clamp((BasinDistM - 230.0f) / 180.0f, 0.0f, 1.0f);
    const float CreekCorridorMask = FMath::Clamp((DistToCreek - 22.0f) / 28.0f, 0.25f, 1.0f);
    const float RimNoise = 0.78f + 0.22f * FMath::Sin(Xm * 0.025f) * FMath::Cos(Ym * 0.023f);
    const float CanyonRim = 46.0f * (RimAlpha * RimAlpha) * RimNoise * CreekCorridorMask;

    const float Wdx = Xm - (-160.0f);
    const float Wdy = Ym - (-60.0f);
    const float WatchtowerDistSq = Wdx * Wdx + Wdy * Wdy;
    const float WatchtowerRidge = 23.0f * FMath::Exp(-WatchtowerDistSq / (62.0f * 62.0f));

    float Height = Base + CanyonRim + CreekCarve + WatchtowerRidge;

    const float Cdx = Xm;
    const float Cdy = Ym - (-200.0f);
    const float CampAlpha = FMath::Exp(-(Cdx * Cdx + Cdy * Cdy) / (26.0f * 26.0f));
    Height = FMath::Lerp(Height, 2.0f, CampAlpha);

    const float Ndx = Xm - 12.0f;
    const float Ndy = Ym - 180.0f;
    const float NorthAlpha = FMath::Exp(-(Ndx * Ndx + Ndy * Ndy) / (28.0f * 28.0f));
    Height = FMath::Lerp(Height, 3.6f, NorthAlpha);

    return Height;
}

FVector ARiverValleyWorld::MetersToUE(const ReclaimedFrontier::WorldPosition& Pos)
{
    const float GroundZ = (Pos.z != 0.0f) ? Pos.z : GetValleyHeightMeters(Pos.x, Pos.y);
    return FVector(Pos.x * 100.0f, Pos.y * 100.0f, GroundZ * 100.0f);
}

ReclaimedFrontier::WorldPosition ARiverValleyWorld::UEToMeters(const FVector& PosCm)
{
    return { static_cast<float>(PosCm.X / 100.0), static_cast<float>(PosCm.Y / 100.0), static_cast<float>(PosCm.Z / 100.0) };
}

FVector ARiverValleyWorld::GetWatchtowerTopPosCm()
{
    const float GroundM = GetValleyHeightMeters(-160.0f, -60.0f);
    return FVector(-16000.0f, -6000.0f, (GroundM + 10.6f) * 100.0f);
}

FVector ARiverValleyWorld::GetBridgeGapPosCm()
{
    return FVector(0.0f, 3000.0f, 450.0f);
}

FVector ARiverValleyWorld::GetBridgeRelicPosCm()
{
    const float GroundM = GetValleyHeightMeters(0.0f, 180.0f);
    return FVector(0.0f, 18000.0f, (GroundM + 0.8f) * 100.0f);
}

void ARiverValleyWorld::LoadAssets()
{
    if (bAssetsLoaded) return;
    bAssetsLoaded = true;

    CubeMesh     = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    ConeMesh     = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
    SphereMesh   = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    PlaneMesh    = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    BaseShapeMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

    FirTreeMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/fir_tree_01/StaticMeshes/fir_tree_01_a_LOD0.fir_tree_01_a_LOD0"));
    FirMedMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/fir_sapling_medium/StaticMeshes/fir_sapling_medium_a_LOD0.fir_sapling_medium_a_LOD0"));
    FirSaplingMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/fir_sapling/StaticMeshes/fir_sapling_a.fir_sapling_a"));
    FernMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/fern_02/StaticMeshes/fern_02_b.fern_02_b"));
    GrassMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/grass_medium_01/StaticMeshes/grass_medium_01_small_a_LOD0.grass_medium_01_small_a_LOD0"));
    BoulderMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/boulder_01/StaticMeshes/boulder_01.boulder_01"));
    CoastRockMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/coast_land_rocks_02/StaticMeshes/coast_land_rocks_02.coast_land_rocks_02"));
    CliffMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/coastal_cliff_01/StaticMeshes/coastal_cliff_01.coastal_cliff_01"));
    DeadLogMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/dead_tree_trunk/StaticMeshes/dead_tree_trunk.dead_tree_trunk"));
    CoveredCarMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/covered_car/StaticMeshes/covered_car.covered_car"));
    CoveredCarWheelMesh[0] = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/covered_car/StaticMeshes/covered_car_wheel_01.covered_car_wheel_01"));
    CoveredCarWheelMesh[1] = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/covered_car/StaticMeshes/covered_car_wheel_02.covered_car_wheel_02"));
    CoveredCarWheelMesh[2] = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/covered_car/StaticMeshes/covered_car_wheel_03.covered_car_wheel_03"));
    CoveredCarWheelMesh[3] = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/covered_car/StaticMeshes/covered_car_wheel_04.covered_car_wheel_04"));
    BarrelMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/barrel_03/StaticMeshes/barrel_03.barrel_03"));
    BarrelStoveMesh    = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/barrel_stove/StaticMeshes/barrel_stove.barrel_stove"));
    CeramicPotMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/ceramic_pot/StaticMeshes/ceramic_pot.ceramic_pot"));
    MetalToolboxMesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/metal_toolbox/StaticMeshes/metal_toolbox.metal_toolbox"));
    MetalToolboxLidMesh = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/metal_toolbox/StaticMeshes/metal_toolbox_lid.metal_toolbox_lid"));
    MedicalBoxMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/medical_box/StaticMeshes/medical_box.medical_box"));
    MedicalBoxLidMesh  = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/medical_box/StaticMeshes/medical_box_lid.medical_box_lid"));
    HammerMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/cross_pein_hammer/StaticMeshes/cross_pein_hammer.cross_pein_hammer"));
    HandsawMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/handsaw_wood/StaticMeshes/handsaw_wood.handsaw_wood"));
    HatchetMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/hatchet/hatchet_2k/StaticMeshes/hatchet_2k.hatchet_2k"));
    CrowbarMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/crowbar_01/crowbar_01_2k/StaticMeshes/crowbar_01_2k.crowbar_01_2k"));
    LanternMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Lantern_01/Lantern_01_2k/StaticMeshes/Lantern_01.Lantern_01"));

    // Expanded 3A Forest, Canyon Cliffs, Fort, Pier & Homestead Assets
    IslandTree01Mesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/island_tree_01/island_tree_01_2k/StaticMeshes/island_tree_01_2k.island_tree_01_2k"));
    IslandTree02Mesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/island_tree_02/island_tree_02_2k/StaticMeshes/island_tree_02_2k.island_tree_02_2k"));
    SmallTree02Mesh    = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/tree_small_02/tree_small_02_2k/StaticMeshes/tree_small_02_2k.tree_small_02_2k"));
    Shrub02Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/shrub_02/shrub_02_2k/StaticMeshes/shrub_02_b.shrub_02_b"));
    Shrub03Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/shrub_03/shrub_03_2k/StaticMeshes/shrub_03_a.shrub_03_a"));
    NettleMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/nettle_plant/nettle_plant_2k/StaticMeshes/nettle_plant_tall_a_LOD0.nettle_plant_tall_a_LOD0"));
    Grass02Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/grass_medium_02/grass_medium_02_2k/StaticMeshes/grass_medium_02_a.grass_medium_02_a"));
    Stump01Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/tree_stump_01/tree_stump_01_2k/StaticMeshes/tree_stump_01_2k.tree_stump_01_2k"));
    Stump02Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/tree_stump_02/tree_stump_02_2k/StaticMeshes/tree_stump_02_2k.tree_stump_02_2k"));
    PineRootsMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/pine_roots/pine_roots_2k/StaticMeshes/pine_roots_b.pine_roots_b"));
    PineTree01Mesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/pine_tree_01/pine_tree_01_2k/StaticMeshes/pine_tree_01_b_LOD0.pine_tree_01_b_LOD0"));
    PineMedMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/pine_sapling_medium/pine_sapling_medium_2k/StaticMeshes/pine_sapling_medium_a_LOD0.pine_sapling_medium_a_LOD0"));
    PineSaplingMesh    = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/pine_sapling_small/pine_sapling_small_2k/StaticMeshes/pine_sapling_small_a.pine_sapling_small_a"));
    JacarandaMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/jacaranda_tree/jacaranda_tree_2k/StaticMeshes/jacaranda_tree_2k.jacaranda_tree_2k"));
    CalatheaMesh       = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/calathea_orbifolia_01/calathea_orbifolia_01_2k/StaticMeshes/calathea_orbifolia_01_b.calathea_orbifolia_01_b"));
    AnthuriumMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/anthurium_botany_01/anthurium_botany_01_2k/StaticMeshes/anthurium_botany_01_b.anthurium_botany_01_b"));
    PeriwinkleMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/periwinkle_plant/periwinkle_plant_2k/StaticMeshes/periwinkle_plant_03_LOD0.periwinkle_plant_03_LOD0"));
    RootCluster01Mesh  = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/root_cluster_01/root_cluster_01_2k/StaticMeshes/root_cluster_01_2k.root_cluster_01_2k"));
    DeadLog02Mesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/dead_tree_trunk_02/dead_tree_trunk_02_2k/StaticMeshes/dead_tree_trunk_02_2k.dead_tree_trunk_02_2k"));
    DryBranchesMesh    = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/dry_branches_medium_01/dry_branches_medium_01_2k/StaticMeshes/dry_branches_medium_01_b.dry_branches_medium_01_b"));
    RockMoss01Mesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/rock_moss_set_01/rock_moss_set_01_2k/StaticMeshes/rock_moss_set_01_rock02.rock_moss_set_01_rock02"));
    MountainsideMesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/mountainside/mountainside_2k/StaticMeshes/mountainside_2k.mountainside_2k"));
    RockFace01Mesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/rock_face_01/rock_face_01_2k/StaticMeshes/rock_face_01_2k.rock_face_01_2k"));
    RockFace02Mesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/rock_face_02/rock_face_02_2k/StaticMeshes/rock_face_02_2k.rock_face_02_2k"));

    FortGateMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_fort_01/modular_fort_01_2k/StaticMeshes/modular_fort_01_wall_thin_gate_01.modular_fort_01_wall_thin_gate_01"));
    FortWallThickMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_fort_01/modular_fort_01_2k/StaticMeshes/modular_fort_01_wall_thick_straight_01.modular_fort_01_wall_thick_straight_01"));
    FortWallThin01Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_fort_01/modular_fort_01_2k/StaticMeshes/modular_fort_01_wall_thin_straight_01.modular_fort_01_wall_thin_straight_01"));
    FortWallThin03Mesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_fort_01/modular_fort_01_2k/StaticMeshes/modular_fort_01_wall_thin_straight_03.modular_fort_01_wall_thin_straight_03"));
    FortPierEndMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_fort_01/modular_fort_01_2k/StaticMeshes/modular_fort_01_wall_thick_end_01.modular_fort_01_wall_thick_end_01"));
    FortTowerMesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_fort_01/modular_fort_01_2k/StaticMeshes/modular_fort_01_tower_round.modular_fort_01_tower_round"));
    RollerShutterMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/rollershutter_door/rollershutter_door_2k/StaticMeshes/rollershutter_door.rollershutter_door"));
    RollerShutterGraffitiMesh = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/rollershutter_door/rollershutter_door_2k/StaticMeshes/rollershutter_door_graffiti.rollershutter_door_graffiti"));
    AirductBendMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_airduct_rectangular_01/modular_airduct_rectangular_01_2k/StaticMeshes/modular_airduct_rectangular_01_bend_01.modular_airduct_rectangular_01_bend_01"));
    PipeValveLargeMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_pipes/modular_pipes_2k/StaticMeshes/pipe_valve_large_metal.pipe_valve_large_metal"));
    PowerBoxMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/power_box_01/power_box_01_2k/StaticMeshes/power_box_01_box.power_box_01_box"));
    SecurityLightMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/security_light/security_light_2k/StaticMeshes/security_light.security_light"));
    Barrier01Mesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/concrete_road_barrier/concrete_road_barrier_2k/StaticMeshes/concrete_road_barrier_2k.concrete_road_barrier_2k"));
    Barrier02Mesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/concrete_road_barrier_02/concrete_road_barrier_02_2k/StaticMeshes/concrete_road_barrier_02_2k.concrete_road_barrier_02_2k"));
    PierSec01Mesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_wooden_pier/modular_wooden_pier_2k/StaticMeshes/modular_wooden_pier_section_01.modular_wooden_pier_section_01"));
    PierSec02Mesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_wooden_pier/modular_wooden_pier_2k/StaticMeshes/modular_wooden_pier_section_02.modular_wooden_pier_section_02"));
    PierPlanksMesh            = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_wooden_pier/modular_wooden_pier_2k/StaticMeshes/modular_wooden_pier_planks.modular_wooden_pier_planks"));
    PierPolesMesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/modular_wooden_pier/modular_wooden_pier_2k/StaticMeshes/modular_wooden_pier_poles.modular_wooden_pier_poles"));
    Ladder01Mesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/ladder_sectioned_01/ladder_sectioned_01_2k/StaticMeshes/ladder_section_01.ladder_section_01"));
    StoneFirePitMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/stone_fire_pit/stone_fire_pit_2k/StaticMeshes/stone_fire_pit_2k.stone_fire_pit_2k"));
    MilitaryCrateMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/old_military_crate/old_military_crate_2k/StaticMeshes/old_military_crate_a.old_military_crate_a"));
    MilitaryCrateLidMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/old_military_crate/old_military_crate_2k/StaticMeshes/old_military_crate_lid_a.old_military_crate_lid_a"));
    MilitaryCrateClothMesh    = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/old_military_crate/old_military_crate_2k/StaticMeshes/old_military_crate_cloth_a.old_military_crate_cloth_a"));
    AmmoBoxMesh               = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/ammo_box/ammo_box_2k/StaticMeshes/ammo_box.ammo_box"));
    PropaneTankMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/propane_tank/propane_tank_2k/StaticMeshes/propane_tank_2k.propane_tank_2k"));
    PlanterBoxMesh            = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/planter_box_01/planter_box_01_2k/StaticMeshes/planter_box_01_2k.planter_box_01_2k"));
    MasonryHeaterMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/scandinavian_masonry_heater/scandinavian_masonry_heater_2k/StaticMeshes/scandinavian_masonry_heater_2k.scandinavian_masonry_heater_2k"));
    WoodenTableMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/WoodenTable_01/WoodenTable_01_2k/StaticMeshes/WoodenTable_01_2k.WoodenTable_01_2k"));
    EnamelPotBaseMesh         = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/pot_enamel_01/pot_enamel_01_2k/StaticMeshes/pot_enamel_01_base.pot_enamel_01_base"));
    EnamelPotLidMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/pot_enamel_01/pot_enamel_01_2k/StaticMeshes/pot_enamel_01_lid.pot_enamel_01_lid"));

    WeatherMPC         = SafeLoadAsset<UMaterialParameterCollection>(TEXT("/Game/Assets/Materials/MPC_Weather.MPC_Weather"));
    TerrainMat         = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_RiverValley_Terrain.M_RiverValley_Terrain"));
    WaterMat           = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_RiverWater_Flowing.M_RiverWater_Flowing"));
    FlameMat           = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_FlameEmissive.M_FlameEmissive"));
    GhostMasterMat     = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_BuildGhost.M_BuildGhost"));

    MI_ConcreteMoss    = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_ConcreteMoss.MI_ConcreteMoss"));
    MI_CorrugatedIron  = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_CorrugatedIron.MI_CorrugatedIron"));
    MI_TimberPlanks    = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_TimberPlanks.MI_TimberPlanks"));
    MI_BarkLog         = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_BarkLog.MI_BarkLog"));
    MI_LeatherTarp     = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_LeatherTarp.MI_LeatherTarp"));
    MI_RelicTarp       = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_RelicTarp.MI_RelicTarp"));
    MI_RockCliff       = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_RockCliff.MI_RockCliff"));
    MI_GrassGround     = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/MI_GrassGround.MI_GrassGround"));

    CreekSound         = SafeLoadAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_CreekFlow.SFX_CreekFlow"));
    FireSound          = SafeLoadAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_CampfireCrackle.SFX_CampfireCrackle"));

    if (GhostMasterMat)
    {
        RainStreakMat = UMaterialInstanceDynamic::Create(GhostMasterMat, this);
        if (RainStreakMat)
        {
            RainStreakMat->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(0.70f, 0.82f, 0.94f, 1.0f));
            RainStreakMat->SetScalarParameterValue(TEXT("Opacity"), 0.16f);
        }
    }

    UE_LOG(LogTemp, Display, TEXT("[RF_WORLD] 3A Assets loaded: TerrainMat=%d WaterMat=%d FirMed=%d IslandTree=%d Shrub=%d FortGate=%d Pier=%d FirePit=%d"),
        TerrainMat != nullptr ? 1 : 0,
        WaterMat != nullptr ? 1 : 0,
        FirMedMesh != nullptr ? 1 : 0,
        IslandTree01Mesh != nullptr ? 1 : 0,
        Shrub02Mesh != nullptr ? 1 : 0,
        FortGateMesh != nullptr ? 1 : 0,
        PierPlanksMesh != nullptr ? 1 : 0,
        StoneFirePitMesh != nullptr ? 1 : 0);
}

UMaterialInstanceDynamic* ARiverValleyWorld::GetOrCreateTintMaterial(const FLinearColor& Color)
{
    if (!BaseShapeMat) return nullptr;
    const uint32 Key = Color.ToFColor(false).DWColor();
    if (TObjectPtr<UMaterialInstanceDynamic>* Existing = CachedTintMaterials.Find(Key); Existing && *Existing)
    {
        return *Existing;
    }
    UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (Mid)
    {
        Mid->SetVectorParameterValue(TEXT("Color"), Color);
        CachedTintMaterials.Add(Key, Mid);
    }
    return Mid;
}

UStaticMeshComponent* ARiverValleyWorld::SpawnMeshPart(
    UStaticMesh* Mesh,
    const FVector& LocationCm,
    const FVector& Scale,
    const FRotator& Rotation,
    UMaterialInterface* MatOverride,
    bool bEnableCollision)
{
    UStaticMesh* Chosen = Mesh ? Mesh : SphereMesh.Get();
    if (!Chosen) return nullptr;

    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, NAME_None);
    if (!Comp) return nullptr;
    Comp->SetStaticMesh(Chosen);
    Comp->SetWorldLocationAndRotation(LocationCm, Rotation);
    Comp->SetWorldScale3D(Scale);
    if (MatOverride) Comp->SetMaterial(0, MatOverride);
    Comp->SetCollisionProfileName(bEnableCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
    Comp->SetCollisionEnabled(bEnableCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    Comp->RegisterComponent();
    Comp->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
    return Comp;
}

UStaticMeshComponent* ARiverValleyWorld::SpawnMeshCentered(
    UStaticMesh* Mesh,
    const FVector& GroundPosCm,
    const FVector& Scale,
    const FRotator& Rotation,
    UMaterialInterface* MatOverride,
    bool bEnableCollision)
{
    UStaticMesh* Chosen = Mesh ? Mesh : SphereMesh.Get();
    if (!Chosen) return nullptr;

    FVector MinB, MaxB;
    ComputeTransformedBounds(Chosen, Scale, Rotation, MinB, MaxB);
    const FVector AnchorWorld(0.5f * (MinB.X + MaxB.X), 0.5f * (MinB.Y + MaxB.Y), MinB.Z);
    return SpawnMeshPart(Chosen, GroundPosCm - AnchorWorld, Scale, Rotation, MatOverride, bEnableCollision);
}

UStaticMeshComponent* ARiverValleyWorld::SpawnBoxPart(
    const FVector& LocationCm,
    const FVector& ScaleUnits,
    const FRotator& Rotation,
    UMaterialInterface* Mat,
    bool bEnableCollision)
{
    // Legacy compatibility wrapper backed by PierPlanksMesh or Rock/Barrel instead of raw Cube when possible
    return SpawnMeshPart(PierPlanksMesh ? PierPlanksMesh.Get() : SphereMesh.Get(), LocationCm, ScaleUnits, Rotation, Mat, bEnableCollision);
}

void ARiverValleyWorld::SpawnCoveredCar(const FVector& LocationCm, const FRotator& Rotation)
{
    if (!CoveredCarMesh) return;
    SpawnMeshPart(CoveredCarMesh, LocationCm, FVector(1.0f), Rotation, nullptr, true);
    for (int32 w = 0; w < 4; ++w)
    {
        if (CoveredCarWheelMesh[w])
        {
            SpawnMeshPart(CoveredCarWheelMesh[w], LocationCm, FVector(1.0f), Rotation, nullptr, false);
        }
    }
}

void ARiverValleyWorld::BuildTerrainAndWater()
{
    if (!TerrainMesh) return;

    constexpr int32 GridN = 200;
    constexpr float HalfExtentM = 500.0f;
    constexpr float StepM = (HalfExtentM * 2.0f) / GridN;

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    const int32 VertCount = (GridN + 1) * (GridN + 1);
    Vertices.Reserve(VertCount);
    Normals.Reserve(VertCount);
    UVs.Reserve(VertCount);
    VertexColors.Reserve(VertCount);
    Tangents.Reserve(VertCount);
    Triangles.Reserve(GridN * GridN * 6);

    for (int32 iy = 0; iy <= GridN; ++iy)
    {
        const float Ym = -HalfExtentM + iy * StepM;
        for (int32 ix = 0; ix <= GridN; ++ix)
        {
            const float Xm = -HalfExtentM + ix * StepM;
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            Vertices.Add(FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f));
            UVs.Add(FVector2D(static_cast<float>(ix) / GridN, static_cast<float>(iy) / GridN));

            const float Hdx = (GetValleyHeightMeters(Xm + 1.5f, Ym) - GetValleyHeightMeters(Xm - 1.5f, Ym)) / 3.0f;
            const float Hdy = (GetValleyHeightMeters(Xm, Ym + 1.5f) - GetValleyHeightMeters(Xm, Ym - 1.5f)) / 3.0f;
            const FVector Nrm = FVector(-Hdx, -Hdy, 1.0f).GetSafeNormal();
            Normals.Add(Nrm);
            Tangents.Add(FProcMeshTangent(FVector(1.0f, 0.0f, Hdx).GetSafeNormal(), false));
            VertexColors.Add(FLinearColor::White);
        }
    }

    for (int32 iy = 0; iy < GridN; ++iy)
    {
        for (int32 ix = 0; ix < GridN; ++ix)
        {
            const int32 V00 = iy * (GridN + 1) + ix;
            const int32 V10 = V00 + 1;
            const int32 V01 = V00 + (GridN + 1);
            const int32 V11 = V01 + 1;

            Triangles.Add(V00);
            Triangles.Add(V01);
            Triangles.Add(V11);
            Triangles.Add(V00);
            Triangles.Add(V11);
            Triangles.Add(V10);
        }
    }

    TerrainMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, true);
    TerrainMesh->SetMaterial(0, TerrainMat ? TerrainMat.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.14f, 0.25f, 0.11f))));

    // Flowing SingleLayerWater creek ribbon across valley
    if (WaterRibbon)
    {
        constexpr int32 SegX = 180;
        constexpr int32 SegY = 4;
        constexpr float CreekHalfWidthM = 22.0f;

        TArray<FVector> WVerts;
        TArray<int32> WTris;
        TArray<FVector> WNorms;
        TArray<FVector2D> WUVs;
        TArray<FLinearColor> WCols;
        TArray<FProcMeshTangent> WTans;

        for (int32 ix = 0; ix <= SegX; ++ix)
        {
            const float AlphaX = static_cast<float>(ix) / SegX;
            const float Xm = FMath::Lerp(-HalfExtentM, HalfExtentM, AlphaX);
            const float CenterY = 12.0f * FMath::Sin(Xm * 0.015f);

            for (int32 iy = 0; iy <= SegY; ++iy)
            {
                const float AlphaY = static_cast<float>(iy) / SegY;
                const float Ym = CenterY + FMath::Lerp(-CreekHalfWidthM, CreekHalfWidthM, AlphaY);
                WVerts.Add(FVector(Xm * 100.0f, Ym * 100.0f, -15.0f));
                WNorms.Add(FVector::UpVector);
                WUVs.Add(FVector2D(AlphaX, AlphaY));
                WCols.Add(FLinearColor::White);
                WTans.Add(FProcMeshTangent(1.0f, 0.0f, 0.0f));
            }
        }

        for (int32 ix = 0; ix < SegX; ++ix)
        {
            for (int32 iy = 0; iy < SegY; ++iy)
            {
                const int32 V00 = ix * (SegY + 1) + iy;
                const int32 V01 = V00 + 1;
                const int32 V10 = V00 + (SegY + 1);
                const int32 V11 = V10 + 1;

                WTris.Add(V00);
                WTris.Add(V01);
                WTris.Add(V11);
                WTris.Add(V00);
                WTris.Add(V11);
                WTris.Add(V10);
            }
        }

        WaterRibbon->CreateMeshSection_LinearColor(0, WVerts, WTris, WNorms, WUVs, WCols, WTans, false);
        WaterRibbon->SetMaterial(0, WaterMat ? WaterMat.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.06f, 0.26f, 0.34f))));
    }

    if (CreekSound && IsAudioAllowed())
    {
        const float CreekXs[3] = { -11000.0f, 0.0f, 11000.0f };
        for (float Cx : CreekXs)
        {
            const float Cy = 1200.0f * FMath::Sin((Cx / 100.0f) * 0.015f);
            UAudioComponent* Audio = NewObject<UAudioComponent>(this, NAME_None);
            if (Audio)
            {
                Audio->SetSound(CreekSound);
                Audio->SetWorldLocation(FVector(Cx, Cy, -60.0f));
                Audio->SetVolumeMultiplier(0.45f);
                Audio->bOverrideAttenuation = true;
                Audio->AttenuationOverrides.FalloffDistance = 4200.0f;
                Audio->RegisterComponent();
                Audio->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
                Audio->Play();
                CreekAudioComps.Add(Audio);
            }
        }
    }
}

void ARiverValleyWorld::BuildForestAndRocksHISM()
{
    if (FirTreeMesh)       TallConiferHISM->SetStaticMesh(FirTreeMesh);
    else if (FirMedMesh)   TallConiferHISM->SetStaticMesh(FirMedMesh);
    else if (ConeMesh)     TallConiferHISM->SetStaticMesh(ConeMesh);

    if (FirMedMesh)        MedConiferHISM->SetStaticMesh(FirMedMesh);
    else if (ConeMesh)     MedConiferHISM->SetStaticMesh(ConeMesh);

    if (PineTree01Mesh)    PineTreeHISM->SetStaticMesh(PineTree01Mesh);
    else if (FirTreeMesh)  PineTreeHISM->SetStaticMesh(FirTreeMesh);

    if (PineMedMesh)       PineMedHISM->SetStaticMesh(PineMedMesh);
    else if (FirMedMesh)   PineMedHISM->SetStaticMesh(FirMedMesh);

    if (IslandTree01Mesh)  BroadleafTreeHISM->SetStaticMesh(IslandTree01Mesh);
    else if (FirTreeMesh)  BroadleafTreeHISM->SetStaticMesh(FirTreeMesh);

    if (SmallTree02Mesh)   SecondaryTreeHISM->SetStaticMesh(SmallTree02Mesh);
    else if (IslandTree02Mesh) SecondaryTreeHISM->SetStaticMesh(IslandTree02Mesh);
    else if (FirMedMesh)   SecondaryTreeHISM->SetStaticMesh(FirMedMesh);

    if (JacarandaMesh)     JacarandaHISM->SetStaticMesh(JacarandaMesh);
    if (FirSaplingMesh)    SaplingHISM->SetStaticMesh(FirSaplingMesh);
    if (PineSaplingMesh)   PineSaplingHISM->SetStaticMesh(PineSaplingMesh);
    if (Shrub02Mesh)       ShrubHISM->SetStaticMesh(Shrub02Mesh);
    if (FernMesh)          FernHISM->SetStaticMesh(FernMesh);
    if (CalatheaMesh)      BroadleafPlantHISM->SetStaticMesh(CalatheaMesh);
    if (AnthuriumMesh)     AnthuriumHISM->SetStaticMesh(AnthuriumMesh);
    if (PeriwinkleMesh)    ForestFlowerHISM->SetStaticMesh(PeriwinkleMesh);
    if (GrassMesh)         GrassHISM->SetStaticMesh(GrassMesh);
    if (Grass02Mesh)       GrassDetailHISM->SetStaticMesh(Grass02Mesh);
    if (NettleMesh)        NettleHISM->SetStaticMesh(NettleMesh);
    if (BoulderMesh)       BoulderHISM->SetStaticMesh(BoulderMesh);
    else if (SphereMesh)   BoulderHISM->SetStaticMesh(SphereMesh);
    if (RockMoss01Mesh)    MossRockHISM->SetStaticMesh(RockMoss01Mesh);
    if (CoastRockMesh)     CoastRockHISM->SetStaticMesh(CoastRockMesh);
    if (Stump01Mesh)       StumpHISM->SetStaticMesh(Stump01Mesh);
    if (RootCluster01Mesh) RootHISM->SetStaticMesh(RootCluster01Mesh);
    else if (PineRootsMesh)RootHISM->SetStaticMesh(PineRootsMesh);
    if (DeadLog02Mesh)     FallenLogHISM->SetStaticMesh(DeadLog02Mesh);
    else if (DeadLogMesh)  FallenLogHISM->SetStaticMesh(DeadLogMesh);
    if (DryBranchesMesh)   DryBranchHISM->SetStaticMesh(DryBranchesMesh);

    FRandomStream Rng(20260401);

    auto IsBlockedClearing = [](float Xm, float Ym, float MinCreekClearM = 12.5f) {
        // Water channel
        const float CreekY = 12.0f * FMath::Sin(Xm * 0.015f);
        if (FMath::Abs(Ym - CreekY) < MinCreekClearM) return true;
        // Cryo-Vault compound + camera pockets
        if (FMath::Sqrt(Xm * Xm + (Ym + 204.0f) * (Ym + 204.0f)) < 13.5f) return true;
        if (FMath::Sqrt((Xm - 9.0f) * (Xm - 9.0f) + (Ym + 188.0f) * (Ym + 188.0f)) < 8.5f) return true;
        if (FMath::Sqrt((Xm + 19.0f) * (Xm + 19.0f) + (Ym + 220.0f) * (Ym + 220.0f)) < 6.5f) return true;
        // Watchtower ridge deck + showcase camera pocket
        if (FMath::Sqrt((Xm + 160.0f) * (Xm + 160.0f) + (Ym + 60.0f) * (Ym + 60.0f)) < 16.0f) return true;
        if (FMath::Sqrt((Xm + 178.0f) * (Xm + 178.0f) + (Ym + 82.0f) * (Ym + 82.0f)) < 9.0f) return true;
        // Creek showcase camera & bridge showcase camera pockets
        if (FMath::Sqrt((Xm + 41.0f) * (Xm + 41.0f) + (Ym + 13.5f) * (Ym + 13.5f)) < 8.5f) return true;
        if (FMath::Sqrt((Xm + 16.5f) * (Xm + 16.5f) + (Ym + 10.5f) * (Ym + 10.5f)) < 7.5f) return true;
        // Collapsed highway corridor & North Homestead clearing + camera pocket
        if (FMath::Abs(Xm) < 10.5f && Ym > -52.0f && Ym < 198.0f) return true;
        if (FMath::Sqrt((Xm - 24.0f) * (Xm - 24.0f) + (Ym - 181.0f) * (Ym - 181.0f)) < 13.5f) return true;
        if (FMath::Sqrt((Xm - 11.0f) * (Xm - 11.0f) + (Ym - 163.0f) * (Ym - 163.0f)) < 7.0f) return true;
        return false;
    };

    auto ScatterCanopyRing = [&](UHierarchicalInstancedStaticMeshComponent* Comp, int32 Count,
                                 float InnerShare, float ScaleMin, float ScaleMax, float SinkCm,
                                 bool bDenseSkyline = false) {
        if (!Comp || !Comp->GetStaticMesh()) return;
        for (int32 i = 0; i < Count; ++i)
        {
            float Xm = 0.0f, Ym = 0.0f;
            if (bDenseSkyline && (i % 3 == 0))
            {
                // Continuous 360-degree mountain ridge forest wall so zero bald skylines exist
                const float Ang = Rng.FRandRange(0.0f, 2.0f * PI);
                const float Rad = Rng.FRandRange(195.0f, 465.0f);
                Xm = FMath::Cos(Ang) * Rad;
                Ym = FMath::Sin(Ang) * Rad - 10.0f;
            }
            else if (i < static_cast<int32>(Count * InnerShare))
            {
                // Tight primeval forest belt framing clearings & stream banks (within R = 14m..225m)
                Xm = Rng.FRandRange(-215.0f, 215.0f);
                Ym = Rng.FRandRange(-265.0f, 245.0f);
            }
            else
            {
                Xm = Rng.FRandRange(-455.0f, 455.0f);
                Ym = Rng.FRandRange(-455.0f, 455.0f);
            }

            const float Zm = GetValleyHeightMeters(Xm, Ym);
            if (Zm < -0.10f || IsBlockedClearing(Xm, Ym, 12.0f)) continue;

            const float S = Rng.FRandRange(ScaleMin, ScaleMax);
            const FRotator Rot(Rng.FRandRange(-2.5f, 2.5f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-2.5f, 2.5f));
            AddCenteredHISMInstance(Comp, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - SinkCm), FVector(S), Rot);
        }
    };

    // 1. Dense Multi-Story Primeval Forest Canopy (~6,700 trees covering slopes, clearings & 360 skyline)
    ScatterCanopyRing(TallConiferHISM,   1250, 0.36f, 0.90f, 1.48f, 16.0f, true);
    ScatterCanopyRing(PineTreeHISM,      1150, 0.36f, 0.90f, 1.52f, 16.0f, true);
    ScatterCanopyRing(MedConiferHISM,    1100, 0.48f, 0.85f, 1.38f, 12.0f, true);
    ScatterCanopyRing(PineMedHISM,        900, 0.48f, 0.85f, 1.35f, 12.0f, false);
    ScatterCanopyRing(BroadleafTreeHISM,  650, 0.50f, 1.05f, 1.65f, 14.0f, true);
    ScatterCanopyRing(SecondaryTreeHISM,  550, 0.52f, 0.95f, 1.45f, 12.0f, false);
    ScatterCanopyRing(JacarandaHISM,      220, 0.45f, 0.55f, 0.92f, 14.0f, false);
    ScatterCanopyRing(SaplingHISM,        450, 0.65f, 1.15f, 2.15f,  6.0f, false);
    ScatterCanopyRing(PineSaplingHISM,    450, 0.65f, 1.15f, 2.10f,  6.0f, false);

    // 2. Dense Forest Undergrowth: Shrubs, Ferns, Broadleaf Plants & Mossy Rocks (~14,000+ instances)
    auto ScatterUndergrowth = [&](UHierarchicalInstancedStaticMeshComponent* Comp, int32 Count,
                                  float ScaleMin, float ScaleMax, float SinkCm, bool bBankBiased) {
        if (!Comp || !Comp->GetStaticMesh()) return;
        for (int32 i = 0; i < Count; ++i)
        {
            const int32 Zone = i % 4;
            float Xm = 0.0f, Ym = 0.0f;
            if (Zone == 0)
            {
                Xm = Rng.FRandRange(-78.0f, 78.0f);
                Ym = Rng.FRandRange(-252.0f, -135.0f);
            }
            else if (Zone == 1 || (bBankBiased && Zone == 2))
            {
                Xm = Rng.FRandRange(-135.0f, 135.0f);
                const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
                Ym = 12.0f * FMath::Sin(Xm * 0.015f) + Side * Rng.FRandRange(10.5f, 36.0f);
            }
            else if (Zone == 2)
            {
                Xm = Rng.FRandRange(-35.0f, 75.0f);
                Ym = Rng.FRandRange(142.0f, 232.0f);
            }
            else
            {
                Xm = Rng.FRandRange(-235.0f, 235.0f);
                Ym = Rng.FRandRange(-245.0f, 235.0f);
            }

            const float Zm = GetValleyHeightMeters(Xm, Ym);
            if (Zm < -0.20f || IsBlockedClearing(Xm, Ym, 9.8f)) continue;

            const float S = Rng.FRandRange(ScaleMin, ScaleMax);
            const FRotator Rot(Rng.FRandRange(-4.0f, 4.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-4.0f, 4.0f));
            AddCenteredHISMInstance(Comp, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - SinkCm), FVector(S), Rot);
        }
    };

    ScatterUndergrowth(ShrubHISM,          1600, 0.85f, 1.55f,  6.0f, true);
    ScatterUndergrowth(FernHISM,           2400, 1.15f, 2.15f,  3.0f, true);
    ScatterUndergrowth(BroadleafPlantHISM, 1400, 1.80f, 3.20f,  2.0f, true);
    ScatterUndergrowth(AnthuriumHISM,      1200, 1.50f, 2.80f,  2.0f, true);
    ScatterUndergrowth(GrassHISM,          3000, 2.20f, 3.60f,  2.0f, false);
    ScatterUndergrowth(GrassDetailHISM,    3200, 2.40f, 3.80f,  2.0f, false);
    ScatterUndergrowth(NettleHISM,         1200, 1.80f, 3.00f,  2.0f, false);
    ScatterUndergrowth(ForestFlowerHISM,   1000, 2.40f, 4.20f,  2.0f, true);
    ScatterUndergrowth(DryBranchHISM,       450, 1.80f, 3.20f,  1.5f, false);

    // 3. Boulders (> 100 automation guarantee), Mossy Stream Stones, Stumps, Roots & Fallen Trunks
    for (int32 i = 0; i < 380; ++i)
    {
        const float Xm = Rng.FRandRange(-390.0f, 390.0f);
        const float Ym = (i < 160) ? (12.0f * FMath::Sin(Xm * 0.015f) + Rng.FRandRange(-26.0f, 26.0f)) : Rng.FRandRange(-390.0f, 390.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        if (IsBlockedClearing(Xm, Ym, 8.5f)) continue;

        const float S = Rng.FRandRange(0.80f, 2.35f);
        AddCenteredHISMInstance(BoulderHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 18.0f * S),
            FVector(S * 1.15f, S, S * 0.85f), FRotator(Rng.FRandRange(-8.0f, 8.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-8.0f, 8.0f)));
    }

    if (RockMoss01Mesh)
    {
        ScatterUndergrowth(MossRockHISM, 340, 0.85f, 2.25f, 16.0f, true);
    }

    if (CoastRockMesh)
    {
        for (int32 i = 0; i < 64; ++i)
        {
            const float Xm = Rng.FRandRange(-320.0f, 320.0f);
            if (FMath::Abs(Xm) < 16.0f) continue;
            const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
            const float Ym = 12.0f * FMath::Sin(Xm * 0.015f) + Side * Rng.FRandRange(11.0f, 21.0f);
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            const float S = Rng.FRandRange(0.45f, 0.85f);
            AddCenteredHISMInstance(CoastRockHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 22.0f),
                FVector(S), FRotator(Rng.FRandRange(-5.0f, 5.0f), Rng.FRandRange(0.0f, 360.0f), 0.0f));
        }
    }

    ScatterUndergrowth(StumpHISM,     180, 0.95f, 1.60f,  8.0f, false);
    ScatterUndergrowth(RootHISM,      240, 0.85f, 1.45f, 10.0f, false);
    ScatterUndergrowth(FallenLogHISM, 140, 0.85f, 1.45f, 14.0f, false);

    // 4. Deeply Grounded Canyon Rim Crags tucked behind the skyline conifer wall (NO floating cliffs)
    if (RockFace02Mesh)
    {
        constexpr int32 CragCount = 10;
        for (int32 k = 0; k < CragCount; ++k)
        {
            const float Angle = (static_cast<float>(k) / CragCount) * 2.0f * PI + 0.19f;
            const float RadiusM = 360.0f + (k % 2) * 35.0f;
            const float Xm = FMath::Cos(Angle) * RadiusM;
            const float Ym = FMath::Sin(Angle) * RadiusM - 10.0f;
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            const float S = 2.0f + (k % 2) * 0.35f;
            const float FacingYaw = FMath::RadiansToDegrees(FMath::Atan2(-Ym, -Xm)) + 90.0f;
            SpawnMeshCentered(RockFace02Mesh.Get(), FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 460.0f),
                FVector(S * 1.4f, S * 1.4f, S * 0.55f), FRotator(0.0f, FacingYaw, 0.0f), nullptr, false);
        }
    }
}

void ARiverValleyWorld::BuildLandmarksAndArchives()
{
    UMaterialInterface* ArchiveMat = GetOrCreateTintMaterial(FLinearColor(0.22f, 0.86f, 0.96f));
    UMaterialInterface* RelicMat   = MI_RelicTarp ? MI_RelicTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.16f, 0.62f, 0.70f)));

    // =========================================================================
    // 1. CRYO-VAULT 14 BUNKER COMPOUND (0, -200m) — 100% Photogrammetry Architecture
    // =========================================================================
    const float VaultZ = GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    // Main fortified concrete bunker gatehouse facing +Y toward forest clearing
    SpawnMeshCentered(FortGateMesh,      FVector(   0.0f, -20900.0f, VaultZ - 20.0f), FVector(0.95f, 1.05f, 0.56f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
    // Flanking concrete wing walls & rear silo dome
    SpawnMeshCentered(FortWallThin03Mesh,FVector(-520.0f, -21020.0f, VaultZ - 20.0f), FVector(0.85f, 0.65f, 0.48f), FRotator(0.0f, 76.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(FortWallThin03Mesh,FVector( 520.0f, -21020.0f, VaultZ - 20.0f), FVector(0.85f, 0.65f, 0.48f), FRotator(0.0f,104.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(FortTowerMesh,     FVector(   0.0f, -21650.0f, VaultZ - 35.0f), FVector(0.55f, 0.55f, 0.42f), FRotator::ZeroRotator, nullptr, true);

    // Concrete stone entry apron planks + industrial blast shutters
    SpawnMeshCentered(PierPlanksMesh,    FVector(   0.0f, -20560.0f, VaultZ - 4.0f),  FVector(1.5f, 1.6f, 1.8f), FRotator::ZeroRotator, MI_ConcreteMoss.Get(), true);
    SpawnMeshCentered(RollerShutterMesh, FVector( 120.0f, -20740.0f, VaultZ + 12.0f), FVector(1.45f, 1.0f, 1.15f), FRotator(0.0f, 0.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(RollerShutterGraffitiMesh, FVector(-140.0f, -20660.0f, VaultZ + 8.0f), FVector(1.40f, 1.0f, 1.10f), FRotator(14.0f, 22.0f, -8.0f), nullptr, true);

    // Industrial ducts, valve piping, junction power box, security beacon light & Jersey barriers
    SpawnMeshCentered(AirductBendMesh,   FVector(-320.0f, -20790.0f, VaultZ + 210.0f), FVector(1.5f), FRotator(0.0f, 90.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(PipeValveLargeMesh,FVector( 310.0f, -20810.0f, VaultZ + 135.0f), FVector(1.6f), FRotator(0.0f,  0.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(PowerBoxMesh,      FVector(-250.0f, -20760.0f, VaultZ + 110.0f), FVector(1.35f), FRotator(0.0f, 180.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(SecurityLightMesh, FVector(   0.0f, -20740.0f, VaultZ + 320.0f), FVector(1.6f), FRotator(0.0f, 90.0f, 0.0f), nullptr, false);
    CryoVaultBeaconLight->SetWorldLocation(FVector(0.0f, -20520.0f, VaultZ + 290.0f));

    SpawnMeshCentered(Barrier02Mesh,     FVector(-410.0f, -20420.0f, VaultZ - 2.0f), FVector(1.05f), FRotator(0.0f, -18.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(Barrier02Mesh,     FVector( 420.0f, -20430.0f, VaultZ - 2.0f), FVector(1.05f), FRotator(0.0f,  20.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(Barrier01Mesh,     FVector( 610.0f, -20620.0f, VaultZ - 2.0f), FVector(1.0f),  FRotator(0.0f,  68.0f, 0.0f), nullptr, true);

    // Military emergency crates, propane canisters, lanterns, abandoned evacuation sedan, medbox & toolbox
    SpawnCoveredCar(FVector(-680.0f, -19350.0f, GetValleyHeightMeters(-6.8f, -193.5f) * 100.0f - 4.0f), FRotator(0.0f, -34.0f, 0.0f));
    SpawnMeshCentered(MilitaryCrateMesh,     FVector( 330.0f, -20550.0f, VaultZ), FVector(1.15f), FRotator(0.0f, 24.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(MilitaryCrateLidMesh,  FVector( 330.0f, -20550.0f, VaultZ + 26.0f), FVector(1.15f), FRotator(0.0f, 24.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(PropaneTankMesh,       FVector(-325.0f, -20580.0f, VaultZ), FVector(1.1f),  FRotator(0.0f, 30.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(BarrelMesh,            FVector( 445.0f, -20640.0f, VaultZ), FVector(1.0f),  FRotator(0.0f, 22.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(BarrelMesh,            FVector( 515.0f, -20690.0f, VaultZ), FVector(1.0f),  FRotator(0.0f, 80.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(AmmoBoxMesh,           FVector( 245.0f, -20390.0f, VaultZ), FVector(1.3f),  FRotator(0.0f, -20.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(LanternMesh,           FVector( 290.0f, -20550.0f, VaultZ + 30.0f), FVector(1.3f), FRotator(0.0f, 15.0f, 0.0f), nullptr, false);
    SpawnMeshPart(MedicalBoxMesh,    FVector(-365.0f, -20320.0f, VaultZ + 2.0f), FVector(1.1f), FRotator(0.0f, 18.0f, 0.0f), nullptr, false);
    SpawnMeshPart(MedicalBoxLidMesh, FVector(-365.0f, -20320.0f, VaultZ + 2.0f), FVector(1.1f), FRotator(-42.0f, 18.0f, 0.0f), nullptr, false);
    SpawnMeshPart(MetalToolboxMesh,  FVector( 285.0f, -20210.0f, VaultZ + 1.0f), FVector(1.05f), FRotator(0.0f, -28.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(Stump02Mesh,   FVector(-180.0f, -20160.0f, VaultZ - 6.0f), FVector(1.15f), FRotator(0.0f, 40.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(HatchetMesh,   FVector(-180.0f, -20160.0f, VaultZ + 44.0f), FVector(1.25f), FRotator(58.0f, 20.0f, 12.0f), nullptr, false);

    // Overgrow Cryo-Vault perimeter with moss rocks, ferns, shrubs & encroaching pines so it feels centuries-reclaimed
    for (int32 i = 0; i < 10; ++i)
    {
        const float Angle = PI * (0.85f + 1.30f * (static_cast<float>(i) / 9.0f));
        const float DistCm = 820.0f + (i % 3) * 140.0f;
        const float Px = FMath::Cos(Angle) * DistCm;
        const float Py = -20900.0f + FMath::Sin(Angle) * DistCm * 0.72f;
        const float Pz = GetValleyHeightMeters(Px / 100.0f, Py / 100.0f) * 100.0f;
        if (RockMoss01Mesh)
        {
            AddCenteredHISMInstance(MossRockHISM, FVector(Px, Py, Pz - 14.0f), FVector(1.15f + (i % 2) * 0.45f), FRotator(0.0f, i * 47.0f, 0.0f));
        }
        if (FernMesh)
        {
            AddCenteredHISMInstance(FernHISM, FVector(Px + 55.0f, Py + 35.0f, Pz - 3.0f), FVector(1.5f), FRotator(0.0f, i * 63.0f, 0.0f));
        }
        if (Shrub02Mesh && (i % 2 == 0))
        {
            AddCenteredHISMInstance(ShrubHISM, FVector(Px - 70.0f, Py + 20.0f, Pz - 6.0f), FVector(1.2f), FRotator(0.0f, i * 31.0f, 0.0f));
        }
    }
    if (MossRockHISM && RockMoss01Mesh)
    {
        AddCenteredHISMInstance(MossRockHISM, FVector(-460.0f, -20650.0f, VaultZ - 16.0f), FVector(1.35f), FRotator(0.0f, 24.0f, 0.0f));
        AddCenteredHISMInstance(MossRockHISM, FVector( 470.0f, -20640.0f, VaultZ - 16.0f), FVector(1.25f), FRotator(0.0f, -38.0f, 0.0f));
    }

    // =========================================================================
    // 2. TIMBER FORESTRY WATCHTOWER (-160m, -60m) — Continuous Solid Carpentry
    // =========================================================================
    const float TowerGroundZ = GetValleyHeightMeters(-160.0f, -60.0f) * 100.0f;
    const float DeckZ = TowerGroundZ + 1000.0f;
    // Continuous overlapping timber pier tiers + deck & sheltered roof
    SpawnMeshCentered(PierSec01Mesh, FVector(-16000.0f, -6000.0f, TowerGroundZ - 110.0f), FVector(2.40f, 1.90f, 1.55f), FRotator::ZeroRotator, nullptr, true);
    SpawnMeshCentered(PierSec02Mesh, FVector(-16000.0f, -6000.0f, TowerGroundZ + 400.0f), FVector(2.35f, 1.90f, 1.65f), FRotator::ZeroRotator, nullptr, true);
    SpawnMeshCentered(PierPlanksMesh,FVector(-16000.0f, -6000.0f, DeckZ - 14.0f),        FVector(2.55f, 2.95f, 2.6f), FRotator::ZeroRotator, nullptr, true);
    SpawnMeshCentered(PierPolesMesh, FVector(-16000.0f, -6000.0f, DeckZ - 35.0f),        FVector(2.42f, 1.85f, 0.80f), FRotator::ZeroRotator, nullptr, true);
    SpawnMeshCentered(PierPlanksMesh,FVector(-16000.0f, -6000.0f, DeckZ + 245.0f),       FVector(2.75f, 3.15f, 2.4f), FRotator(4.0f, 0.0f, 0.0f), nullptr, true);
    // Walkable overlapping stairs backed by sturdy vertical timber pier supports
    for (int32 step = 0; step < 16; ++step)
    {
        const float Frac = static_cast<float>(step) / 15.0f;
        const float StepY = FMath::Lerp(-8100.0f, -6320.0f, Frac);
        const float StepZ = FMath::Lerp(TowerGroundZ + 8.0f, DeckZ - 22.0f, Frac);
        SpawnMeshCentered(PierPlanksMesh, FVector(-16000.0f, StepY, StepZ), FVector(1.08f, 1.35f, 3.0f), FRotator::ZeroRotator, nullptr, true);
        if (step % 2 == 0)
        {
            SpawnMeshCentered(PierPolesMesh, FVector(-16000.0f, StepY, TowerGroundZ - 40.0f), FVector(0.95f, 0.55f, FMath::Max(0.25f, (StepZ - TowerGroundZ + 40.0f) / 385.0f)), FRotator::ZeroRotator, nullptr, true);
        }
    }
    SpawnMeshCentered(Ladder01Mesh,  FVector(-15700.0f, -6000.0f, DeckZ - 210.0f), FVector(1.3f, 1.3f, 1.55f), FRotator(0.0f, 90.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(WoodenTableMesh, FVector(-15920.0f, -5900.0f, DeckZ + 6.0f), FVector(1.0f), FRotator(0.0f, 20.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(LanternMesh,   FVector(-15900.0f, -5880.0f, DeckZ + 61.0f), FVector(1.3f), FRotator::ZeroRotator, nullptr, false);
    SpawnMeshCentered(HandsawMesh,   FVector(-15950.0f, -5920.0f, DeckZ + 62.0f), FVector(1.0f), FRotator(0.0f, 30.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(BarrelMesh,    FVector(-15780.0f, -6120.0f, DeckZ + 6.0f),  FVector(0.9f), FRotator::ZeroRotator, nullptr, true);
    WatchtowerLanternLight->SetWorldLocation(FVector(-15900.0f, -5880.0f, DeckZ + 110.0f));

    // =========================================================================
    // 3. COLLAPSED HIGHWAY BRIDGE (X=0, Y=-35m..+185m, gap at Y=+15m..+45m)
    // =========================================================================
    for (int32 p = 0; p < 5; ++p)
    {
        const float Py = -3000.0f + p * 5200.0f;
        SpawnMeshCentered(FortPierEndMesh, FVector(0.0f, Py, -280.0f), FVector(1.05f, 0.90f, 0.92f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
    }
    // South span Y=-3500..+1500 (3 tiled concrete viaduct segments + jersey road barriers)
    const float SouthSpanYs[3] = { -2700.0f, -1100.0f, 500.0f };
    for (float Sy : SouthSpanYs)
    {
        SpawnMeshCentered(FortWallThin01Mesh, FVector(0.0f, Sy, 354.0f), FVector(0.32f, 1.08f, 0.92f), FRotator(90.0f, 0.0f, 0.0f), nullptr, true);
    }
    // South approach ramp stepped down gracefully onto South shore
    for (int32 r = 0; r < 6; ++r)
    {
        const float Frac = static_cast<float>(r) / 5.0f;
        const float Ry = FMath::Lerp(-5100.0f, -3500.0f, Frac);
        const float Rz = FMath::Lerp(GetValleyHeightMeters(0.0f, -51.0f) * 100.0f - 20.0f, 354.0f, Frac);
        SpawnMeshCentered(PierPlanksMesh, FVector(0.0f, Ry, Rz), FVector(2.8f, 1.7f, 3.0f), FRotator::ZeroRotator, MI_ConcreteMoss.Get(), true);
    }
    for (int32 b = 0; b < 7; ++b)
    {
        const float By = -3200.0f + b * 740.0f;
        SpawnMeshCentered(Barrier01Mesh, FVector(-345.0f, By, 434.0f), FVector(1.1f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(Barrier01Mesh, FVector( 345.0f, By, 434.0f), FVector(1.1f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
    }

    // North span Y=+4500..+17800 (9 tiled viaduct segments + jersey barriers + wrecked evacuation sedan)
    for (int32 n = 0; n < 9; ++n)
    {
        const float Ny = 5250.0f + n * 1480.0f;
        SpawnMeshCentered(FortWallThin01Mesh, FVector(0.0f, Ny, 354.0f), FVector(0.32f, 1.02f, 0.92f), FRotator(90.0f, 0.0f, 0.0f), nullptr, true);
    }
    for (int32 b = 0; b < 17; ++b)
    {
        const float By = 4700.0f + b * 760.0f;
        SpawnMeshCentered(Barrier01Mesh, FVector(-345.0f, By, 434.0f), FVector(1.1f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(Barrier01Mesh, FVector( 345.0f, By, 434.0f), FVector(1.1f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
    }
    SpawnMeshCentered(PierPlanksMesh, FVector(0.0f, 18000.0f, GetValleyHeightMeters(0.0f, 180.0f) * 100.0f - 8.0f), FVector(2.8f, 2.2f, 3.0f), FRotator::ZeroRotator, MI_ConcreteMoss.Get(), true);
    SpawnCoveredCar(FVector(120.0f, 9600.0f, 434.0f), FRotator(0.0f, 14.0f, 0.0f));
    SpawnMeshCentered(MilitaryCrateMesh, FVector(-140.0f, 6400.0f, 434.0f), FVector(1.2f), FRotator(0.0f, -22.0f, 0.0f), nullptr, true);

    // Bridge gap wooden plank walkway spanning Y=+1500..+4500 cleanly using modular_wooden_pier_planks
    BridgePlankWalkway = SpawnMeshCentered(PierPlanksMesh, FVector(0.0f, 3000.0f, 424.0f), FVector(1.30f, 14.2f, 2.5f), FRotator::ZeroRotator, nullptr, false);
    if (BridgePlankWalkway) BridgePlankWalkway->SetVisibility(false);

    // North-end Relic Tarp Crate & Tarp Bundle
    SpawnMeshCentered(MilitaryCrateMesh, GetBridgeRelicPosCm() - FVector(0.0f, 0.0f, 35.0f), FVector(1.25f), FRotator(0.0f, 20.0f, 0.0f), nullptr, false);
    RelicTarpMesh = SpawnMeshCentered(MilitaryCrateClothMesh, GetBridgeRelicPosCm(), FVector(1.85f), FRotator(0.0f, 20.0f, 0.0f), RelicMat, false);

    // =========================================================================
    // 4. EIGHT RIVER VALLEY ARCHIVE BEACONS (ARC_RV_01..08)
    // =========================================================================
    struct FArchiveLoc { const TCHAR* Id; const TCHAR* Label; FVector PosCm; };
    const FArchiveLoc ArchiveSpots[8] = {
        { TEXT("ARC_RV_01"), TEXT("休眠舱检修门内侧"), FVector(260.0f, -20250.0f, VaultZ + 12.0f) },
        { TEXT("ARC_RV_02"), TEXT("林地瞭望塔桌肚"),   FVector(-15850.0f, -5850.0f, DeckZ + 62.0f) },
        { TEXT("ARC_RV_03"), TEXT("坍塌桥南端水泥墩"), FVector(260.0f, -3100.0f, GetValleyHeightMeters(2.6f, -31.0f) * 100.0f + 12.0f) },
        { TEXT("ARC_RV_04"), TEXT("断桥北端防水篷布旁"), FVector(-200.0f, 17800.0f, GetValleyHeightMeters(-2.0f, 178.0f) * 100.0f + 12.0f) },
        { TEXT("ARC_RV_05"), TEXT("断桥废弃货车遮阳板"), FVector(160.0f, 9800.0f, 440.0f) },
        { TEXT("ARC_RV_06"), TEXT("瞭望塔木栏杆刻痕"), FVector(-16220.0f, -6220.0f, DeckZ + 12.0f) },
        { TEXT("ARC_RV_07"), TEXT("休眠舱外通风井电箱"), FVector(-390.0f, -20620.0f, VaultZ + 12.0f) },
        { TEXT("ARC_RV_08"), TEXT("河滩石缝密封袋"),   FVector(3800.0f, -400.0f, GetValleyHeightMeters(38.0f, -4.0f) * 100.0f + 12.0f) }
    };

    for (const FArchiveLoc& Spot : ArchiveSpots)
    {
        UStaticMeshComponent* Comp = SpawnMeshCentered(AmmoBoxMesh, Spot.PosCm, FVector(1.35f), FRotator(0.0f, 35.0f, 0.0f), ArchiveMat, false);
        ArchiveBeacons.Add({ Spot.Id, Spot.Label, Spot.PosCm, Comp });
    }
}

void ARiverValleyWorld::BuildRainRig()
{
    if (!RainAnchorRoot || !PlaneMesh) return;
    FRandomStream Rng(9001);
    for (int32 i = 0; i < 36; ++i)
    {
        UStaticMeshComponent* Drop = NewObject<UStaticMeshComponent>(this, NAME_None);
        if (!Drop) continue;
        Drop->SetStaticMesh(PlaneMesh);
        Drop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Drop->SetCastShadow(false);
        Drop->SetRelativeLocation(FVector(Rng.FRandRange(-900.0f, 900.0f), Rng.FRandRange(-900.0f, 900.0f), Rng.FRandRange(-100.0f, 420.0f)));
        Drop->SetRelativeRotation(FRotator(84.0f, Rng.FRandRange(0.0f, 180.0f), 0.0f));
        Drop->SetRelativeScale3D(FVector(0.85f, 0.007f, 1.0f));
        if (RainStreakMat) Drop->SetMaterial(0, RainStreakMat);
        Drop->RegisterComponent();
        Drop->AttachToComponent(RainAnchorRoot, FAttachmentTransformRules::KeepRelativeTransform);
        RainStreakPlanes.Add(Drop);
    }
    RainAnchorRoot->SetVisibility(false, true);
}

void ARiverValleyWorld::UpdateFromSession(const ReclaimedFrontier::SurvivalSession& Session)
{
    UpdateAtmosphere(Session);
    SyncDynamicEntities(Session);
}

void ARiverValleyWorld::UpdateAtmosphere(const ReclaimedFrontier::SurvivalSession& Session)
{
    const float DayLenSec = FMath::Max(60.0f, Session.GetRegistry().tuning.dayLengthRealMinutes * 60.0f);
    const float Phase = FMath::Fmod(static_cast<float>(Session.GetGameTimeSeconds()), DayLenSec) / DayLenSec;
    const float DayRatio = Session.GetRegistry().tuning.dayRatio;

    const bool bNight = Phase >= DayRatio;
    float SunPitch = -22.0f;
    float Intensity = 9.2f;
    FLinearColor LightColor(1.0f, 0.88f, 0.72f);
    float SkyIntensity = 1.25f;

    if (!bNight)
    {
        const float T = Phase / FMath::Max(0.05f, DayRatio);
        SunPitch = -FMath::Lerp(18.0f, 162.0f, T);
        const float Elev = FMath::Sin(T * PI);
        Intensity = 5.4f + 5.8f * Elev;
        LightColor = FMath::Lerp(FLinearColor(1.0f, 0.76f, 0.50f), FLinearColor(1.0f, 0.96f, 0.88f), FMath::Clamp(Elev * 1.4f, 0.0f, 1.0f));
        SkyIntensity = 0.95f + 0.55f * Elev;
    }
    else
    {
        const float T = (Phase - DayRatio) / FMath::Max(0.05f, 1.0f - DayRatio);
        SunPitch = -FMath::Lerp(24.0f, 156.0f, T);
        Intensity = 1.05f;
        LightColor = FLinearColor(0.46f, 0.64f, 0.96f);
        SkyIntensity = 0.52f;
    }

    float FogDensity = 0.0018f;
    FLinearColor FogInscatter(0.68f, 0.78f, 0.86f);
    float RainLevel = 0.0f;
    switch (Session.GetWeather())
    {
        case ReclaimedFrontier::WeatherType::Rain:
            Intensity *= 0.45f;
            FogDensity = 0.0068f;
            FogInscatter = FLinearColor(0.34f, 0.41f, 0.48f);
            RainLevel = 1.0f;
            break;
        case ReclaimedFrontier::WeatherType::Fog:
            Intensity *= 0.62f;
            FogDensity = 0.0125f;
            FogInscatter = FLinearColor(0.76f, 0.82f, 0.86f);
            RainLevel = 0.35f;
            break;
        case ReclaimedFrontier::WeatherType::ColdSnap:
            FogDensity = 0.0048f;
            LightColor = FLinearColor(0.78f, 0.90f, 1.0f);
            FogInscatter = FLinearColor(0.58f, 0.74f, 0.90f);
            break;
        default:
            break;
    }

    if (SunLight)
    {
        SunLight->SetRelativeRotation(FRotator(SunPitch, -38.0f, 0.0f));
        SunLight->SetIntensity(Intensity);
        SunLight->SetLightColor(LightColor);
    }
    if (SkyLight)
    {
        SkyLight->SetIntensity(SkyIntensity);
    }
    if (ValleyFog)
    {
        ValleyFog->SetFogDensity(FogDensity);
        ValleyFog->SetFogInscatteringColor(FogInscatter);
    }

    if (WeatherMPC)
    {
        const float WetFrac = FMath::Clamp(
            FMath::Max(RainLevel * 0.85f, Session.GetAwakener().vitals.wetProgressSec / 45.0f),
            0.0f, 1.0f);
        UKismetMaterialLibrary::SetScalarParameterValue(this, WeatherMPC, TEXT("Wetness"), WetFrac);
        UKismetMaterialLibrary::SetScalarParameterValue(this, WeatherMPC, TEXT("RainIntensity"), RainLevel);
        UKismetMaterialLibrary::SetScalarParameterValue(this, WeatherMPC, TEXT("TimeOfDay"), Phase);
    }
}

void ARiverValleyWorld::BuildStructureVisual(const FString& IdStr, const FString& StructId, const FVector& BasePosCm, FStructureVisualGroup& OutGroup)
{
    UMaterialInterface* ConcreteMat = MI_ConcreteMoss ? MI_ConcreteMoss.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.45f, 0.44f, 0.42f)));
    UMaterialInterface* TimberMat   = MI_TimberPlanks ? MI_TimberPlanks.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.48f, 0.32f, 0.18f)));
    UMaterialInterface* LeatherMat  = MI_LeatherTarp ? MI_LeatherTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.55f, 0.42f, 0.25f)));
    UMaterialInterface* RelicMat    = MI_RelicTarp ? MI_RelicTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.18f, 0.65f, 0.72f)));

    auto AddCentered = [&](UStaticMesh* Mesh, const FVector& Offset, const FVector& Scale, const FRotator& Rot, UMaterialInterface* Mat = nullptr, bool bColl = true) {
        if (UStaticMeshComponent* P = SpawnMeshCentered(Mesh, BasePosCm + Offset, Scale, Rot, Mat, bColl))
        {
            OutGroup.Parts.Add(P);
            return P;
        }
        return static_cast<UStaticMeshComponent*>(nullptr);
    };

    auto AddFireGlow = [&](const FVector& FlameOffset, float LightHeight) {
        UMaterialInterface* GlowMat = FlameMat ? FlameMat.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(1.0f, 0.45f, 0.10f)));
        AddCentered(PlaneMesh, FlameOffset - FVector(0, 0, 14), FVector(0.32f, 0.32f, 0.42f), FRotator(90.0f, 0.0f, 0.0f), GlowMat, false);
        AddCentered(PlaneMesh, FlameOffset - FVector(0, 0, 14), FVector(0.32f, 0.32f, 0.42f), FRotator(90.0f, 90.0f, 0.0f), GlowMat, false);

        UPointLightComponent* FireLt = NewObject<UPointLightComponent>(this, NAME_None);
        if (FireLt)
        {
            FireLt->SetWorldLocation(BasePosCm + FVector(0.0f, 0.0f, LightHeight));
            FireLt->SetLightColor(FLinearColor(1.0f, 0.56f, 0.18f));
            FireLt->SetIntensity(4200.0f);
            FireLt->SetAttenuationRadius(1350.0f);
            FireLt->SetCastShadows(false);
            FireLt->RegisterComponent();
            FireLt->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
            OutGroup.Light = FireLt;
        }
        if (FireSound && IsAudioAllowed())
        {
            UAudioComponent* Audio = NewObject<UAudioComponent>(this, NAME_None);
            if (Audio)
            {
                Audio->SetSound(FireSound);
                Audio->SetWorldLocation(BasePosCm + FVector(0.0f, 0.0f, 40.0f));
                Audio->SetVolumeMultiplier(0.55f);
                Audio->bOverrideAttenuation = true;
                Audio->AttenuationOverrides.FalloffDistance = 1600.0f;
                Audio->RegisterComponent();
                Audio->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
                Audio->Play();
                OutGroup.LoopAudio = Audio;
            }
        }
    };

    if (StructId == TEXT("bp_campfire"))
    {
        AddCentered(StoneFirePitMesh ? StoneFirePitMesh.Get() : BoulderMesh.Get(), FVector(0.0f, 0.0f, -8.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(DeadLogMesh, FVector(0.0f, 0.0f, 6.0f), FVector(0.32f, 0.45f, 0.45f), FRotator(8.0f, 32.0f, 0.0f), nullptr, false);
        AddCentered(DeadLogMesh, FVector(0.0f, 0.0f, 8.0f), FVector(0.32f, 0.45f, 0.45f), FRotator(-8.0f, -48.0f, 0.0f), nullptr, false);
        AddCentered(EnamelPotBaseMesh, FVector(68.0f, -32.0f, 0.0f), FVector(1.3f), FRotator(0.0f, 22.0f, 0.0f), nullptr, false);
        AddCentered(LanternMesh, FVector(-74.0f, 28.0f, 0.0f), FVector(1.2f), FRotator::ZeroRotator, nullptr, false);
        AddFireGlow(FVector(0.0f, 0.0f, 42.0f), 115.0f);
    }
    else if (StructId == TEXT("bp_lean_to"))
    {
        // Solidly grounded A-frame timber posts + steep roof resting flush on terrain + camp tarp roll
        AddCentered(PierPolesMesh ? PierPolesMesh.Get() : DeadLogMesh.Get(), FVector(-105.0f, -85.0f, -8.0f), FVector(0.45f, 0.45f, 0.45f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(PierPolesMesh ? PierPolesMesh.Get() : DeadLogMesh.Get(), FVector( 105.0f, -85.0f, -8.0f), FVector(0.45f, 0.45f, 0.45f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(PierPlanksMesh, FVector(0.0f, -8.0f, -6.0f), FVector(1.18f, 1.25f, 1.8f), FRotator(0.0f, 0.0f, -38.0f), LeatherMat, true);
        AddCentered(MilitaryCrateClothMesh, FVector(0.0f, 18.0f, 0.0f), FVector(1.75f, 1.85f, 0.65f), FRotator::ZeroRotator, LeatherMat, false);
    }
    else if (StructId == TEXT("mod_foundation") || StructId == TEXT("mod_stone_foundation"))
    {
        AddCentered(PierPlanksMesh, FVector::ZeroVector, FVector(1.15f, 1.30f, 3.0f), FRotator::ZeroRotator, StructId == TEXT("mod_stone_foundation") ? ConcreteMat : nullptr, true);
    }
    else if (StructId == TEXT("mod_wall"))
    {
        AddCentered(PierPlanksMesh, FVector::ZeroVector, FVector(1.14f, 1.18f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
    }
    else if (StructId == TEXT("mod_window_wall"))
    {
        AddCentered(PierPlanksMesh, FVector(0.0f, 0.0f, 0.0f),    FVector(1.14f, 0.42f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
        AddCentered(PierPlanksMesh, FVector(-108.0f, 0.0f, 92.0f),FVector(0.28f, 0.50f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
        AddCentered(PierPlanksMesh, FVector( 108.0f, 0.0f, 92.0f),FVector(0.28f, 0.50f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
        AddCentered(PierPlanksMesh, FVector(0.0f, 0.0f, 200.0f),  FVector(1.14f, 0.28f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
    }
    else if (StructId == TEXT("mod_doorway"))
    {
        AddCentered(PierPlanksMesh, FVector(-104.0f, 0.0f, 0.0f), FVector(0.30f, 1.18f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
        AddCentered(PierPlanksMesh, FVector( 104.0f, 0.0f, 0.0f), FVector(0.30f, 1.18f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
        AddCentered(PierPlanksMesh, FVector(0.0f, 0.0f, 215.0f),  FVector(1.14f, 0.24f, 2.4f), FRotator(0.0f, 0.0f, 90.0f), nullptr, true);
        OutGroup.DoorPanel = AddCentered(PierPlanksMesh, FVector::ZeroVector, FVector(0.50f, 0.96f, 1.6f), FRotator(0.0f, 0.0f, 90.0f), TimberMat, true);
    }
    else if (StructId == TEXT("mod_tarp_roof"))
    {
        AddCentered(PierPlanksMesh, FVector(0.0f, 0.0f, 268.0f), FVector(1.26f, 1.42f, 2.2f), FRotator(4.0f, 0.0f, 0.0f), RelicMat, true);
    }
    else if (StructId == TEXT("mod_roof") || StructId == TEXT("mod_gable_roof"))
    {
        AddCentered(PierPlanksMesh, FVector(0.0f, 0.0f, 268.0f), FVector(1.24f, 1.38f, 2.4f), FRotator(6.0f, 0.0f, 0.0f), nullptr, true);
    }
    else if (StructId == TEXT("mod_spike_fence"))
    {
        for (int32 s = -2; s <= 2; ++s)
        {
            AddCentered(DeadLogMesh, FVector(s * 54.0f, 0.0f, 0.0f), FVector(0.45f, 0.65f, 0.65f), FRotator(65.0f, 90.0f, 0.0f), nullptr, true);
        }
    }
    else if (StructId == TEXT("fac_charcoal_kiln") || StructId == TEXT("fac_clay_kiln") || StructId == TEXT("fac_stone_hearth"))
    {
        AddCentered(MasonryHeaterMesh ? MasonryHeaterMesh.Get() : BarrelStoveMesh.Get(), FVector::ZeroVector, FVector(0.92f), FRotator::ZeroRotator, nullptr, true);
        if (StructId == TEXT("fac_clay_kiln"))
        {
            AddCentered(CeramicPotMesh, FVector(95.0f, 40.0f, 0.0f), FVector(0.95f), FRotator(0.0f, 25.0f, 0.0f), nullptr, false);
            AddCentered(CeramicPotMesh, FVector(110.0f, -30.0f, 0.0f), FVector(0.80f), FRotator(0.0f, 110.0f, 0.0f), nullptr, false);
        }
        AddFireGlow(FVector(0.0f, 65.0f, 48.0f), 115.0f);
    }
    else if (StructId == TEXT("fac_smelter"))
    {
        AddCentered(BarrelStoveMesh ? BarrelStoveMesh.Get() : BarrelMesh.Get(), FVector::ZeroVector, FVector(1.35f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(PropaneTankMesh, FVector(-68.0f, 10.0f, 0.0f), FVector(1.05f), FRotator(0.0f, 20.0f, 0.0f), nullptr, false);
        AddFireGlow(FVector(0.0f, 38.0f, 48.0f), 120.0f);
    }
    else if (StructId == TEXT("fac_forge"))
    {
        AddCentered(MasonryHeaterMesh ? MasonryHeaterMesh.Get() : BarrelStoveMesh.Get(), FVector(-48.0f, 0.0f, 0.0f), FVector(0.88f), FRotator(0.0f, -15.0f, 0.0f), nullptr, true);
        AddCentered(WoodenTableMesh, FVector(78.0f, 0.0f, 0.0f), FVector(0.75f, 0.85f, 1.15f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
        AddCentered(HammerMesh, FVector(78.0f, 0.0f, 65.0f), FVector(1.25f), FRotator(90.0f, 35.0f, 0.0f), nullptr, false);
        AddCentered(LanternMesh, FVector(78.0f, -28.0f, 64.0f), FVector(1.2f), FRotator::ZeroRotator, nullptr, false);
        AddFireGlow(FVector(-48.0f, 52.0f, 75.0f), 140.0f);
    }
    else if (StructId == TEXT("fac_workbench"))
    {
        AddCentered(WoodenTableMesh, FVector::ZeroVector, FVector(1.15f, 1.15f, 1.35f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(HandsawMesh, FVector(-38.0f, -12.0f, 75.0f), FVector(1.0f), FRotator(0.0f, 22.0f, 90.0f), nullptr, false);
        AddCentered(HatchetMesh, FVector(-5.0f, 8.0f, 75.0f), FVector(1.15f), FRotator(90.0f, 45.0f, 0.0f), nullptr, false);
        AddCentered(MetalToolboxMesh, FVector(48.0f, 6.0f, 74.0f), FVector(1.0f), FRotator(0.0f, -18.0f, 0.0f), nullptr, false);
    }
    else if (StructId == TEXT("bp_rain_collector"))
    {
        AddCentered(BarrelMesh, FVector::ZeroVector, FVector(1.15f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(PlanterBoxMesh, FVector(0.0f, 0.0f, 92.0f), FVector(0.9f), FRotator(6.0f, 0.0f, 0.0f), LeatherMat, false);
    }
    else if (StructId == TEXT("bp_farm_plot"))
    {
        AddCentered(PlanterBoxMesh, FVector(-52.0f, 0.0f, 0.0f), FVector(1.25f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
        AddCentered(PlanterBoxMesh, FVector( 52.0f, 0.0f, 0.0f), FVector(1.25f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
        for (int32 r = 0; r < 3; ++r)
        {
            UStaticMeshComponent* CropComp = AddCentered(FernMesh ? FernMesh.Get() : ConeMesh.Get(), FVector((r - 1) * 52.0f, 0.0f, 44.0f), FVector(0.01f), FRotator(0.0f, r * 45.0f, 0.0f), nullptr, false);
            if (CropComp)
            {
                CropComp->SetVisibility(false);
                OutGroup.CropPlants.Add(CropComp);
            }
        }
    }
    else if (StructId == TEXT("fac_hide_bed"))
    {
        AddCentered(WoodenTableMesh, FVector::ZeroVector, FVector(0.95f, 1.35f, 0.55f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(MilitaryCrateClothMesh, FVector(0.0f, 0.0f, 32.0f), FVector(1.8f, 1.4f, 0.6f), FRotator::ZeroRotator, LeatherMat, false);
    }
    else
    {
        AddCentered(MilitaryCrateMesh, FVector::ZeroVector, FVector(1.35f), FRotator::ZeroRotator, nullptr, true);
        AddCentered(AmmoBoxMesh, FVector(-25.0f, 0.0f, 35.0f), FVector(1.2f), FRotator::ZeroRotator, nullptr, false);
    }
}

void ARiverValleyWorld::BuildWildlifeVisual(const FString& SpeciesId, const FVector& BasePosCm, FWildlifeVisualGroup& OutGroup)
{
    UMaterialInterface* FurMat = GetOrCreateTintMaterial(
        SpeciesId == TEXT("wild_wolf")   ? FLinearColor(0.24f, 0.26f, 0.30f) :
        SpeciesId == TEXT("wild_rabbit") ? FLinearColor(0.54f, 0.46f, 0.38f) :
                                           FLinearColor(0.50f, 0.31f, 0.16f));
    UMaterialInterface* AccentMat = GetOrCreateTintMaterial(
        SpeciesId == TEXT("wild_wolf")   ? FLinearColor(0.90f, 0.72f, 0.28f) :
        SpeciesId == TEXT("wild_rabbit") ? FLinearColor(0.90f, 0.86f, 0.82f) :
                                           FLinearColor(0.84f, 0.76f, 0.62f));

    auto AddWPart = [&](UStaticMesh* Mesh, const FVector& Offset, const FVector& Scale, const FRotator& Rot, UMaterialInterface* Mat, bool bIsLeg = false) {
        UStaticMeshComponent* P = SpawnMeshPart(Mesh, BasePosCm + Offset, Scale, Rot, Mat, false);
        if (P)
        {
            if (bIsLeg) OutGroup.LegIndices.Add(OutGroup.Parts.Num());
            OutGroup.Parts.Add(P);
            OutGroup.LocalOffsets.Add(Offset);
            OutGroup.LocalRots.Add(Rot);
        }
        return P;
    };

    // Sculpted organic Sphere/Cylinder silhouettes — zero sharp box cubes
    if (SpeciesId == TEXT("wild_rabbit"))
    {
        AddWPart(SphereMesh, FVector(0.0f, 0.0f, 20.0f), FVector(0.38f, 0.48f, 0.32f), FRotator::ZeroRotator, FurMat);
        AddWPart(SphereMesh, FVector(0.0f, 20.0f, 32.0f), FVector(0.22f, 0.26f, 0.22f), FRotator::ZeroRotator, FurMat);
        AddWPart(CylinderMesh, FVector(-5.0f, 18.0f, 50.0f), FVector(0.04f, 0.06f, 0.24f), FRotator(10.0f, 0.0f, 0.0f), FurMat);
        AddWPart(CylinderMesh, FVector( 5.0f, 18.0f, 50.0f), FVector(0.04f, 0.06f, 0.24f), FRotator(10.0f, 0.0f, 0.0f), FurMat);
        AddWPart(SphereMesh, FVector(0.0f, -24.0f, 18.0f), FVector(0.11f, 0.11f, 0.11f), FRotator::ZeroRotator, AccentMat);
    }
    else if (SpeciesId == TEXT("wild_wolf"))
    {
        AddWPart(SphereMesh,   FVector(0.0f,  4.0f, 64.0f), FVector(0.46f, 1.15f, 0.46f), FRotator::ZeroRotator, FurMat);
        AddWPart(SphereMesh,   FVector(0.0f, 44.0f, 76.0f), FVector(0.32f, 0.42f, 0.34f), FRotator(-12.0f, 0.0f, 0.0f), FurMat);
        AddWPart(SphereMesh,   FVector(0.0f, 68.0f, 84.0f), FVector(0.26f, 0.36f, 0.24f), FRotator(6.0f, 0.0f, 0.0f), FurMat);
        AddWPart(ConeMesh,     FVector(-9.0f, 58.0f, 102.0f), FVector(0.07f, 0.07f, 0.15f), FRotator::ZeroRotator, FurMat);
        AddWPart(ConeMesh,     FVector( 9.0f, 58.0f, 102.0f), FVector(0.07f, 0.07f, 0.15f), FRotator::ZeroRotator, FurMat);
        AddWPart(CylinderMesh, FVector(0.0f, -66.0f, 56.0f), FVector(0.09f, 0.09f, 0.44f), FRotator(62.0f, 0.0f, 0.0f), FurMat);
        AddWPart(SphereMesh,   FVector(-7.0f, 82.0f, 88.0f), FVector(0.04f, 0.04f, 0.04f), FRotator::ZeroRotator, AccentMat);
        AddWPart(SphereMesh,   FVector( 7.0f, 82.0f, 88.0f), FVector(0.04f, 0.04f, 0.04f), FRotator::ZeroRotator, AccentMat);
        const FVector LegPos[4] = { {-15,36,30}, {15,36,30}, {-15,-36,30}, {15,-36,30} };
        for (const FVector& LP : LegPos)
        {
            AddWPart(CylinderMesh, LP, FVector(0.09f, 0.09f, 0.60f), FRotator::ZeroRotator, FurMat, true);
        }
    }
    else
    {
        // Sculpted Sika Deer
        AddWPart(SphereMesh,   FVector(0.0f,  0.0f,  88.0f), FVector(0.48f, 1.28f, 0.52f), FRotator::ZeroRotator, FurMat);
        AddWPart(CylinderMesh, FVector(0.0f, 52.0f, 118.0f), FVector(0.18f, 0.22f, 0.52f), FRotator(-24.0f, 0.0f, 0.0f), FurMat);
        AddWPart(SphereMesh,   FVector(0.0f, 70.0f, 144.0f), FVector(0.24f, 0.36f, 0.22f), FRotator(10.0f, 0.0f, 0.0f), FurMat);
        AddWPart(CylinderMesh, FVector(-14.0f, 66.0f, 172.0f), FVector(0.03f, 0.03f, 0.38f), FRotator(15.0f, 0.0f, -22.0f), AccentMat);
        AddWPart(CylinderMesh, FVector( 14.0f, 66.0f, 172.0f), FVector(0.03f, 0.03f, 0.38f), FRotator(15.0f, 0.0f,  22.0f), AccentMat);
        AddWPart(SphereMesh,   FVector(0.0f, -64.0f,  92.0f), FVector(0.16f, 0.16f, 0.16f), FRotator::ZeroRotator, AccentMat);
        const FVector LegPos[4] = { {-17,42,42}, {17,42,42}, {-17,-42,42}, {17,-42,42} };
        for (const FVector& LP : LegPos)
        {
            AddWPart(CylinderMesh, LP, FVector(0.08f, 0.08f, 0.84f), FRotator::ZeroRotator, FurMat, true);
        }
    }
    OutGroup.PrevLocation = BasePosCm;
}

UStaticMesh* ARiverValleyWorld::GetPreviewMeshForBlueprint(const FString& BpId, FVector& OutScale, float& OutZOffsetCm) const
{
    OutScale = FVector(1.0f);
    OutZOffsetCm = 0.0f;

    if (BpId == TEXT("bp_campfire") && StoneFirePitMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 12.0f; return StoneFirePitMesh; }
    if (BpId == TEXT("bp_lean_to") && PierPlanksMesh) { OutScale = FVector(1.0f, 1.2f, 1.5f); OutZOffsetCm = 80.0f; return PierPlanksMesh; }
    if ((BpId == TEXT("mod_foundation") || BpId == TEXT("mod_stone_foundation")) && PierPlanksMesh) { OutScale = FVector(1.15f, 1.3f, 3.0f); OutZOffsetCm = 15.0f; return PierPlanksMesh; }
    if ((BpId == TEXT("mod_wall") || BpId == TEXT("mod_doorway") || BpId == TEXT("mod_window_wall")) && PierPlanksMesh) { OutScale = FVector(1.14f, 1.22f, 2.4f); OutZOffsetCm = 135.0f; return PierPlanksMesh; }
    if ((BpId == TEXT("mod_roof") || BpId == TEXT("mod_tarp_roof") || BpId == TEXT("mod_gable_roof")) && PierPlanksMesh) { OutScale = FVector(1.24f, 1.38f, 2.4f); OutZOffsetCm = 270.0f; return PierPlanksMesh; }
    if (BpId == TEXT("bp_farm_plot") && PlanterBoxMesh) { OutScale = FVector(1.25f); OutZOffsetCm = 0.0f; return PlanterBoxMesh; }
    if (BpId == TEXT("bp_rain_collector") && BarrelMesh) { OutScale = FVector(1.15f); OutZOffsetCm = 0.0f; return BarrelMesh; }
    if (BpId == TEXT("fac_smelter") && BarrelStoveMesh) { OutScale = FVector(1.35f); OutZOffsetCm = 0.0f; return BarrelStoveMesh; }
    if (BpId == TEXT("fac_workbench") && WoodenTableMesh) { OutScale = FVector(1.15f, 1.15f, 1.35f); OutZOffsetCm = 0.0f; return WoodenTableMesh; }
    if ((BpId == TEXT("fac_forge") || BpId == TEXT("fac_charcoal_kiln") || BpId == TEXT("fac_clay_kiln") || BpId == TEXT("fac_stone_hearth")) && MasonryHeaterMesh)
    {
        OutScale = FVector(0.92f); OutZOffsetCm = 0.0f; return MasonryHeaterMesh;
    }
    return MilitaryCrateMesh ? MilitaryCrateMesh.Get() : SphereMesh.Get();
}

void ARiverValleyWorld::SyncDynamicEntities(const ReclaimedFrontier::SurvivalSession& Session)
{
    if (BridgePlankWalkway)
    {
        const bool bCrossed = Session.HasCrossedBridge();
        BridgePlankWalkway->SetVisibility(bCrossed);
        BridgePlankWalkway->SetCollisionProfileName(bCrossed ? TEXT("BlockAll") : TEXT("NoCollision"));
        BridgePlankWalkway->SetCollisionEnabled(bCrossed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }

    if (RelicTarpMesh)
    {
        bool bCollected = false;
        for (const auto& Relic : Session.GetRelics())
        {
            if (Relic.id == "relic_bridge_tarp")
            {
                bCollected = Relic.collected;
                break;
            }
        }
        RelicTarpMesh->SetVisibility(!bCollected);
    }

    // 1. Resource nodes
    TSet<FString> ActiveNodeIds;
    for (const auto& Node : Session.GetResourceNodes())
    {
        const FString IdStr = UTF8_TO_TCHAR(Node.id.c_str());
        ActiveNodeIds.Add(IdStr);
        TObjectPtr<UStaticMeshComponent>* Found = NodeVisuals.Find(IdStr);
        if (!Found || !*Found)
        {
            const bool bStoneNode = (Node.itemId == "mat_iron_ore" || Node.itemId == "mat_stone" || Node.itemId == "mat_flint");
            const bool bWoodNode  = (Node.itemId == "mat_log" || Node.itemId == "mat_stick");
            UStaticMesh* MeshToUse = (bStoneNode && BoulderMesh) ? BoulderMesh.Get()
                : ((bWoodNode && DeadLogMesh) ? DeadLogMesh.Get()
                : (Shrub03Mesh ? Shrub03Mesh.Get() : (FernMesh ? FernMesh.Get() : BoulderMesh.Get())));
            const FVector Scale = (MeshToUse == BoulderMesh) ? FVector(0.55f) : ((MeshToUse == Shrub03Mesh) ? FVector(2.2f) : ((MeshToUse == FernMesh) ? FVector(1.35f) : FVector(0.65f)));
            UStaticMeshComponent* Comp = SpawnMeshCentered(MeshToUse, MetersToUE(Node.position), Scale, FRotator::ZeroRotator, nullptr, false);
            NodeVisuals.Add(IdStr, Comp);
            Found = NodeVisuals.Find(IdStr);
        }
        if (Found && *Found)
        {
            (*Found)->SetVisibility(!Node.harvested);
        }
    }
    TArray<FString> StaleNodes;
    for (const auto& Pair : NodeVisuals) if (!ActiveNodeIds.Contains(Pair.Key)) StaleNodes.Add(Pair.Key);
    for (const FString& Key : StaleNodes)
    {
        if (TObjectPtr<UStaticMeshComponent>* C = NodeVisuals.Find(Key); C && *C) (*C)->DestroyComponent();
        NodeVisuals.Remove(Key);
    }

    // 2. Sculpted Wildlife
    TSet<FString> ActiveWildIds;
    for (const auto& Wild : Session.GetWildlife())
    {
        const FString IdStr = UTF8_TO_TCHAR(Wild.entityId.c_str());
        const FString SpStr = UTF8_TO_TCHAR(Wild.speciesId.c_str());
        ActiveWildIds.Add(IdStr);
        FWildlifeVisualGroup* Group = WildlifeGroups.Find(IdStr);
        const FVector BasePosCm = MetersToUE(Wild.position);
        if (!Group)
        {
            FWildlifeVisualGroup NewG;
            BuildWildlifeVisual(SpStr, BasePosCm, NewG);
            WildlifeGroups.Add(IdStr, MoveTemp(NewG));
            Group = WildlifeGroups.Find(IdStr);
        }
        if (Group)
        {
            const FVector Delta = BasePosCm - Group->PrevLocation;
            const float DistMoved = Delta.Size2D();
            if (DistMoved > 2.0f)
            {
                Group->CurrentYaw = Delta.Rotation().Yaw - 90.0f;
                Group->WalkPhase += DistMoved * 0.05f;
            }
            const FRotator Facing(0.0f, Group->CurrentYaw, 0.0f);
            for (int32 i = 0; i < Group->Parts.Num(); ++i)
            {
                if (Group->Parts[i])
                {
                    Group->Parts[i]->SetVisibility(Wild.alive);
                    const FVector RotOff = Facing.RotateVector(Group->LocalOffsets[i]);
                    FRotator PartRot = (Facing.Quaternion() * Group->LocalRots[i].Quaternion()).Rotator();
                    const int32 LegPos = Group->LegIndices.Find(i);
                    if (LegPos != INDEX_NONE && DistMoved > 2.0f)
                    {
                        const float Sign = (LegPos == 0 || LegPos == 3) ? 1.0f : -1.0f;
                        PartRot.Pitch += Sign * FMath::Sin(Group->WalkPhase) * 16.0f;
                    }
                    Group->Parts[i]->SetWorldLocationAndRotation(BasePosCm + RotOff, PartRot);
                }
            }
            Group->PrevLocation = BasePosCm;
        }
    }
    TArray<FString> StaleWild;
    for (const auto& Pair : WildlifeGroups) if (!ActiveWildIds.Contains(Pair.Key)) StaleWild.Add(Pair.Key);
    for (const FString& Key : StaleWild)
    {
        for (auto& P : WildlifeGroups[Key].Parts) if (P) P->DestroyComponent();
        WildlifeGroups.Remove(Key);
    }

    // 3. Player & World Structures
    TSet<FString> ActiveStructIds;
    for (const auto& Str : Session.GetStructures())
    {
        const FString IdStr = UTF8_TO_TCHAR(Str.placedId.c_str());
        const FString StructId = UTF8_TO_TCHAR(Str.structureId.c_str());
        const FString Desc = FString::Printf(TEXT("%s|%.1f|%.1f|%.1f"), *StructId, Str.position.x, Str.position.y, Str.position.z);
        ActiveStructIds.Add(IdStr);

        if (const FString* PrevDesc = StructureDescriptors.Find(IdStr); !PrevDesc || *PrevDesc != Desc)
        {
            if (FStructureVisualGroup* OldG = StructureGroups.Find(IdStr))
            {
                for (auto& P : OldG->Parts) if (P) P->DestroyComponent();
                if (OldG->Light) OldG->Light->DestroyComponent();
                if (OldG->LoopAudio) OldG->LoopAudio->DestroyComponent();
                StructureGroups.Remove(IdStr);
            }

            FStructureVisualGroup NewG;
            BuildStructureVisual(IdStr, StructId, MetersToUE(Str.position), NewG);
            StructureGroups.Add(IdStr, MoveTemp(NewG));
            StructureDescriptors.Add(IdStr, Desc);
        }

        if (FStructureVisualGroup* Group = StructureGroups.Find(IdStr))
        {
            if (Group->DoorPanel)
            {
                Group->DoorPanel->SetCollisionProfileName(Str.doorOpen ? TEXT("NoCollision") : TEXT("BlockAll"));
                Group->DoorPanel->SetCollisionEnabled(Str.doorOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
                Group->DoorPanel->SetVisibility(!Str.doorOpen);
            }
            if (Group->Light)
            {
                const bool bLit = (Str.fuelRemainingSec > 0.0f) || (StructId == TEXT("fac_forge")) || (StructId == TEXT("fac_smelter"));
                Group->Light->SetVisibility(bLit);
                if (Group->LoopAudio)
                {
                    if (bLit && !Group->LoopAudio->IsPlaying()) Group->LoopAudio->Play();
                    else if (!bLit && Group->LoopAudio->IsPlaying()) Group->LoopAudio->Stop();
                }
            }
            if (StructId == TEXT("bp_farm_plot"))
            {
                for (int32 s = 0; s < Group->CropPlants.Num(); ++s)
                {
                    if (!Group->CropPlants[s]) continue;
                    if (s < static_cast<int32>(Str.farmSlots.size()) && Str.farmSlots[static_cast<size_t>(s)].occupied)
                    {
                        const float Prog = FMath::Clamp(Str.farmSlots[static_cast<size_t>(s)].progress, 0.05f, 1.0f);
                        const float CropScale = FMath::Lerp(0.42f, 1.55f, Prog);
                        Group->CropPlants[s]->SetWorldScale3D(FVector(CropScale));
                        Group->CropPlants[s]->SetVisibility(true);
                    }
                    else
                    {
                        Group->CropPlants[s]->SetVisibility(false);
                    }
                }
            }
        }
    }

    TArray<FString> ToRemove;
    for (const auto& Pair : StructureGroups) if (!ActiveStructIds.Contains(Pair.Key)) ToRemove.Add(Pair.Key);
    for (const FString& Key : ToRemove)
    {
        for (auto& P : StructureGroups[Key].Parts) if (P) P->DestroyComponent();
        if (StructureGroups[Key].Light) StructureGroups[Key].Light->DestroyComponent();
        if (StructureGroups[Key].LoopAudio) StructureGroups[Key].LoopAudio->DestroyComponent();
        StructureGroups.Remove(Key);
        StructureDescriptors.Remove(Key);
    }
}
