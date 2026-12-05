#include "RiverValleyWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "ReclaimedFrontier/SurvivalSession.h"

ARiverValleyWorld::ARiverValleyWorld()
{
    PrimaryActorTick.bCanEverTick = false;

    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    TerrainMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainMesh"));
    TerrainMesh->SetupAttachment(RootScene);
    TerrainMesh->bUseAsyncCooking = false;
    TerrainMesh->SetCastShadow(true);

    WaterRibbon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterRibbon"));
    WaterRibbon->SetupAttachment(RootScene);
    WaterRibbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WaterRibbon->SetCastShadow(false);

    PineTrunkHISM = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("PineTrunkHISM"));
    PineTrunkHISM->SetupAttachment(RootScene);
    PineTrunkHISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PineTrunkHISM->SetCullDistances(14000, 42000);

    PineCanopyLowerHISM = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("PineCanopyLowerHISM"));
    PineCanopyLowerHISM->SetupAttachment(RootScene);
    PineCanopyLowerHISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PineCanopyLowerHISM->SetCullDistances(14000, 42000);

    PineCanopyUpperHISM = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("PineCanopyUpperHISM"));
    PineCanopyUpperHISM->SetupAttachment(RootScene);
    PineCanopyUpperHISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PineCanopyUpperHISM->SetCastShadow(false);
    PineCanopyUpperHISM->SetCullDistances(12000, 36000);

    BoulderHISM = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("BoulderHISM"));
    BoulderHISM->SetupAttachment(RootScene);
    BoulderHISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BoulderHISM->SetCastShadow(false);
    BoulderHISM->SetCullDistances(9000, 26000);

    SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
    SunLight->SetupAttachment(RootScene);
    SunLight->SetRelativeRotation(FRotator(-45.0f, -35.0f, 0.0f));
    SunLight->Intensity = 8.0f;
    SunLight->bAtmosphereSunLight = true;

    SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
    SkyAtmosphere->SetupAttachment(RootScene);

    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
    SkyLight->SetupAttachment(RootScene);
    SkyLight->bRealTimeCapture = false;
    SkyLight->Intensity = 1.25f;

    ValleyFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("ValleyFog"));
    ValleyFog->SetupAttachment(RootScene);
    ValleyFog->SetFogDensity(0.0025f);
    ValleyFog->SetFogHeightFalloff(0.08f);

    CryoVaultBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CryoVaultBeaconLight"));
    CryoVaultBeaconLight->SetupAttachment(RootScene);
    CryoVaultBeaconLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.35f));
    CryoVaultBeaconLight->SetIntensity(3500.0f);
    CryoVaultBeaconLight->SetAttenuationRadius(1500.0f);
    CryoVaultBeaconLight->SetCastShadows(false);

    LoadBasicAssets();
}

void ARiverValleyWorld::BeginPlay()
{
    Super::BeginPlay();
    LoadBasicAssets();
    BuildTerrainAndWater();
    BuildForestAndRocksHISM();
    BuildLandmarksAndArchives();
}

int32 ARiverValleyWorld::GetPineTreeInstanceCount() const
{
    return PineTrunkHISM ? PineTrunkHISM->GetInstanceCount() : 0;
}

int32 ARiverValleyWorld::GetBoulderInstanceCount() const
{
    return BoulderHISM ? BoulderHISM->GetInstanceCount() : 0;
}

float ARiverValleyWorld::GetValleyHeightMeters(float Xm, float Ym)
{
    const float CreekCenterY = 12.0f * FMath::Sin(Xm * 0.015f);
    const float DistToCreek = FMath::Abs(Ym - CreekCenterY);
    const float CreekCarve = -4.2f * FMath::Exp(-(DistToCreek * DistToCreek) / (15.0f * 15.0f));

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

void ARiverValleyWorld::LoadBasicAssets()
{
    if (!CubeMesh) CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!CylinderMesh) CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (!ConeMesh) ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (!SphereMesh) SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!PlaneMesh) PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!BaseShapeMat) BaseShapeMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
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

