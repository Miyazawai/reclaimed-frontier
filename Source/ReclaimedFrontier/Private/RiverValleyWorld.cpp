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

    TallConiferHISM = MakeHISM(TEXT("TallConiferHISM"), 11000.0f, 24000.0f, true);
    MedConiferHISM  = MakeHISM(TEXT("MedConiferHISM"),   9000.0f, 20000.0f, true);
    SaplingHISM     = MakeHISM(TEXT("SaplingHISM"),      8000.0f, 24000.0f, false);
    FernHISM        = MakeHISM(TEXT("FernHISM"),         4500.0f, 13000.0f, false);
    GrassHISM       = MakeHISM(TEXT("GrassHISM"),        3200.0f,  8500.0f, false);
    BoulderHISM     = MakeHISM(TEXT("BoulderHISM"),     11000.0f, 34000.0f, true);
    CoastRockHISM   = MakeHISM(TEXT("CoastRockHISM"),   15000.0f, 44000.0f, true);
    FallenLogHISM   = MakeHISM(TEXT("FallenLogHISM"),    9000.0f, 26000.0f, true);

    SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
    SunLight->SetupAttachment(RootScene);
    SunLight->SetRelativeRotation(FRotator(-32.0f, -38.0f, 0.0f));
    SunLight->Intensity = 8.5f;
    SunLight->bAtmosphereSunLight = true;
    SunLight->SetVolumetricScatteringIntensity(1.45f);

    SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
    SkyAtmosphere->SetupAttachment(RootScene);

    VolumetricCloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("VolumetricCloud"));
    VolumetricCloud->SetupAttachment(RootScene);

    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
    SkyLight->SetupAttachment(RootScene);
    SkyLight->bRealTimeCapture = true;
    SkyLight->Intensity = 1.15f;

    ValleyFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("ValleyFog"));
    ValleyFog->SetupAttachment(RootScene);
    ValleyFog->SetFogDensity(0.0018f);
    ValleyFog->SetFogHeightFalloff(0.06f);
    ValleyFog->SetVolumetricFog(true);
    ValleyFog->SetVolumetricFogScatteringDistribution(0.65f);
    ValleyFog->SetVolumetricFogExtinctionScale(1.2f);

    PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
    PostProcess->SetupAttachment(RootScene);
    PostProcess->bUnbound = true;
    PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
    PostProcess->Settings.AutoExposureMinBrightness = 0.22f;
    PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
    PostProcess->Settings.AutoExposureMaxBrightness = 2.6f;
    PostProcess->Settings.bOverride_BloomIntensity = true;
    PostProcess->Settings.BloomIntensity = 0.42f;
    PostProcess->Settings.bOverride_VignetteIntensity = true;
    PostProcess->Settings.VignetteIntensity = 0.24f;
    PostProcess->Settings.bOverride_ColorSaturation = true;
    PostProcess->Settings.ColorSaturation = FVector4(1.06f, 1.06f, 1.05f, 1.0f);

    CryoVaultBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CryoVaultBeaconLight"));
    CryoVaultBeaconLight->SetupAttachment(RootScene);
    CryoVaultBeaconLight->SetLightColor(FLinearColor(0.38f, 0.86f, 1.0f));
    CryoVaultBeaconLight->SetIntensity(3800.0f);
    CryoVaultBeaconLight->SetAttenuationRadius(1600.0f);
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

    // Gentle fire flicker & rain fall motion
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
    const int32 Tall = TallConiferHISM ? TallConiferHISM->GetInstanceCount() : 0;
    const int32 Med  = MedConiferHISM  ? MedConiferHISM->GetInstanceCount()  : 0;
    return Tall + Med;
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

    const float Wdx = Xm - (-160.0f);
    const float Wdy = Ym - (-60.0f);
    const float WatchtowerDistSq = Wdx * Wdx + Wdy * Wdy;
    const float WatchtowerRidge = 23.0f * FMath::Exp(-WatchtowerDistSq / (62.0f * 62.0f));

    float Height = Base + CreekCarve + WatchtowerRidge;

    const float Cdx = Xm;
    const float Cdy = Ym - (-200.0f);
    const float CampAlpha = FMath::Exp(-(Cdx * Cdx + Cdy * Cdy) / (26.0f * 26.0f));
    Height = FMath::Lerp(Height, 2.0f, CampAlpha);

    const float Ndx = Xm;
    const float Ndy = Ym - 180.0f;
    const float NorthAlpha = FMath::Exp(-(Ndx * Ndx + Ndy * Ndy) / (22.0f * 22.0f));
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

    UE_LOG(LogTemp, Display, TEXT("[RF_WORLD] Assets loaded: TerrainMat=%d WaterMat=%d FirTree=%d FirMed=%d Boulder=%d Cliff=%d Car=%d"),
        TerrainMat != nullptr ? 1 : 0,
        WaterMat != nullptr ? 1 : 0,
        FirTreeMesh != nullptr ? 1 : 0,
        FirMedMesh != nullptr ? 1 : 0,
        BoulderMesh != nullptr ? 1 : 0,
        CliffMesh != nullptr ? 1 : 0,
        CoveredCarMesh != nullptr ? 1 : 0);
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
    UStaticMesh* Chosen = Mesh ? Mesh : CubeMesh.Get();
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

UStaticMeshComponent* ARiverValleyWorld::SpawnBoxPart(
    const FVector& LocationCm,
    const FVector& ScaleUnits,
    const FRotator& Rotation,
    UMaterialInterface* Mat,
    bool bEnableCollision)
{
    return SpawnMeshPart(CubeMesh, LocationCm, ScaleUnits, Rotation, Mat, bEnableCollision);
}