UStaticMeshComponent* ARiverValleyWorld::SpawnBoxPart(
    const FVector& LocationCm,
    const FVector& ScaleUnits,
    const FRotator& Rotation,
    UMaterialInterface* Mat,
    bool bEnableCollision)
{
    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, NAME_None);
    if (!Comp) return nullptr;
    Comp->SetStaticMesh(CubeMesh);
    Comp->SetWorldLocationAndRotation(LocationCm, Rotation);
    Comp->SetWorldScale3D(ScaleUnits);
    if (Mat) Comp->SetMaterial(0, Mat);
    Comp->SetCollisionProfileName(bEnableCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
    Comp->SetCollisionEnabled(bEnableCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    Comp->RegisterComponent();
    Comp->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
    return Comp;
}

void ARiverValleyWorld::BuildTerrainAndWater()
{
    if (!TerrainMesh) return;

    constexpr int32 GridN = 100;
    constexpr float HalfExtentM = 500.0f;
    constexpr float StepM = (HalfExtentM * 2.0f) / GridN;

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve((GridN + 1) * (GridN + 1));
    Normals.Reserve((GridN + 1) * (GridN + 1));
    UVs.Reserve((GridN + 1) * (GridN + 1));
    VertexColors.Reserve((GridN + 1) * (GridN + 1));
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

            const float Hdx = (GetValleyHeightMeters(Xm + 2.0f, Ym) - GetValleyHeightMeters(Xm - 2.0f, Ym)) / 4.0f;
            const float Hdy = (GetValleyHeightMeters(Xm, Ym + 2.0f) - GetValleyHeightMeters(Xm, Ym - 2.0f)) / 4.0f;
            Normals.Add(FVector(-Hdx, -Hdy, 1.0f).GetSafeNormal());

            FLinearColor Col(0.16f, 0.28f, 0.14f, 1.0f);
            if (Zm < -0.5f) Col = FLinearColor(0.24f, 0.22f, 0.18f, 1.0f);
            else if (Zm > 12.0f) Col = FLinearColor(0.28f, 0.27f, 0.24f, 1.0f);
            VertexColors.Add(Col);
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
    TerrainMesh->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.18f, 0.30f, 0.15f, 1.0f)));

    if (WaterRibbon && PlaneMesh)
    {
        WaterRibbon->SetStaticMesh(PlaneMesh);
        WaterRibbon->SetWorldLocation(FVector(0.0f, 0.0f, -85.0f));
        WaterRibbon->SetWorldScale3D(FVector(1000.0f, 34.0f, 1.0f));
        WaterRibbon->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.08f, 0.32f, 0.44f, 1.0f)));
    }
}

void ARiverValleyWorld::BuildForestAndRocksHISM()
{
    if (CylinderMesh)
    {
        PineTrunkHISM->SetStaticMesh(CylinderMesh);
        PineTrunkHISM->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.22f, 0.14f, 0.08f, 1.0f)));
    }
    if (ConeMesh)
    {
        PineCanopyLowerHISM->SetStaticMesh(ConeMesh);
        PineCanopyLowerHISM->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.06f, 0.22f, 0.10f, 1.0f)));
        PineCanopyUpperHISM->SetStaticMesh(ConeMesh);
        PineCanopyUpperHISM->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.08f, 0.27f, 0.12f, 1.0f)));
    }
    if (SphereMesh)
    {
        BoulderHISM->SetStaticMesh(SphereMesh);
        BoulderHISM->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.32f, 0.31f, 0.29f, 1.0f)));
    }

    FRandomStream Rng(20260401);
    constexpr int32 TreeTargetCount = 1050;
    for (int32 i = 0; i < TreeTargetCount; ++i)
    {
        const float Xm = Rng.FRandRange(-450.0f, 450.0f);
        const float Ym = Rng.FRandRange(-450.0f, 450.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);

        if (Zm < -0.3f) continue;
        if (FMath::Sqrt(Xm * Xm + (Ym + 200.0f) * (Ym + 200.0f)) < 28.0f) continue;
        if (FMath::Sqrt((Xm + 160.0f) * (Xm + 160.0f) + (Ym + 60.0f) * (Ym + 60.0f)) < 22.0f) continue;
        if (FMath::Abs(Xm) < 16.0f && Ym > -55.0f && Ym < 200.0f) continue;

        const float ScaleH = Rng.FRandRange(0.85f, 1.65f);
        const float Yaw = Rng.FRandRange(0.0f, 360.0f);
        const float BaseZ = Zm * 100.0f;

        PineTrunkHISM->AddInstance(FTransform(
            FRotator(0.0f, Yaw, 0.0f),
            FVector(Xm * 100.0f, Ym * 100.0f, BaseZ + 260.0f * ScaleH),
            FVector(0.55f * ScaleH, 0.55f * ScaleH, 5.2f * ScaleH)));

        PineCanopyLowerHISM->AddInstance(FTransform(
            FRotator(0.0f, Yaw, 0.0f),
            FVector(Xm * 100.0f, Ym * 100.0f, BaseZ + 520.0f * ScaleH),
            FVector(3.4f * ScaleH, 3.4f * ScaleH, 5.0f * ScaleH)));

        PineCanopyUpperHISM->AddInstance(FTransform(
            FRotator(0.0f, Yaw + 25.0f, 0.0f),
            FVector(Xm * 100.0f, Ym * 100.0f, BaseZ + 800.0f * ScaleH),
            FVector(2.3f * ScaleH, 2.3f * ScaleH, 4.4f * ScaleH)));
    }

    constexpr int32 RockCount = 340;
    for (int32 i = 0; i < RockCount; ++i)
    {
        const float Xm = Rng.FRandRange(-420.0f, 420.0f);
        const float Ym = (i < 130) ? Rng.FRandRange(-24.0f, 24.0f) : Rng.FRandRange(-420.0f, 420.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        if (FMath::Abs(Xm) < 10.0f && Ym > -40.0f && Ym < 195.0f) continue;

        const float S = Rng.FRandRange(0.6f, 2.2f);
        BoulderHISM->AddInstance(FTransform(
            FRotator(Rng.FRandRange(-10.0f, 10.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-10.0f, 10.0f)),
            FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f + 20.0f * S),
            FVector(S * 1.4f, S * 1.1f, S * 0.75f)));
    }
}

void ARiverValleyWorld::BuildLandmarksAndArchives()
{
    UMaterialInstanceDynamic* SteelMat = GetOrCreateTintMaterial(FLinearColor(0.38f, 0.42f, 0.46f, 1.0f));
    UMaterialInstanceDynamic* WoodMat = GetOrCreateTintMaterial(FLinearColor(0.36f, 0.22f, 0.12f, 1.0f));
    UMaterialInstanceDynamic* ConcreteMat = GetOrCreateTintMaterial(FLinearColor(0.45f, 0.44f, 0.42f, 1.0f));
    UMaterialInstanceDynamic* RustMat = GetOrCreateTintMaterial(FLinearColor(0.42f, 0.19f, 0.12f, 1.0f));
    UMaterialInstanceDynamic* PlankMat = GetOrCreateTintMaterial(FLinearColor(0.58f, 0.39f, 0.18f, 1.0f));
    UMaterialInstanceDynamic* RelicMat = GetOrCreateTintMaterial(FLinearColor(0.95f, 0.56f, 0.12f, 1.0f));
    UMaterialInstanceDynamic* ArchiveMat = GetOrCreateTintMaterial(FLinearColor(0.22f, 0.78f, 0.92f, 1.0f));

    // 1. Cryo-Vault 14 (South Bank 0, -200)
    const float VaultZ = GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    SpawnBoxPart(FVector(0.0f, -20800.0f, VaultZ + 140.0f), FVector(7.0f, 9.0f, 3.2f), FRotator::ZeroRotator, SteelMat, true);
    SpawnBoxPart(FVector(0.0f, -20280.0f, VaultZ + 170.0f), FVector(2.8f, 0.4f, 2.6f), FRotator(-28.0f, 0.0f, 0.0f), SteelMat, true);
    CryoVaultBeaconLight->SetWorldLocation(FVector(0.0f, -20200.0f, VaultZ + 250.0f));

    // 2. Timber Watchtower at (-160, -60) with continuous North-South climbable ramp (Scale.X = length when Yaw=90)
    const float TowerGroundZ = GetValleyHeightMeters(-160.0f, -60.0f) * 100.0f;
    const float DeckZ = TowerGroundZ + 1000.0f;
    SpawnBoxPart(FVector(-16250.0f, -6250.0f, TowerGroundZ + 500.0f), FVector(0.6f, 0.6f, 10.0f), FRotator::ZeroRotator, WoodMat, true);
    SpawnBoxPart(FVector(-15750.0f, -6250.0f, TowerGroundZ + 500.0f), FVector(0.6f, 0.6f, 10.0f), FRotator::ZeroRotator, WoodMat, true);
    SpawnBoxPart(FVector(-16250.0f, -5750.0f, TowerGroundZ + 500.0f), FVector(0.6f, 0.6f, 10.0f), FRotator::ZeroRotator, WoodMat, true);
    SpawnBoxPart(FVector(-15750.0f, -5750.0f, TowerGroundZ + 500.0f), FVector(0.6f, 0.6f, 10.0f), FRotator::ZeroRotator, WoodMat, true);
    SpawnBoxPart(FVector(-16000.0f, -6000.0f, DeckZ), FVector(6.5f, 6.5f, 0.5f), FRotator::ZeroRotator, WoodMat, true);
    SpawnBoxPart(FVector(-16000.0f, -6000.0f, DeckZ + 320.0f), FVector(6.8f, 6.8f, 0.4f), FRotator::ZeroRotator, WoodMat, true);
    SpawnBoxPart(FVector(-16000.0f, -7560.0f, TowerGroundZ + 485.0f), FVector(27.5f, 3.6f, 0.5f), FRotator(21.6f, 90.0f, 0.0f), PlankMat, true);

    // 3. Collapsed Highway Bridge (X=0, Y=-35..+185, gap at Y=+15..+45)
    for (int32 p = 0; p < 5; ++p)
    {
        const float Py = -3000.0f + p * 5200.0f;
        SpawnBoxPart(FVector(0.0f, Py, 0.0f), FVector(2.4f, 1.8f, 8.6f), FRotator::ZeroRotator, ConcreteMat, true);
    }
    SpawnBoxPart(FVector(0.0f, -1000.0f, 430.0f), FVector(7.5f, 50.0f, 0.8f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(0.0f, -4400.0f, 295.0f), FVector(18.5f, 7.0f, 0.7f), FRotator(8.5f, 90.0f, 0.0f), ConcreteMat, true);
    SpawnBoxPart(FVector(0.0f, 11200.0f, 430.0f), FVector(7.5f, 134.0f, 0.8f), FRotator::ZeroRotator, ConcreteMat, true);
    SpawnBoxPart(FVector(0.0f, 18400.0f, 390.0f), FVector(11.0f, 7.0f, 0.7f), FRotator(-3.6f, 90.0f, 0.0f), ConcreteMat, true);
    SpawnBoxPart(FVector(160.0f, 9800.0f, 560.0f), FVector(2.6f, 5.2f, 2.1f), FRotator(0.0f, 14.0f, 0.0f), RustMat, true);

    // Bridge gap plank runs North-South along +Y (Scale.X = 32m, Yaw = 90)
    BridgePlankWalkway = SpawnBoxPart(FVector(0.0f, 3000.0f, 435.0f), FVector(32.0f, 2.4f, 0.35f), FRotator(0.0f, 90.0f, 0.0f), PlankMat, false);
    if (BridgePlankWalkway) BridgePlankWalkway->SetVisibility(false);

    RelicTarpMesh = SpawnBoxPart(GetBridgeRelicPosCm(), FVector(1.8f, 1.4f, 0.7f), FRotator(0.0f, 20.0f, 0.0f), RelicMat, false);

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
        UStaticMeshComponent* Comp = SpawnBoxPart(Spot.PosCm, FVector(0.55f, 0.55f, 0.55f), FRotator(15.0f, 35.0f, 0.0f), ArchiveMat, false);
        ArchiveBeacons.Add({ Spot.Id, Spot.Label, Spot.PosCm, Comp });
    }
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
    float SunPitch = -45.0f;
    float Intensity = 8.5f;
    FLinearColor LightColor(1.0f, 0.95f, 0.88f);

    if (!bNight)
    {
        const float T = Phase / FMath::Max(0.05f, DayRatio);
        SunPitch = -FMath::Lerp(12.0f, 168.0f, T);
        Intensity = 3.5f + 6.5f * FMath::Sin(T * PI);
    }
    else
    {
        const float T = (Phase - DayRatio) / FMath::Max(0.05f, 1.0f - DayRatio);
        SunPitch = -FMath::Lerp(25.0f, 155.0f, T);
        Intensity = 0.85f;
        LightColor = FLinearColor(0.52f, 0.66f, 0.92f);
    }

    float FogDensity = 0.0018f;
    FLinearColor FogInscatter(0.60f, 0.72f, 0.85f);
    switch (Session.GetWeather())
    {
        case ReclaimedFrontier::WeatherType::Rain:
            Intensity *= 0.45f;
            FogDensity = 0.0085f;
            FogInscatter = FLinearColor(0.32f, 0.38f, 0.44f);
            break;
        case ReclaimedFrontier::WeatherType::Fog:
            Intensity *= 0.6f;
            FogDensity = 0.018f;
            FogInscatter = FLinearColor(0.75f, 0.80f, 0.84f);
            break;
        case ReclaimedFrontier::WeatherType::ColdSnap:
            FogDensity = 0.0065f;
            LightColor = FLinearColor(0.75f, 0.88f, 1.0f);
            FogInscatter = FLinearColor(0.55f, 0.70f, 0.86f);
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
    if (ValleyFog)
    {
        ValleyFog->SetFogDensity(FogDensity);
        ValleyFog->SetFogInscatteringColor(FogInscatter);
    }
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

    // 1. Resource nodes (add + prune removed/reloaded)
    TSet<FString> ActiveNodeIds;
    for (const auto& Node : Session.GetResourceNodes())
    {
        const FString IdStr = UTF8_TO_TCHAR(Node.id.c_str());
        ActiveNodeIds.Add(IdStr);
        TObjectPtr<UStaticMeshComponent>* Found = NodeVisuals.Find(IdStr);
        if (!Found || !*Found)
        {
            const FLinearColor Col = (Node.itemId == "mat_iron_ore")
                ? FLinearColor(0.28f, 0.25f, 0.22f)
                : (Node.itemId == "mat_berry" ? FLinearColor(0.72f, 0.14f, 0.28f) : FLinearColor(0.45f, 0.30f, 0.14f));
            UStaticMeshComponent* Comp = SpawnBoxPart(MetersToUE(Node.position) + FVector(0.0f, 0.0f, 45.0f), FVector(0.85f, 0.85f, 0.85f), FRotator::ZeroRotator, GetOrCreateTintMaterial(Col), false);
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

    // 2. Wildlife proxies (reconcile species + prune stale after checkpoint load)
    TSet<FString> ActiveWildIds;
    for (const auto& Wild : Session.GetWildlife())
    {
        const FString IdStr = UTF8_TO_TCHAR(Wild.entityId.c_str());
        ActiveWildIds.Add(IdStr);
        TObjectPtr<UStaticMeshComponent>* Found = WildlifeVisuals.Find(IdStr);
        if (!Found || !*Found)
        {
            FLinearColor Col(0.55f, 0.36f, 0.20f);
            FVector Scale(0.9f, 1.4f, 1.2f);
            if (Wild.speciesId == "wild_wolf") { Col = FLinearColor(0.32f, 0.34f, 0.38f); Scale = FVector(0.75f, 1.35f, 0.9f); }
            else if (Wild.speciesId == "wild_rabbit") { Col = FLinearColor(0.68f, 0.62f, 0.56f); Scale = FVector(0.45f, 0.55f, 0.45f); }
            UStaticMeshComponent* Comp = SpawnBoxPart(MetersToUE(Wild.position) + FVector(0.0f, 0.0f, 55.0f), Scale, FRotator::ZeroRotator, GetOrCreateTintMaterial(Col), false);
            WildlifeVisuals.Add(IdStr, Comp);
            Found = WildlifeVisuals.Find(IdStr);
        }
        if (Found && *Found)
        {
            (*Found)->SetVisibility(Wild.alive);
            (*Found)->SetWorldLocation(MetersToUE(Wild.position) + FVector(0.0f, 0.0f, 55.0f));
        }
    }
    TArray<FString> StaleWild;
    for (const auto& Pair : WildlifeVisuals) if (!ActiveWildIds.Contains(Pair.Key)) StaleWild.Add(Pair.Key);
    for (const FString& Key : StaleWild)
    {
        if (TObjectPtr<UStaticMeshComponent>* C = WildlifeVisuals.Find(Key); C && *C) (*C)->DestroyComponent();
        WildlifeVisuals.Remove(Key);
    }

    // 3. Player-built structures (reconcile descriptor + doorway collision + fire lights)
    TSet<FString> ActiveStructIds;
    for (const auto& Str : Session.GetStructures())
    {
        const FString IdStr = UTF8_TO_TCHAR(Str.placedId.c_str());
        const FString Desc = FString::Printf(TEXT("%s|%.1f|%.1f|%.1f"), UTF8_TO_TCHAR(Str.structureId.c_str()), Str.position.x, Str.position.y, Str.position.z);
        ActiveStructIds.Add(IdStr);

        if (const FString* PrevDesc = StructureDescriptors.Find(IdStr); !PrevDesc || *PrevDesc != Desc)
        {
            if (TObjectPtr<UStaticMeshComponent>* OldC = StructureVisuals.Find(IdStr); OldC && *OldC) (*OldC)->DestroyComponent();
            if (TObjectPtr<UPointLightComponent>* OldF = FireLights.Find(IdStr); OldF && *OldF) (*OldF)->DestroyComponent();
            StructureVisuals.Remove(IdStr);
            FireLights.Remove(IdStr);

            FLinearColor Col(0.42f, 0.26f, 0.14f);
            FVector Scale(2.2f, 2.2f, 1.8f);
            float ZOffset = 90.0f;
            if (Str.structureId == "bp_campfire" || Str.structureId == "fac_stone_hearth" || Str.structureId == "fac_fireplace")
            {
                Col = FLinearColor(0.95f, 0.42f, 0.10f);
                Scale = FVector(1.0f, 1.0f, 0.45f);
                ZOffset = 22.0f;
                UPointLightComponent* FireLt = NewObject<UPointLightComponent>(this, NAME_None);
                if (FireLt)
                {
                    FireLt->SetWorldLocation(MetersToUE(Str.position) + FVector(0.0f, 0.0f, 95.0f));
                    FireLt->SetLightColor(FLinearColor(1.0f, 0.55f, 0.18f));
                    FireLt->SetIntensity(3800.0f);
                    FireLt->SetAttenuationRadius(1100.0f);
                    FireLt->SetCastShadows(false);
                    FireLt->RegisterComponent();
                    FireLt->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
                    FireLights.Add(IdStr, FireLt);
                }
            }
            else if (Str.structureId == "mod_foundation" || Str.structureId == "mod_stone_foundation") { Scale = FVector(2.8f, 2.8f, 0.4f); ZOffset = 20.0f; }
            else if (Str.structureId == "mod_wall" || Str.structureId == "mod_doorway" || Str.structureId == "mod_window_wall") { Scale = FVector(2.8f, 0.35f, 2.6f); ZOffset = 150.0f; }
            else if (Str.structureId == "mod_tarp_roof") { Col = FLinearColor(0.14f, 0.52f, 0.58f); Scale = FVector(3.0f, 3.0f, 0.3f); ZOffset = 285.0f; }
            else if (Str.structureId == "mod_roof" || Str.structureId == "mod_gable_roof" || Str.structureId == "bp_lean_to") { Scale = FVector(2.8f, 2.8f, 0.35f); ZOffset = 210.0f; }
            else if (Str.structureId == "bp_farm_plot") { Col = FLinearColor(0.24f, 0.17f, 0.09f); Scale = FVector(2.6f, 2.6f, 0.25f); ZOffset = 12.0f; }
            else if (Str.structureId == "bp_fish_trap") { Col = FLinearColor(0.55f, 0.45f, 0.22f); Scale = FVector(1.2f, 0.8f, 0.6f); ZOffset = 30.0f; }

            UStaticMeshComponent* Comp = SpawnBoxPart(MetersToUE(Str.position) + FVector(0.0f, 0.0f, ZOffset), Scale, FRotator::ZeroRotator, GetOrCreateTintMaterial(Col), true);
            StructureVisuals.Add(IdStr, Comp);
            StructureDescriptors.Add(IdStr, Desc);
        }

        if (Str.structureId == "mod_doorway")
        {
            if (TObjectPtr<UStaticMeshComponent>* DoorComp = StructureVisuals.Find(IdStr); DoorComp && *DoorComp)
            {
                (*DoorComp)->SetCollisionProfileName(Str.doorOpen ? TEXT("NoCollision") : TEXT("BlockAll"));
                (*DoorComp)->SetCollisionEnabled(Str.doorOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
                (*DoorComp)->SetVisibility(!Str.doorOpen);
            }
        }
        if (TObjectPtr<UPointLightComponent>* FL = FireLights.Find(IdStr); FL && *FL)
        {
            (*FL)->SetVisibility(Str.fuelRemainingSec > 0.0f);
        }
    }

    TArray<FString> ToRemove;
    for (const auto& Pair : StructureVisuals) if (!ActiveStructIds.Contains(Pair.Key)) ToRemove.Add(Pair.Key);
    for (const FString& Key : ToRemove)
    {
        if (TObjectPtr<UStaticMeshComponent>* C = StructureVisuals.Find(Key); C && *C) (*C)->DestroyComponent();
        StructureVisuals.Remove(Key);
        StructureDescriptors.Remove(Key);
        if (TObjectPtr<UPointLightComponent>* FL = FireLights.Find(Key); FL && *FL) (*FL)->DestroyComponent();
        FireLights.Remove(Key);
    }
}