void ARiverValleyWorld::SpawnCoveredCar(const FVector& LocationCm, const FRotator& Rotation)
{
    if (!CoveredCarMesh)
    {
        SpawnBoxPart(LocationCm + FVector(0.0f, 0.0f, 80.0f), FVector(2.2f, 4.4f, 1.5f), Rotation, MI_CorrugatedIron ? MI_CorrugatedIron : GetOrCreateTintMaterial(FLinearColor(0.35f, 0.20f, 0.14f)), true);
        return;
    }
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

    constexpr int32 GridN = 180;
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
    TerrainMesh->SetMaterial(0, TerrainMat ? TerrainMat.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.18f, 0.28f, 0.14f))));

    // Winding translucent creek ribbon following the valley sine channel
    if (WaterRibbon)
    {
        constexpr int32 SegX = 160;
        constexpr int32 SegY = 4;
        constexpr float CreekHalfWidthM = 20.0f;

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
                WVerts.Add(FVector(Xm * 100.0f, Ym * 100.0f, -20.0f));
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
        WaterRibbon->SetMaterial(0, WaterMat ? WaterMat.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.08f, 0.30f, 0.42f))));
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
    // Use lush full-needle fir_sapling_medium across Tall (scaled 1.35..1.95x) & Med (0.85..1.25x) for dense evergreen silhouette + 75+ FPS
    if (FirMedMesh) TallConiferHISM->SetStaticMesh(FirMedMesh);
    else if (FirTreeMesh) TallConiferHISM->SetStaticMesh(FirTreeMesh);
    else if (ConeMesh) TallConiferHISM->SetStaticMesh(ConeMesh);

    if (FirMedMesh) MedConiferHISM->SetStaticMesh(FirMedMesh);
    else if (ConeMesh) MedConiferHISM->SetStaticMesh(ConeMesh);

    if (FirSaplingMesh) SaplingHISM->SetStaticMesh(FirSaplingMesh);
    if (FernMesh) FernHISM->SetStaticMesh(FernMesh);
    if (GrassMesh) GrassHISM->SetStaticMesh(GrassMesh);

    if (BoulderMesh) BoulderHISM->SetStaticMesh(BoulderMesh);
    else if (SphereMesh) BoulderHISM->SetStaticMesh(SphereMesh);

    if (CoastRockMesh) CoastRockHISM->SetStaticMesh(CoastRockMesh);
    if (DeadLogMesh) FallenLogHISM->SetStaticMesh(DeadLogMesh);

    FRandomStream Rng(20260401);

    auto IsBlockedClearing = [](float Xm, float Ym) {
        if (FMath::Sqrt(Xm * Xm + (Ym + 200.0f) * (Ym + 200.0f)) < 26.0f) return true; // Cryo-Vault camp
        if (FMath::Sqrt((Xm + 160.0f) * (Xm + 160.0f) + (Ym + 60.0f) * (Ym + 60.0f)) < 22.0f) return true; // Watchtower
        if (FMath::Abs(Xm) < 16.0f && Ym > -55.0f && Ym < 210.0f) return true; // Highway Bridge + North Homestead
        return false;
    };

    // Lush full-needle Conifer Trees (~580 instances, > 500 automation floor)
    for (int32 i = 0; i < 660; ++i)
    {
        const float Xm = Rng.FRandRange(-420.0f, 420.0f);
        const float Ym = Rng.FRandRange(-420.0f, 420.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        if (Zm < -0.2f || IsBlockedClearing(Xm, Ym)) continue;

        const float Roll = Rng.GetFraction();
        const float Yaw = Rng.FRandRange(0.0f, 360.0f);
        const float Pitch = Rng.FRandRange(-2.0f, 2.0f);
        const float Scale = Rng.FRandRange(0.85f, 1.30f);
        const FVector Loc(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 10.0f);

        if (Roll < 0.48f)
        {
            TallConiferHISM->AddInstance(FTransform(FRotator(Pitch, Yaw, 0.0f), Loc, FVector(Scale * 1.45f)));
        }
        else if (Roll < 0.86f)
        {
            MedConiferHISM->AddInstance(FTransform(FRotator(Pitch, Yaw, 0.0f), Loc, FVector(Scale * 0.95f)));
        }
        else if (FirSaplingMesh)
        {
            SaplingHISM->AddInstance(FTransform(FRotator(Pitch, Yaw, 0.0f), Loc, FVector(Scale * 1.35f)));
        }
    }

    // Hero foreground & creekside saplings, ferns, and meadow grass tufts
    if (FernMesh)
    {
        for (int32 i = 0; i < 720; ++i)
        {
            const bool bClusterNearCamp = (i < 180);
            const float Xm = bClusterNearCamp ? Rng.FRandRange(-90.0f, 90.0f) : Rng.FRandRange(-360.0f, 360.0f);
            const float Ym = bClusterNearCamp ? Rng.FRandRange(-240.0f, 220.0f) : Rng.FRandRange(-360.0f, 360.0f);
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            if (Zm < -0.35f) continue;
            if (FMath::Abs(Xm) < 6.0f && Ym > -45.0f && Ym < 190.0f) continue;

            const float S = Rng.FRandRange(1.05f, 1.75f);
            FernHISM->AddInstance(FTransform(
                FRotator(Rng.FRandRange(-5.0f, 5.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-5.0f, 5.0f)),
                FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 4.0f),
                FVector(S)));
        }
    }

    if (GrassMesh)
    {
        for (int32 i = 0; i < 1800; ++i)
        {
            const bool bHeroBelt = (i < 900);
            const float Xm = bHeroBelt ? Rng.FRandRange(-70.0f, 70.0f) : Rng.FRandRange(-300.0f, 300.0f);
            const float Ym = bHeroBelt ? Rng.FRandRange(-230.0f, 220.0f) : Rng.FRandRange(-300.0f, 300.0f);
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            if (Zm < -0.15f) continue;
            if (FMath::Abs(Xm) < 5.0f && Ym > -45.0f && Ym < 185.0f) continue;

            const float S = Rng.FRandRange(2.6f, 4.4f);
            GrassHISM->AddInstance(FTransform(
                FRotator(0.0f, Rng.FRandRange(0.0f, 360.0f), 0.0f),
                FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 2.0f),
                FVector(S)));
        }
    }

    // Photogrammetry Boulders (> 150 instances)
    for (int32 i = 0; i < 240; ++i)
    {
        const float Xm = Rng.FRandRange(-400.0f, 400.0f);
        const float Ym = (i < 110) ? (12.0f * FMath::Sin(Xm * 0.015f) + Rng.FRandRange(-24.0f, 24.0f)) : Rng.FRandRange(-400.0f, 400.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        if (IsBlockedClearing(Xm, Ym)) continue;

        const float S = Rng.FRandRange(0.75f, 2.15f);
        BoulderHISM->AddInstance(FTransform(
            FRotator(Rng.FRandRange(-8.0f, 8.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-8.0f, 8.0f)),
            FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 12.0f * S),
            FVector(S * 1.15f, S, S * 0.88f)));
    }

    // Creek bank rock formations
    if (CoastRockMesh)
    {
        for (int32 i = 0; i < 38; ++i)
        {
            const float Xm = Rng.FRandRange(-360.0f, 360.0f);
            if (FMath::Abs(Xm) < 22.0f) continue;
            const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
            const float Ym = 12.0f * FMath::Sin(Xm * 0.015f) + Side * Rng.FRandRange(14.0f, 24.0f);
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            const float S = Rng.FRandRange(0.45f, 0.85f);
            CoastRockHISM->AddInstance(FTransform(
                FRotator(Rng.FRandRange(-5.0f, 5.0f), Rng.FRandRange(0.0f, 360.0f), 0.0f),
                FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 18.0f),
                FVector(S)));
        }
    }

    // Fallen deadwood logs
    if (DeadLogMesh)
    {
        for (int32 i = 0; i < 56; ++i)
        {
            const float Xm = Rng.FRandRange(-340.0f, 340.0f);
            const float Ym = Rng.FRandRange(-340.0f, 340.0f);
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            if (Zm < 0.0f || IsBlockedClearing(Xm, Ym)) continue;
            const float S = Rng.FRandRange(0.9f, 1.6f);
            FallenLogHISM->AddInstance(FTransform(
                FRotator(Rng.FRandRange(-4.0f, 4.0f), Rng.FRandRange(0.0f, 360.0f), 0.0f),
                FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f + 6.0f),
                FVector(S)));
        }
    }

    // Valley perimeter monumental cliffs
    if (CliffMesh)
    {
        struct FCliffSpot { float Xm, Ym, Yaw, Scale; };
        const FCliffSpot Cliffs[] = {
            { -420.0f, -260.0f,  75.0f, 1.9f },
            { -430.0f,    0.0f,  95.0f, 2.1f },
            { -410.0f,  260.0f, 115.0f, 1.9f },
            {  420.0f, -240.0f, -85.0f, 1.9f },
            {  430.0f,   20.0f,-100.0f, 2.1f },
            {  400.0f,  280.0f,-125.0f, 1.8f },
            { -240.0f,  420.0f, 175.0f, 2.0f },
            {    0.0f,  440.0f, 180.0f, 2.2f },
            {  240.0f,  420.0f,-172.0f, 2.0f },
            { -230.0f, -120.0f,  55.0f, 1.4f }
        };
        for (const FCliffSpot& C : Cliffs)
        {
            const float Zm = GetValleyHeightMeters(C.Xm, C.Ym);
            SpawnMeshPart(CliffMesh, FVector(C.Xm * 100.0f, C.Ym * 100.0f, Zm * 100.0f - 90.0f), FVector(C.Scale), FRotator(0.0f, C.Yaw, 0.0f), nullptr, false);
        }
    }
}

void ARiverValleyWorld::BuildLandmarksAndArchives()
{
    UMaterialInterface* ConcreteMat = MI_ConcreteMoss ? MI_ConcreteMoss.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.45f, 0.44f, 0.42f)));
    UMaterialInterface* IronMat     = MI_CorrugatedIron ? MI_CorrugatedIron.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.32f, 0.36f, 0.40f)));
    UMaterialInterface* TimberMat   = MI_TimberPlanks ? MI_TimberPlanks.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.48f, 0.32f, 0.18f)));
    UMaterialInterface* BarkMat     = MI_BarkLog ? MI_BarkLog.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.30f, 0.20f, 0.12f)));
    UMaterialInterface* RelicMat    = MI_RelicTarp ? MI_RelicTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.18f, 0.65f, 0.72f)));
    UMaterialInterface* ArchiveMat  = GetOrCreateTintMaterial(FLinearColor(0.22f, 0.82f, 0.96f));

    // 1. Cryo-Vault 14 (South Bank 0, -200)
    const float VaultZ = GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    SpawnBoxPart(FVector(0.0f, -21050.0f, VaultZ + 170.0f), FVector(7.8f, 9.6f, 3.6f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(0.0f, -21050.0f, VaultZ + 358.0f), FVector(8.2f, 10.0f, 0.35f), FRotator::ZeroRotator, IronMat, true);
    // Wing walls & entrance blast frame
    SpawnBoxPart(FVector(-320.0f, -20460.0f, VaultZ + 140.0f), FVector(1.4f, 2.8f, 2.9f), FRotator(0.0f, -15.0f, 0.0f), ConcreteMat, true);
    SpawnBoxPart(FVector( 320.0f, -20460.0f, VaultZ + 140.0f), FVector(1.4f, 2.8f, 2.9f), FRotator(0.0f,  15.0f, 0.0f), ConcreteMat, true);
    SpawnBoxPart(FVector(-120.0f, -20320.0f, VaultZ + 160.0f), FVector(2.8f, 0.35f, 2.7f), FRotator(-24.0f, 32.0f, 0.0f), IronMat, true);
    CryoVaultBeaconLight->SetWorldLocation(FVector(0.0f, -20280.0f, VaultZ + 260.0f));

    // Dressing around Cryo-Vault clearing (abandoned evacuation car, toolbox, medbox, drums)
    SpawnCoveredCar(FVector(-720.0f, -19350.0f, GetValleyHeightMeters(-7.2f, -193.5f) * 100.0f - 4.0f), FRotator(0.0f, -36.0f, 0.0f));
    SpawnMeshPart(BarrelMesh, FVector(380.0f, -20420.0f, VaultZ), FVector(1.0f), FRotator(0.0f, 22.0f, 0.0f), nullptr, true);
    SpawnMeshPart(BarrelMesh, FVector(455.0f, -20480.0f, VaultZ), FVector(1.0f), FRotator(0.0f, 80.0f, 0.0f), nullptr, true);
    SpawnMeshPart(MedicalBoxMesh, FVector(-390.0f, -20320.0f, VaultZ + 2.0f), FVector(1.1f), FRotator(0.0f, 18.0f, 0.0f), nullptr, false);
    SpawnMeshPart(MedicalBoxLidMesh, FVector(-390.0f, -20320.0f, VaultZ + 2.0f), FVector(1.1f), FRotator(-42.0f, 18.0f, 0.0f), nullptr, false);
    SpawnMeshPart(MetalToolboxMesh, FVector(285.0f, -20180.0f, VaultZ + 1.0f), FVector(1.05f), FRotator(0.0f, -28.0f, 0.0f), nullptr, false);

    // 2. Timber Watchtower (-160, -60) with heavy log pillars, plank deck, iron gable roof, ramp & lantern
    const float TowerGroundZ = GetValleyHeightMeters(-160.0f, -60.0f) * 100.0f;
    const float DeckZ = TowerGroundZ + 1000.0f;
    const FVector PillarOffsets[4] = { {-250,-250,0}, {250,-250,0}, {-250,250,0}, {250,250,0} };
    for (const FVector& PO : PillarOffsets)
    {
        SpawnBoxPart(FVector(-16000.0f + PO.X, -6000.0f + PO.Y, TowerGroundZ + 670.0f), FVector(0.55f, 0.55f, 13.4f), FRotator::ZeroRotator, BarkMat, true);
    }
    SpawnBoxPart(FVector(-16000.0f, -6000.0f, TowerGroundZ + 480.0f), FVector(5.2f, 5.2f, 0.25f), FRotator::ZeroRotator, BarkMat, true);
    SpawnBoxPart(FVector(-16000.0f, -6000.0f, DeckZ), FVector(6.8f, 6.8f, 0.45f), FRotator::ZeroRotator, TimberMat, true);
    // Waist rails + cabin roof
    SpawnBoxPart(FVector(-16000.0f, -5690.0f, DeckZ + 105.0f), FVector(6.6f, 0.2f, 0.25f), FRotator::ZeroRotator, TimberMat, true);
    SpawnBoxPart(FVector(-16310.0f, -6000.0f, DeckZ + 105.0f), FVector(0.2f, 6.6f, 0.25f), FRotator::ZeroRotator, TimberMat, true);
    SpawnBoxPart(FVector(-15690.0f, -6000.0f, DeckZ + 105.0f), FVector(0.2f, 6.6f, 0.25f), FRotator::ZeroRotator, TimberMat, true);
    SpawnBoxPart(FVector(-16000.0f, -6000.0f, DeckZ + 335.0f), FVector(7.2f, 7.2f, 0.35f), FRotator(6.0f, 0.0f, 0.0f), IronMat, true);
    // Climbable ramp + support beams
    SpawnBoxPart(FVector(-16000.0f, -7560.0f, TowerGroundZ + 485.0f), FVector(27.5f, 3.6f, 0.45f), FRotator(21.6f, 90.0f, 0.0f), TimberMat, true);
    WatchtowerLanternLight->SetWorldLocation(FVector(-16000.0f, -6000.0f, DeckZ + 250.0f));
    SpawnMeshPart(BarrelMesh, FVector(-15820.0f, -5820.0f, DeckZ + 22.0f), FVector(0.85f), FRotator::ZeroRotator, nullptr, true);
    SpawnMeshPart(HandsawMesh, FVector(-15920.0f, -5920.0f, DeckZ + 30.0f), FVector(1.0f), FRotator(0.0f, 30.0f, 0.0f), nullptr, false);

    // 3. Collapsed Highway Bridge (X=0, Y=-35..+185, gap at Y=+15..+45)
    for (int32 p = 0; p < 5; ++p)
    {
        const float Py = -3000.0f + p * 5200.0f;
        SpawnBoxPart(FVector(0.0f, Py, 0.0f), FVector(2.6f, 1.9f, 8.6f), FRotator::ZeroRotator, ConcreteMat, true);
    }
    // South span + approach ramp + Jersey barriers
    SpawnBoxPart(FVector(0.0f, -1000.0f, 430.0f), FVector(7.6f, 50.0f, 0.8f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(-355.0f, -1000.0f, 515.0f), FVector(0.45f, 50.0f, 0.9f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector( 355.0f, -1000.0f, 515.0f), FVector(0.45f, 50.0f, 0.9f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(0.0f, -4400.0f, 295.0f), FVector(18.5f, 7.2f, 0.7f), FRotator(8.5f, 90.0f, 0.0f), ConcreteMat, true);
    // North span + Jersey barriers + wrecked car
    SpawnBoxPart(FVector(0.0f, 11200.0f, 430.0f), FVector(7.6f, 134.0f, 0.8f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(-355.0f, 11200.0f, 515.0f), FVector(0.45f, 134.0f, 0.9f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector( 355.0f, 11200.0f, 515.0f), FVector(0.45f, 134.0f, 0.9f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(0.0f, 18400.0f, 390.0f), FVector(11.0f, 7.2f, 0.7f), FRotator(-3.6f, 90.0f, 0.0f), ConcreteMat, true);
    SpawnCoveredCar(FVector(145.0f, 9800.0f, 470.0f), FRotator(0.0f, 14.0f, 0.0f));

    // Bridge gap plank runs North-South along +Y (Scale.X = 32m, Yaw = 90)
    BridgePlankWalkway = SpawnBoxPart(FVector(0.0f, 3000.0f, 435.0f), FVector(32.0f, 2.5f, 0.35f), FRotator(0.0f, 90.0f, 0.0f), TimberMat, false);
    if (BridgePlankWalkway) BridgePlankWalkway->SetVisibility(false);

    RelicTarpMesh = SpawnBoxPart(GetBridgeRelicPosCm(), FVector(2.0f, 1.5f, 0.75f), FRotator(0.0f, 20.0f, 0.0f), RelicMat, false);

    // 4. Eight River Valley Archive Beacons (ARC_RV_01..08)
    struct FArchiveLoc { const TCHAR* Id; const TCHAR* Label; FVector PosCm; };
    const FArchiveLoc ArchiveSpots[8] = {
        { TEXT("ARC_RV_01"), TEXT("休眠舱检修门内侧"), FVector(260.0f, -20250.0f, VaultZ + 110.0f) },
        { TEXT("ARC_RV_02"), TEXT("林地瞭望塔桌肚"), FVector(-15850.0f, -5850.0f, DeckZ + 90.0f) },
        { TEXT("ARC_RV_03"), TEXT("坍塌桥南端水泥墩"), FVector(260.0f, -3100.0f, GetValleyHeightMeters(2.6f, -31.0f) * 100.0f + 100.0f) },
        { TEXT("ARC_RV_04"), TEXT("断桥北端防水篷布旁"), FVector(-200.0f, 17800.0f, GetValleyHeightMeters(-2.0f, 178.0f) * 100.0f + 100.0f) },
        { TEXT("ARC_RV_05"), TEXT("断桥废弃货车遮阳板"), FVector(160.0f, 9800.0f, 700.0f) },
        { TEXT("ARC_RV_06"), TEXT("瞭望塔木栏杆刻痕"), FVector(-16220.0f, -6220.0f, DeckZ + 110.0f) },
        { TEXT("ARC_RV_07"), TEXT("休眠舱外通风井电箱"), FVector(-480.0f, -20600.0f, VaultZ + 120.0f) },
        { TEXT("ARC_RV_08"), TEXT("河滩石缝密封袋"), FVector(3800.0f, -400.0f, GetValleyHeightMeters(38.0f, -4.0f) * 100.0f + 80.0f) }
    };

    for (const FArchiveLoc& Spot : ArchiveSpots)
    {
        UStaticMeshComponent* Comp = SpawnBoxPart(Spot.PosCm, FVector(0.45f, 0.35f, 0.52f), FRotator(12.0f, 35.0f, 0.0f), ArchiveMat, false);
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
    float SunPitch = -32.0f;
    float Intensity = 9.0f;
    FLinearColor LightColor(1.0f, 0.94f, 0.86f);
    float SkyIntensity = 1.15f;

    if (!bNight)
    {
        const float T = Phase / FMath::Max(0.05f, DayRatio);
        SunPitch = -FMath::Lerp(14.0f, 166.0f, T);
        const float Elev = FMath::Sin(T * PI);
        Intensity = 3.8f + 6.8f * Elev;
        LightColor = FMath::Lerp(FLinearColor(1.0f, 0.72f, 0.45f), FLinearColor(1.0f, 0.96f, 0.90f), FMath::Clamp(Elev * 1.4f, 0.0f, 1.0f));
        SkyIntensity = 0.85f + 0.55f * Elev;
    }
    else
    {
        const float T = (Phase - DayRatio) / FMath::Max(0.05f, 1.0f - DayRatio);
        SunPitch = -FMath::Lerp(24.0f, 156.0f, T);
        Intensity = 0.95f;
        LightColor = FLinearColor(0.46f, 0.64f, 0.96f);
        SkyIntensity = 0.48f;
    }

    float FogDensity = 0.0014f;
    FLinearColor FogInscatter(0.62f, 0.74f, 0.88f);
    float RainLevel = 0.0f;
    switch (Session.GetWeather())
    {
        case ReclaimedFrontier::WeatherType::Rain:
            Intensity *= 0.42f;
            FogDensity = 0.0072f;
            FogInscatter = FLinearColor(0.32f, 0.39f, 0.46f);
            RainLevel = 1.0f;
            break;
        case ReclaimedFrontier::WeatherType::Fog:
            Intensity *= 0.58f;
            FogDensity = 0.016f;
            FogInscatter = FLinearColor(0.76f, 0.82f, 0.86f);
            RainLevel = 0.35f;
            break;
        case ReclaimedFrontier::WeatherType::ColdSnap:
            FogDensity = 0.0052f;
            LightColor = FLinearColor(0.76f, 0.89f, 1.0f);
            FogInscatter = FLinearColor(0.56f, 0.72f, 0.88f);
            break;
        default:
            break;
    }

    if (SunLight)
    {
        SunLight->SetRelativeRotation(FRotator(SunPitch, -40.0f, 0.0f));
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
    UMaterialInterface* IronMat     = MI_CorrugatedIron ? MI_CorrugatedIron.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.32f, 0.36f, 0.40f)));
    UMaterialInterface* TimberMat   = MI_TimberPlanks ? MI_TimberPlanks.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.48f, 0.32f, 0.18f)));
    UMaterialInterface* BarkMat     = MI_BarkLog ? MI_BarkLog.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.30f, 0.20f, 0.12f)));
    UMaterialInterface* LeatherMat  = MI_LeatherTarp ? MI_LeatherTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.55f, 0.42f, 0.25f)));
    UMaterialInterface* RelicMat    = MI_RelicTarp ? MI_RelicTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.18f, 0.65f, 0.72f)));
    UMaterialInterface* SoilMat     = GetOrCreateTintMaterial(FLinearColor(0.20f, 0.14f, 0.08f));

    auto AddPart = [&](UStaticMesh* Mesh, const FVector& Offset, const FVector& Scale, const FRotator& Rot, UMaterialInterface* Mat, bool bColl = true) {
        if (UStaticMeshComponent* P = SpawnMeshPart(Mesh, BasePosCm + Offset, Scale, Rot, Mat, bColl))
        {
            OutGroup.Parts.Add(P);
            return P;
        }
        return static_cast<UStaticMeshComponent*>(nullptr);
    };

    auto AddFireGlow = [&](const FVector& FlameOffset, float LightHeight) {
        UMaterialInterface* GlowMat = FlameMat ? FlameMat.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(1.0f, 0.45f, 0.10f)));
        AddPart(PlaneMesh, FlameOffset, FVector(0.65f, 0.65f, 0.85f), FRotator(90.0f, 0.0f, 0.0f), GlowMat, false);
        AddPart(PlaneMesh, FlameOffset, FVector(0.65f, 0.65f, 0.85f), FRotator(90.0f, 90.0f, 0.0f), GlowMat, false);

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
        for (int32 r = 0; r < 6; ++r)
        {
            const float Ang = r * (360.0f / 6.0f);
            const FVector Off(FMath::Cos(FMath::DegreesToRadians(Ang)) * 58.0f, FMath::Sin(FMath::DegreesToRadians(Ang)) * 58.0f, -4.0f);
            AddPart(BoulderMesh ? BoulderMesh.Get() : SphereMesh.Get(), Off, BoulderMesh ? FVector(0.24f) : FVector(0.32f), FRotator(0.0f, Ang, 0.0f), BoulderMesh ? nullptr : ConcreteMat, false);
        }
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 12.0f), FVector(0.95f, 0.22f, 0.18f), FRotator(12.0f, 35.0f, 0.0f), BarkMat, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 14.0f), FVector(0.95f, 0.22f, 0.18f), FRotator(-12.0f, -45.0f, 0.0f), BarkMat, true);
        AddFireGlow(FVector(0.0f, 0.0f, 48.0f), 115.0f);
    }
    else if (StructId == TEXT("bp_lean_to"))
    {
        AddPart(CubeMesh, FVector(-110.0f, -95.0f, 95.0f), FVector(0.18f, 0.18f, 2.0f), FRotator(0.0f, 0.0f, 0.0f), BarkMat, true);
        AddPart(CubeMesh, FVector( 110.0f, -95.0f, 95.0f), FVector(0.18f, 0.18f, 2.0f), FRotator(0.0f, 0.0f, 0.0f), BarkMat, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 125.0f), FVector(2.8f, 2.6f, 0.12f), FRotator(28.0f, 90.0f, 0.0f), LeatherMat, true);
    }
    else if (StructId == TEXT("mod_foundation") || StructId == TEXT("mod_stone_foundation"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 18.0f), FVector(2.85f, 2.85f, 0.38f), FRotator::ZeroRotator, StructId == TEXT("mod_stone_foundation") ? ConcreteMat : TimberMat, true);
    }
    else if (StructId == TEXT("mod_wall"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 145.0f), FVector(2.85f, 0.28f, 2.55f), FRotator::ZeroRotator, TimberMat, true);
    }
    else if (StructId == TEXT("mod_window_wall"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 55.0f), FVector(2.85f, 0.28f, 0.95f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector(-108.0f, 0.0f, 155.0f), FVector(0.70f, 0.28f, 1.15f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector( 108.0f, 0.0f, 155.0f), FVector(0.70f, 0.28f, 1.15f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 240.0f), FVector(2.85f, 0.28f, 0.65f), FRotator::ZeroRotator, TimberMat, true);
    }
    else if (StructId == TEXT("mod_doorway"))
    {
        AddPart(CubeMesh, FVector(-105.0f, 0.0f, 145.0f), FVector(0.75f, 0.28f, 2.55f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector( 105.0f, 0.0f, 145.0f), FVector(0.75f, 0.28f, 2.55f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 245.0f), FVector(2.85f, 0.28f, 0.55f), FRotator::ZeroRotator, TimberMat, true);
        OutGroup.DoorPanel = AddPart(CubeMesh, FVector(0.0f, 0.0f, 118.0f), FVector(1.32f, 0.16f, 2.1f), FRotator::ZeroRotator, BarkMat, true);
    }
    else if (StructId == TEXT("mod_tarp_roof"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 285.0f), FVector(3.15f, 3.15f, 0.22f), FRotator(4.0f, 0.0f, 0.0f), RelicMat, true);
    }
    else if (StructId == TEXT("mod_roof") || StructId == TEXT("mod_gable_roof"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 285.0f), FVector(3.0f, 3.0f, 0.26f), FRotator(6.0f, 0.0f, 0.0f), TimberMat, true);
    }
    else if (StructId == TEXT("mod_spike_fence"))
    {
        for (int32 s = -2; s <= 2; ++s)
        {
            AddPart(CubeMesh, FVector(s * 52.0f, 0.0f, 85.0f), FVector(0.22f, 0.22f, 1.9f), FRotator(22.0f, 0.0f, 0.0f), BarkMat, true);
        }
    }
    else if (StructId == TEXT("fac_charcoal_kiln"))
    {
        AddPart(CylinderMesh, FVector(0.0f, 0.0f, 75.0f), FVector(1.75f, 1.75f, 1.45f), FRotator::ZeroRotator, ConcreteMat, true);
        AddPart(CylinderMesh, FVector(0.0f, 0.0f, 165.0f), FVector(0.45f, 0.45f, 0.65f), FRotator::ZeroRotator, IronMat, true);
        AddFireGlow(FVector(0.0f, 80.0f, 40.0f), 110.0f);
    }
    else if (StructId == TEXT("fac_clay_kiln"))
    {
        AddPart(SphereMesh, FVector(0.0f, 0.0f, 75.0f), FVector(1.9f, 1.9f, 1.4f), FRotator::ZeroRotator, ConcreteMat, true);
        AddPart(CeramicPotMesh, FVector(105.0f, 45.0f, 0.0f), FVector(0.95f), FRotator(0.0f, 25.0f, 0.0f), nullptr, false);
        AddPart(CeramicPotMesh, FVector(120.0f, -25.0f, 0.0f), FVector(0.80f), FRotator(0.0f, 110.0f, 0.0f), nullptr, false);
        AddFireGlow(FVector(0.0f, 85.0f, 42.0f), 110.0f);
    }
    else if (StructId == TEXT("fac_smelter"))
    {
        AddPart(BarrelStoveMesh ? BarrelStoveMesh.Get() : CylinderMesh.Get(), FVector(0.0f, 0.0f, BarrelStoveMesh ? 0.0f : 65.0f), FVector(1.4f), FRotator::ZeroRotator, nullptr, true);
        AddPart(ConcreteMat ? CubeMesh.Get() : CubeMesh.Get(), FVector(0.0f, 0.0f, 12.0f), FVector(1.6f, 1.6f, 0.25f), FRotator::ZeroRotator, ConcreteMat, true);
        AddFireGlow(FVector(0.0f, 38.0f, 48.0f), 120.0f);
    }
    else if (StructId == TEXT("fac_forge"))
    {
        AddPart(CubeMesh, FVector(-45.0f, 0.0f, 55.0f), FVector(1.65f, 1.45f, 1.1f), FRotator::ZeroRotator, ConcreteMat, true);
        AddPart(CubeMesh, FVector(85.0f, 0.0f, 48.0f), FVector(0.95f, 0.55f, 0.85f), FRotator::ZeroRotator, IronMat, true);
        AddPart(HammerMesh, FVector(85.0f, 0.0f, 98.0f), FVector(1.1f), FRotator(90.0f, 35.0f, 0.0f), nullptr, false);
        AddFireGlow(FVector(-45.0f, 55.0f, 95.0f), 140.0f);
    }
    else if (StructId == TEXT("fac_workbench"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 46.0f), FVector(2.2f, 1.15f, 0.88f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(HandsawMesh, FVector(-40.0f, -15.0f, 94.0f), FVector(1.0f), FRotator(0.0f, 22.0f, 90.0f), nullptr, false);
        AddPart(MetalToolboxMesh, FVector(52.0f, 10.0f, 91.0f), FVector(1.0f), FRotator(0.0f, -18.0f, 0.0f), nullptr, false);
    }
    else if (StructId == TEXT("bp_rain_collector"))
    {
        AddPart(BarrelMesh, FVector(0.0f, 0.0f, 0.0f), FVector(1.15f), FRotator::ZeroRotator, nullptr, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 118.0f), FVector(1.7f, 1.7f, 0.14f), FRotator(8.0f, 0.0f, 0.0f), LeatherMat, true);
    }
    else if (StructId == TEXT("bp_farm_plot"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 10.0f), FVector(2.75f, 2.75f, 0.22f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 18.0f), FVector(2.45f, 2.45f, 0.14f), FRotator::ZeroRotator, SoilMat, false);
        for (int32 r = 0; r < 3; ++r)
        {
            UStaticMeshComponent* CropComp = AddPart(FernMesh ? FernMesh.Get() : ConeMesh.Get(), FVector((r - 1) * 72.0f, 0.0f, 24.0f), FVector(0.01f), FRotator(0.0f, r * 45.0f, 0.0f), nullptr, false);
            if (CropComp)
            {
                CropComp->SetVisibility(false);
                OutGroup.CropPlants.Add(CropComp);
            }
        }
    }
    else if (StructId == TEXT("fac_stone_hearth"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 70.0f), FVector(1.75f, 1.45f, 1.35f), FRotator::ZeroRotator, ConcreteMat, true);
        AddFireGlow(FVector(0.0f, 65.0f, 52.0f), 115.0f);
    }
    else if (StructId == TEXT("fac_hide_bed"))
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 26.0f), FVector(1.35f, 2.25f, 0.35f), FRotator::ZeroRotator, TimberMat, true);
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 44.0f), FVector(1.25f, 2.10f, 0.18f), FRotator::ZeroRotator, LeatherMat, false);
    }
    else
    {
        AddPart(CubeMesh, FVector(0.0f, 0.0f, 65.0f), FVector(1.6f, 1.3f, 1.25f), FRotator::ZeroRotator, TimberMat, true);
    }
}

void ARiverValleyWorld::BuildWildlifeVisual(const FString& SpeciesId, const FVector& BasePosCm, FWildlifeVisualGroup& OutGroup)
{
    UMaterialInterface* FurMat = GetOrCreateTintMaterial(
        SpeciesId == TEXT("wild_wolf")   ? FLinearColor(0.28f, 0.30f, 0.34f) :
        SpeciesId == TEXT("wild_rabbit") ? FLinearColor(0.68f, 0.62f, 0.56f) :
                                           FLinearColor(0.56f, 0.36f, 0.19f));
    UMaterialInterface* AccentMat = GetOrCreateTintMaterial(
        SpeciesId == TEXT("wild_wolf")   ? FLinearColor(0.95f, 0.68f, 0.22f) :
        SpeciesId == TEXT("wild_rabbit") ? FLinearColor(0.92f, 0.88f, 0.84f) :
                                           FLinearColor(0.84f, 0.74f, 0.58f));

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

    if (SpeciesId == TEXT("wild_rabbit"))
    {
        AddWPart(SphereMesh, FVector(0.0f, 0.0f, 22.0f), FVector(0.42f, 0.52f, 0.34f), FRotator::ZeroRotator, FurMat);
        AddWPart(SphereMesh, FVector(0.0f, 22.0f, 34.0f), FVector(0.25f, 0.28f, 0.24f), FRotator::ZeroRotator, FurMat);
        AddWPart(CubeMesh, FVector(-6.0f, 20.0f, 54.0f), FVector(0.06f, 0.08f, 0.26f), FRotator(10.0f, 0.0f, 0.0f), FurMat);
        AddWPart(CubeMesh, FVector( 6.0f, 20.0f, 54.0f), FVector(0.06f, 0.08f, 0.26f), FRotator(10.0f, 0.0f, 0.0f), FurMat);
        AddWPart(SphereMesh, FVector(0.0f, -26.0f, 20.0f), FVector(0.12f, 0.12f, 0.12f), FRotator::ZeroRotator, AccentMat);
    }
    else if (SpeciesId == TEXT("wild_wolf"))
    {
        AddWPart(CubeMesh, FVector(0.0f, 0.0f, 64.0f), FVector(0.46f, 1.18f, 0.48f), FRotator::ZeroRotator, FurMat);
        AddWPart(CubeMesh, FVector(0.0f, 68.0f, 82.0f), FVector(0.30f, 0.46f, 0.30f), FRotator(-10.0f, 0.0f, 0.0f), FurMat);
        AddWPart(ConeMesh, FVector(-9.0f, 56.0f, 102.0f), FVector(0.08f, 0.08f, 0.16f), FRotator::ZeroRotator, FurMat);
        AddWPart(ConeMesh, FVector( 9.0f, 56.0f, 102.0f), FVector(0.08f, 0.08f, 0.16f), FRotator::ZeroRotator, FurMat);
        AddWPart(CubeMesh, FVector(0.0f, -72.0f, 58.0f), FVector(0.12f, 0.48f, 0.12f), FRotator(28.0f, 0.0f, 0.0f), FurMat);
        AddWPart(SphereMesh, FVector(-7.0f, 88.0f, 88.0f), FVector(0.05f, 0.05f, 0.05f), FRotator::ZeroRotator, AccentMat);
        AddWPart(SphereMesh, FVector( 7.0f, 88.0f, 88.0f), FVector(0.05f, 0.05f, 0.05f), FRotator::ZeroRotator, AccentMat);
        const FVector LegPos[4] = { {-16,38,32}, {16,38,32}, {-16,-38,32}, {16,-38,32} };
        for (const FVector& LP : LegPos)
        {
            AddWPart(CylinderMesh, LP, FVector(0.11f, 0.11f, 0.62f), FRotator::ZeroRotator, FurMat, true);
        }
    }
    else
    {
        // Articulated Sika Deer
        AddWPart(CubeMesh, FVector(0.0f, 0.0f, 88.0f), FVector(0.50f, 1.32f, 0.56f), FRotator::ZeroRotator, FurMat);
        AddWPart(CubeMesh, FVector(0.0f, 58.0f, 122.0f), FVector(0.24f, 0.28f, 0.52f), FRotator(-24.0f, 0.0f, 0.0f), FurMat);
        AddWPart(CubeMesh, FVector(0.0f, 76.0f, 146.0f), FVector(0.26f, 0.42f, 0.24f), FRotator::ZeroRotator, FurMat);
        AddWPart(CubeMesh, FVector(-14.0f, 72.0f, 174.0f), FVector(0.05f, 0.05f, 0.42f), FRotator(15.0f, 0.0f, -22.0f), AccentMat);
        AddWPart(CubeMesh, FVector( 14.0f, 72.0f, 174.0f), FVector(0.05f, 0.05f, 0.42f), FRotator(15.0f, 0.0f,  22.0f), AccentMat);
        AddWPart(SphereMesh, FVector(0.0f, -68.0f, 92.0f), FVector(0.18f, 0.18f, 0.18f), FRotator::ZeroRotator, AccentMat);
        const FVector LegPos[4] = { {-18,45,42}, {18,45,42}, {-18,-45,42}, {18,-45,42} };
        for (const FVector& LP : LegPos)
        {
            AddWPart(CylinderMesh, LP, FVector(0.10f, 0.10f, 0.84f), FRotator::ZeroRotator, FurMat, true);
        }
    }
    OutGroup.PrevLocation = BasePosCm;
}

UStaticMesh* ARiverValleyWorld::GetPreviewMeshForBlueprint(const FString& BpId, FVector& OutScale, float& OutZOffsetCm) const
{
    OutScale = FVector(2.2f, 2.2f, 1.6f);
    OutZOffsetCm = 80.0f;

    if (BpId == TEXT("bp_campfire")) { OutScale = FVector(1.0f, 1.0f, 0.45f); OutZOffsetCm = 22.0f; return CylinderMesh; }
    if (BpId == TEXT("bp_lean_to")) { OutScale = FVector(2.6f, 2.6f, 1.6f); OutZOffsetCm = 80.0f; return CubeMesh; }
    if (BpId == TEXT("mod_foundation") || BpId == TEXT("mod_stone_foundation")) { OutScale = FVector(2.85f, 2.85f, 0.38f); OutZOffsetCm = 18.0f; return CubeMesh; }
    if (BpId == TEXT("mod_wall") || BpId == TEXT("mod_doorway") || BpId == TEXT("mod_window_wall")) { OutScale = FVector(2.85f, 0.28f, 2.55f); OutZOffsetCm = 145.0f; return CubeMesh; }
    if (BpId == TEXT("mod_roof") || BpId == TEXT("mod_tarp_roof") || BpId == TEXT("mod_gable_roof")) { OutScale = FVector(3.05f, 3.05f, 0.26f); OutZOffsetCm = 285.0f; return CubeMesh; }
    if (BpId == TEXT("bp_farm_plot")) { OutScale = FVector(2.75f, 2.75f, 0.22f); OutZOffsetCm = 12.0f; return CubeMesh; }
    if (BpId == TEXT("bp_rain_collector") && BarrelMesh) { OutScale = FVector(1.15f); OutZOffsetCm = 0.0f; return BarrelMesh; }
    if (BpId == TEXT("fac_smelter") && BarrelStoveMesh) { OutScale = FVector(1.4f); OutZOffsetCm = 0.0f; return BarrelStoveMesh; }
    return CubeMesh;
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
            UStaticMesh* MeshToUse = (Node.itemId == "mat_iron_ore" && BoulderMesh) ? BoulderMesh.Get()
                : ((Node.itemId == "mat_berry" && FernMesh) ? FernMesh.Get()
                : ((Node.itemId == "mat_log" && DeadLogMesh) ? DeadLogMesh.Get() : SphereMesh.Get()));
            const FVector Scale = (MeshToUse == BoulderMesh) ? FVector(0.55f) : ((MeshToUse == FernMesh) ? FVector(1.4f) : FVector(0.65f));
            const FLinearColor TintCol = (Node.itemId == "mat_berry") ? FLinearColor(0.76f, 0.14f, 0.28f)
                : ((Node.itemId == "mat_iron_ore") ? FLinearColor(0.28f, 0.26f, 0.25f) : FLinearColor(0.45f, 0.30f, 0.14f));
            UMaterialInterface* Mat = (MeshToUse == SphereMesh) ? Cast<UMaterialInterface>(GetOrCreateTintMaterial(TintCol)) : nullptr;
            UStaticMeshComponent* Comp = SpawnMeshPart(MeshToUse, MetersToUE(Node.position), Scale, FRotator::ZeroRotator, Mat, false);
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

    // 2. Articulated Wildlife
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
