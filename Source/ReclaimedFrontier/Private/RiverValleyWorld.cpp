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
#include "ReclaimedFrontierGameMode.h"
#include "Kismet/GameplayStatics.h"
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

    auto MakeHISM = [this](const TCHAR* Name, float CullMin, float CullMax, bool bCastShadow, int32 WpoDisableDist = 0) {
        UHierarchicalInstancedStaticMeshComponent* Comp = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Name);
        Comp->SetupAttachment(RootScene);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetCullDistances(static_cast<int32>(CullMin), static_cast<int32>(CullMax));
        Comp->SetCastShadow(bCastShadow);
        if (!bCastShadow)
        {
            Comp->bAffectDynamicIndirectLighting = false;
            Comp->bAffectDistanceFieldLighting = false;
            Comp->bCastContactShadow = false;
        }
        if (WpoDisableDist > 0)
        {
            Comp->WorldPositionOffsetDisableDistance = WpoDisableDist;
        }
        return Comp;
    };

    TallConiferHISM   = MakeHISM(TEXT("TallConiferHISM"),   22000.0f, 62000.0f, true,  2400);
    MedConiferHISM    = MakeHISM(TEXT("MedConiferHISM"),    18000.0f, 52000.0f, false, 2000);
    PineTreeHISM      = MakeHISM(TEXT("PineTreeHISM"),      22000.0f, 62000.0f, true,  2400);
    PineMedHISM       = MakeHISM(TEXT("PineMedHISM"),       18000.0f, 52000.0f, false, 2000);
    BroadleafTreeHISM = MakeHISM(TEXT("BroadleafTreeHISM"), 18000.0f, 50000.0f, true,  2400);
    SecondaryTreeHISM = MakeHISM(TEXT("SecondaryTreeHISM"), 15000.0f, 44000.0f, false, 2000);
    JacarandaHISM     = MakeHISM(TEXT("JacarandaHISM"),     15000.0f, 44000.0f, false, 2000);
    SaplingHISM       = MakeHISM(TEXT("SaplingHISM"),        8000.0f, 18000.0f, false, 1600);
    PineSaplingHISM   = MakeHISM(TEXT("PineSaplingHISM"),    8000.0f, 18000.0f, false, 1600);
    ShrubHISM         = MakeHISM(TEXT("ShrubHISM"),          6500.0f, 16000.0f, false, 1600);
    FernHISM          = MakeHISM(TEXT("FernHISM"),           5200.0f, 12500.0f, false, 1500);
    BroadleafPlantHISM= MakeHISM(TEXT("BroadleafPlantHISM"), 4800.0f, 11500.0f, false, 1500);
    AnthuriumHISM     = MakeHISM(TEXT("AnthuriumHISM"),      4500.0f, 10500.0f, false, 1500);
    ForestFlowerHISM  = MakeHISM(TEXT("ForestFlowerHISM"),   4200.0f,  9800.0f, false, 1400);
    GrassHISM         = MakeHISM(TEXT("GrassHISM"),          4500.0f, 10500.0f, false, 1400);
    GrassDetailHISM   = MakeHISM(TEXT("GrassDetailHISM"),    4500.0f, 10500.0f, false, 1400);
    NettleHISM        = MakeHISM(TEXT("NettleHISM"),         4200.0f,  9800.0f, false, 1400);
    BoulderHISM       = MakeHISM(TEXT("BoulderHISM"),       14000.0f, 36000.0f, true);
    MossRockHISM      = MakeHISM(TEXT("MossRockHISM"),       6500.0f, 16000.0f, false);
    CoastRockHISM     = MakeHISM(TEXT("CoastRockHISM"),     15000.0f, 40000.0f, true);
    StumpHISM         = MakeHISM(TEXT("StumpHISM"),          7000.0f, 18000.0f, false);
    RootHISM          = MakeHISM(TEXT("RootHISM"),           4500.0f, 12000.0f, false);
    FallenLogHISM     = MakeHISM(TEXT("FallenLogHISM"),      9000.0f, 22000.0f, false);
    DryBranchHISM     = MakeHISM(TEXT("DryBranchHISM"),      2200.0f,  4800.0f, false);

    SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("SunLight"));
    SunLight->SetupAttachment(RootScene);
    SunLight->SetRelativeRotation(FRotator(-28.0f, -38.0f, 0.0f));
    SunLight->Intensity = 8.4f;
    SunLight->SetLightColor(FLinearColor(1.0f, 0.84f, 0.64f));
    SunLight->bAtmosphereSunLight = true;
    SunLight->SetVolumetricScatteringIntensity(3.6f);
    SunLight->bEnableLightShaftOcclusion = true;
    SunLight->bEnableLightShaftBloom = true;
    SunLight->BloomScale = 0.28f;
    SunLight->BloomThreshold = 0.55f;

    SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
    SkyAtmosphere->SetupAttachment(RootScene);

    VolumetricCloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("VolumetricCloud"));
    VolumetricCloud->SetupAttachment(RootScene);

    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
    SkyLight->SetupAttachment(RootScene);
    SkyLight->bRealTimeCapture = false;
    SkyLight->Intensity = 1.45f;

    ValleyFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("ValleyFog"));
    ValleyFog->SetupAttachment(RootScene);
    ValleyFog->SetFogDensity(0.0042f);
    ValleyFog->SetFogHeightFalloff(0.058f);
    ValleyFog->SetVolumetricFog(true);
    ValleyFog->SetVolumetricFogScatteringDistribution(0.82f);
    ValleyFog->SetVolumetricFogExtinctionScale(1.45f);
    ValleyFog->SetVolumetricFogDistance(8500.0f);

    PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
    PostProcess->SetupAttachment(RootScene);
    PostProcess->bUnbound = true;
    PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
    PostProcess->Settings.AutoExposureMinBrightness = 0.30f;
    PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
    PostProcess->Settings.AutoExposureMaxBrightness = 2.10f;
    PostProcess->Settings.bOverride_AutoExposureBias = true;
    PostProcess->Settings.AutoExposureBias = 0.32f;
    PostProcess->Settings.bOverride_BloomIntensity = true;
    PostProcess->Settings.BloomIntensity = 0.32f;
    PostProcess->Settings.bOverride_VignetteIntensity = true;
    PostProcess->Settings.VignetteIntensity = 0.22f;
    PostProcess->Settings.bOverride_AmbientOcclusionIntensity = true;
    PostProcess->Settings.AmbientOcclusionIntensity = 0.75f;
    PostProcess->Settings.bOverride_ColorSaturation = true;
    PostProcess->Settings.ColorSaturation = FVector4(0.92f, 0.97f, 0.93f, 1.0f);
    PostProcess->Settings.bOverride_ColorContrast = true;
    PostProcess->Settings.ColorContrast = FVector4(1.09f, 1.09f, 1.09f, 1.0f);
    PostProcess->Settings.bOverride_ColorGainShadows = true;
    PostProcess->Settings.ColorGainShadows = FVector4(0.94f, 0.99f, 1.03f, 1.0f);
    PostProcess->Settings.bOverride_ColorGainHighlights = true;
    PostProcess->Settings.ColorGainHighlights = FVector4(1.05f, 0.99f, 0.92f, 1.0f);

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

    HeliBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeliBeaconLight"));
    HeliBeaconLight->SetupAttachment(RootScene);
    HeliBeaconLight->SetLightColor(FLinearColor(1.0f, 0.35f, 0.14f));
    HeliBeaconLight->SetIntensity(3200.0f);
    HeliBeaconLight->SetAttenuationRadius(1400.0f);
    HeliBeaconLight->SetCastShadows(false);

    RadioBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RadioBeaconLight"));
    RadioBeaconLight->SetupAttachment(RootScene);
    RadioBeaconLight->SetLightColor(FLinearColor(1.0f, 0.55f, 0.12f));
    RadioBeaconLight->SetIntensity(2400.0f);
    RadioBeaconLight->SetAttenuationRadius(900.0f);
    RadioBeaconLight->SetCastShadows(false);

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
    BuildForestDustMotes();
}

void ARiverValleyWorld::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    VisualTimeAccum += DeltaSeconds;

    AmbienceTransformAccum += DeltaSeconds;
    const bool bUpdateAmbienceFx = (AmbienceTransformAccum >= 0.05f);
    if (bUpdateAmbienceFx)
    {
        AmbienceTransformAccum = 0.0f;
        for (auto& Pair : StructureGroups)
        {
            if (Pair.Value.Light && Pair.Value.Light->IsVisible())
            {
                const float Flicker = 1.0f + 0.16f * FMath::Sin(VisualTimeAccum * 13.7f + static_cast<float>(GetTypeHash(Pair.Key) % 17));
                Pair.Value.Light->SetIntensity(8500.0f * Flicker);
            }
            const bool bSmoking = Pair.Value.Light && Pair.Value.Light->IsVisible();
            for (int32 s = 0; s < Pair.Value.SmokePlanes.Num(); ++s)
            {
                if (UStaticMeshComponent* Smk = Pair.Value.SmokePlanes[s])
                {
                    Smk->SetVisibility(bSmoking);
                    if (bSmoking && s < Pair.Value.SmokeBaseLocs.Num())
                    {
                        const float Phase = FMath::Fmod(VisualTimeAccum * 0.24f + s * 0.25f, 1.0f);
                        FVector Loc = Pair.Value.SmokeBaseLocs[s];
                        Loc.Z += Phase * 220.0f;
                        Loc.X += FMath::Sin(VisualTimeAccum * 0.8f + s * 2.1f) * (12.0f + Phase * 26.0f);
                        Loc.Y += FMath::Cos(VisualTimeAccum * 0.6f + s * 1.4f) * (10.0f + Phase * 18.0f);
                        const float Grow = FMath::Lerp(0.32f, 0.88f, Phase);
                        Smk->SetWorldLocationAndRotation(Loc, FRotator(90.0f, VisualTimeAccum * 12.0f + s * 45.0f, 0.0f));
                        Smk->SetWorldScale3D(FVector(Grow));
                    }
                }
            }
        }

        for (int32 m = 0; m < DustMotePlanes.Num(); ++m)
        {
            if (DustMotePlanes[m] && m < DustMoteBasePos.Num())
            {
                FVector Loc = DustMoteBasePos[m];
                const float F = static_cast<float>(m);
                Loc.X += FMath::Sin(VisualTimeAccum * 0.42f + F * 1.3f) * 85.0f;
                Loc.Y += FMath::Cos(VisualTimeAccum * 0.36f + F * 0.9f) * 85.0f;
                Loc.Z += FMath::Sin(VisualTimeAccum * 0.65f + F * 1.7f) * 45.0f;
                DustMotePlanes[m]->SetWorldLocationAndRotation(Loc, FRotator(90.0f, F * 27.0f + VisualTimeAccum * 8.0f, 0.0f));
            }
        }

        if (HeliBeaconLight)
        {
            const float Blink = (FMath::Fmod(VisualTimeAccum, 2.2f) < 0.35f) ? 4200.0f : 350.0f;
            HeliBeaconLight->SetIntensity(Blink);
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

    // 4C Thunderstorm lightning flash + delayed rolling thunderclap
    if (bWorldRaining)
    {
        LightningTimerSec -= DeltaSeconds;
        if (LightningTimerSec <= 0.0f)
        {
            LightningTimerSec = FMath::FRandRange(15.0f, 26.0f);
            LightningFlashRemaining = 0.20f;
            PendingThunderTimer = FMath::FRandRange(1.2f, 2.5f);
        }
    }
    if (LightningFlashRemaining > 0.0f)
    {
        LightningFlashRemaining -= DeltaSeconds;
        if (LightningFlashRemaining <= 0.0f)
        {
            bAtmosphereInitialized = false;
        }
        else
        {
            if (SunLight)
            {
                SunLight->SetIntensity(32.0f);
                SunLight->SetLightColor(FLinearColor(0.75f, 0.88f, 1.0f));
            }
            if (SkyLight) SkyLight->SetIntensity(3.4f);
        }
    }
    if (PendingThunderTimer >= 0.0f)
    {
        PendingThunderTimer -= DeltaSeconds;
        if (PendingThunderTimer < 0.0f && ThunderSound && IsAudioAllowed())
        {
            UGameplayStatics::PlaySound2D(this, ThunderSound, 0.75f);
        }
    }
    // Beacon blink handled cleanly at 20 Hz above

    // 1A: Node chop shake & felled-tree collapse animation
    TArray<FString> FinishedShakes;
    for (auto& Pair : NodeShakeTimers)
    {
        Pair.Value -= DeltaSeconds;
        if (Pair.Value <= 0.0f) FinishedShakes.Add(Pair.Key);
        if (TObjectPtr<UStaticMeshComponent>* Comp = NodeVisuals.Find(Pair.Key); Comp && *Comp)
        {
            const float ShakeAngle = FMath::Sin(VisualTimeAccum * 52.0f) * FMath::Clamp(Pair.Value * 3.0f, 0.0f, 1.0f) * 3.5f;
            (*Comp)->SetWorldRotation(FRotator(ShakeAngle, 0.0f, ShakeAngle * 0.6f));
        }
    }
    for (const FString& Key : FinishedShakes)
    {
        NodeShakeTimers.Remove(Key);
        if (TObjectPtr<UStaticMeshComponent>* Comp = NodeVisuals.Find(Key); Comp && *Comp && !FellingProgress.Contains(Key))
        {
            (*Comp)->SetWorldRotation(FRotator::ZeroRotator);
        }
    }

    TArray<FString> FinishedFells;
    for (auto& Pair : FellingProgress)
    {
        Pair.Value += DeltaSeconds / 1.35f;
        const float P = FMath::Clamp(Pair.Value, 0.0f, 1.0f);
        if (TObjectPtr<UStaticMeshComponent>* Comp = NodeVisuals.Find(Pair.Key); Comp && *Comp)
        {
            (*Comp)->SetVisibility(true);
            (*Comp)->SetWorldRotation(FRotator(P * P * 88.0f, 25.0f, 0.0f));
        }
        if (Pair.Value >= 1.0f)
        {
            FinishedFells.Add(Pair.Key);
        }
    }
    for (const FString& Key : FinishedFells)
    {
        FellingProgress.Remove(Key);
        if (TObjectPtr<UStaticMeshComponent>* Comp = NodeVisuals.Find(Key); Comp && *Comp)
        {
            (*Comp)->SetVisibility(false);
            (*Comp)->SetWorldRotation(FRotator::ZeroRotator);
        }
    }

    // 1A / 1C / 2B: Debris, woodchips, blood burst & splash rings
    for (int32 i = ActiveDebris.Num() - 1; i >= 0; --i)
    {
        FWorldDebrisPiece& D = ActiveDebris[i];
        D.AgeSec += DeltaSeconds;
        if (!D.Comp || D.AgeSec >= D.MaxAgeSec)
        {
            if (D.Comp) D.Comp->DestroyComponent();
            ActiveDebris.RemoveAtSwap(i);
            continue;
        }
        if (D.bGrowSplash)
        {
            const float Alpha = D.AgeSec / FMath::Max(0.05f, D.MaxAgeSec);
            D.Comp->SetWorldScale3D(FVector(FMath::Lerp(0.18f, 1.35f, Alpha), FMath::Lerp(0.18f, 1.35f, Alpha), 0.02f));
        }
        else
        {
            D.VelCm.Z -= 980.0f * DeltaSeconds;
            D.Comp->AddWorldOffset(D.VelCm * DeltaSeconds);
            D.Comp->AddWorldRotation(FRotator(320.0f * DeltaSeconds, 240.0f * DeltaSeconds, 0.0f));
        }
    }

    // 2A: Parabolic gravity arrow physics & wildlife hit detection
    AReclaimedFrontierGameMode* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
    ReclaimedFrontier::SurvivalSession* Session = GM ? GM->GetSession() : nullptr;
    for (int32 i = ActiveArrows.Num() - 1; i >= 0; --i)
    {
        FWorldArrowProjectile& Ar = ActiveArrows[i];
        Ar.AgeSec += DeltaSeconds;
        if (!Ar.Comp || Ar.AgeSec > 120.0f)
        {
            if (Ar.Comp) Ar.Comp->DestroyComponent();
            ActiveArrows.RemoveAtSwap(i);
            continue;
        }
        if (Ar.bStuck) continue;

        const FVector CurPos = Ar.Comp->GetComponentLocation();
        Ar.VelCm.Z -= 980.0f * DeltaSeconds;
        const FVector NextPos = CurPos + Ar.VelCm * DeltaSeconds;

        // Check wildlife sphere hits first
        bool bHitWildlife = false;
        if (Session)
        {
            for (const auto& Wild : Session->GetWildlife())
            {
                if (!Wild.alive) continue;
                const float BodyH = (Wild.speciesId == "wild_deer") ? 88.0f : (Wild.speciesId == "wild_wolf" ? 54.0f : 22.0f);
                const float HitR = (Wild.speciesId == "wild_deer") ? 110.0f : (Wild.speciesId == "wild_wolf" ? 85.0f : 55.0f);
                const FVector WildCenter = MetersToUE(Wild.position) + FVector(0.0f, 0.0f, BodyH);
                if (FMath::PointDistToSegment(WildCenter, CurPos, NextPos) <= HitR)
                {
                    const float DistM = FVector::Dist(MetersToUE(Session->GetAwakener().position), WildCenter) / 100.0f;
                    const auto Res = Session->AttackWildlife(Wild.entityId, "wpn_simple_bow", FMath::Clamp(DistM, 1.0f, 59.0f), true);
                    SpawnBloodHitEffect(WildCenter);
                    if (GM)
                    {
                        GM->SetLastToast(Res.ok
                            ? FString::Printf(TEXT("弓箭命中猎物！(距离 %.0fm) 接近可追踪血迹或按 E 剥皮"), DistM)
                            : UTF8_TO_TCHAR(Res.reason.c_str()));
                    }
                    Ar.bStuck = true;
                    Ar.bCanRetrieve = true;
                    Ar.Comp->SetWorldLocationAndRotation(WildCenter - Ar.VelCm.GetSafeNormal() * 25.0f, Ar.VelCm.Rotation());
                    bHitWildlife = true;
                    break;
                }
            }
        }
        if (bHitWildlife) continue;

        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(ArrowFlight), false, this);
        if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, CurPos, NextPos, ECC_WorldStatic, Params))
        {
            Ar.bStuck = true;
            Ar.Comp->SetWorldLocationAndRotation(Hit.ImpactPoint - Ar.VelCm.GetSafeNormal() * 14.0f, Ar.VelCm.Rotation());
            Ar.VelCm = FVector::ZeroVector;
            continue;
        }
        const float FloorZ = GetValleyHeightMeters(static_cast<float>(NextPos.X / 100.0), static_cast<float>(NextPos.Y / 100.0)) * 100.0f;
        if (NextPos.Z <= FloorZ + 4.0f)
        {
            Ar.bStuck = true;
            Ar.Comp->SetWorldLocationAndRotation(FVector(NextPos.X, NextPos.Y, FloorZ + 4.0f), Ar.VelCm.Rotation());
            Ar.VelCm = FVector::ZeroVector;
            continue;
        }
        Ar.Comp->SetWorldLocationAndRotation(NextPos, Ar.VelCm.Rotation());
    }
}

void ARiverValleyWorld::TriggerNodeHitEffect(const FString& NodeId, const FVector& HitPosCm, bool bIsWood, bool bFelled)
{
    NodeShakeTimers.Add(NodeId, 0.35f);
    if (bFelled && bIsWood)
    {
        FellingProgress.Add(NodeId, 0.01f);
    }

    UStaticMesh* ChipMesh = bIsWood ? (WoodChipMesh ? WoodChipMesh.Get() : CubeMesh.Get()) : (BoulderMesh ? BoulderMesh.Get() : SphereMesh.Get());
    UMaterialInterface* ChipMat = bIsWood ? MI_TimberPlanks.Get() : GetOrCreateTintMaterial(FLinearColor(1.0f, 0.72f, 0.25f));
    const int32 Count = bFelled ? 12 : 7;
    for (int32 k = 0; k < Count; ++k)
    {
        UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this, NAME_None);
        if (!P || !ChipMesh) continue;
        P->SetStaticMesh(ChipMesh);
        if (ChipMat) P->SetMaterial(0, ChipMat);
        P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        P->SetCastShadow(false);
        P->SetWorldLocation(HitPosCm + FVector(FMath::FRandRange(-18.0f, 18.0f), FMath::FRandRange(-18.0f, 18.0f), 75.0f));
        P->SetWorldScale3D(bIsWood ? FVector(FMath::FRandRange(0.75f, 1.45f)) : FVector(0.06f));
        P->RegisterComponent();
        P->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
        FWorldDebrisPiece D;
        D.Comp = P;
        D.VelCm = FVector(FMath::FRandRange(-240.0f, 240.0f), FMath::FRandRange(-240.0f, 240.0f), FMath::FRandRange(220.0f, 460.0f));
        D.MaxAgeSec = 0.85f;
        ActiveDebris.Add(D);
    }
}

void ARiverValleyWorld::SpawnSplashEffect(const FVector& PosCm)
{
    if (!CylinderMesh) return;
    UStaticMeshComponent* Ring = NewObject<UStaticMeshComponent>(this, NAME_None);
    if (!Ring) return;
    Ring->SetStaticMesh(CylinderMesh);
    Ring->SetMaterial(0, GetOrCreateTintMaterial(FLinearColor(0.78f, 0.90f, 0.96f)));
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    Ring->SetWorldLocation(FVector(PosCm.X, PosCm.Y, -12.0f));
    Ring->SetWorldScale3D(FVector(0.20f, 0.20f, 0.02f));
    Ring->RegisterComponent();
    Ring->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
    FWorldDebrisPiece D;
    D.Comp = Ring;
    D.MaxAgeSec = 0.45f;
    D.bGrowSplash = true;
    ActiveDebris.Add(D);
}

void ARiverValleyWorld::SpawnBloodHitEffect(const FVector& PosCm)
{
    UStaticMesh* DropMesh = SphereMesh.Get();
    UMaterialInterface* BloodMat = MI_BloodDrop ? MI_BloodDrop.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.65f, 0.04f, 0.04f)));
    if (!DropMesh) return;
    for (int32 k = 0; k < 7; ++k)
    {
        UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this, NAME_None);
        if (!P) continue;
        P->SetStaticMesh(DropMesh);
        P->SetMaterial(0, BloodMat);
        P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        P->SetCastShadow(false);
        P->SetWorldLocation(PosCm + FVector(FMath::FRandRange(-12.0f, 12.0f), FMath::FRandRange(-12.0f, 12.0f), 0.0f));
        P->SetWorldScale3D(FVector(0.08f));
        P->RegisterComponent();
        P->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
        FWorldDebrisPiece D;
        D.Comp = P;
        D.VelCm = FVector(FMath::FRandRange(-180.0f, 180.0f), FMath::FRandRange(-180.0f, 180.0f), FMath::FRandRange(120.0f, 280.0f));
        D.MaxAgeSec = 0.65f;
        ActiveDebris.Add(D);
    }
}

void ARiverValleyWorld::SpawnArrowProjectile(const FVector& StartCm, const FVector& AimDir, float PowerFrac)
{
    UStaticMesh* ArMesh = WeaponArrowMesh ? WeaponArrowMesh.Get() : CylinderMesh.Get();
    if (!ArMesh) return;
    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, NAME_None);
    if (!Comp) return;
    Comp->SetStaticMesh(ArMesh);
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetCastShadow(false);
    const FVector Dir = AimDir.GetSafeNormal();
    Comp->SetWorldLocationAndRotation(StartCm + Dir * 45.0f, Dir.Rotation());
    Comp->SetWorldScale3D(WeaponArrowMesh ? FVector(1.0f) : FVector(0.03f, 0.03f, 0.6f));
    Comp->RegisterComponent();
    Comp->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);

    FWorldArrowProjectile Proj;
    Proj.Comp = Comp;
    Proj.VelCm = Dir * FMath::Lerp(2200.0f, 4400.0f, FMath::Clamp(PowerFrac, 0.0f, 1.0f));
    ActiveArrows.Add(Proj);
}

bool ARiverValleyWorld::FindNearestStuckArrow(const FVector& PlayerLocCm, float MaxDistCm, int32& OutIndex) const
{
    OutIndex = INDEX_NONE;
    float Best = MaxDistCm;
    for (int32 i = 0; i < ActiveArrows.Num(); ++i)
    {
        if (ActiveArrows[i].bStuck && ActiveArrows[i].bCanRetrieve && ActiveArrows[i].Comp)
        {
            const float D = FVector::Dist(PlayerLocCm, ActiveArrows[i].Comp->GetComponentLocation());
            if (D < Best)
            {
                Best = D;
                OutIndex = i;
            }
        }
    }
    return OutIndex != INDEX_NONE;
}

void ARiverValleyWorld::CollectStuckArrow(int32 Index)
{
    if (ActiveArrows.IsValidIndex(Index))
    {
        if (ActiveArrows[Index].Comp) ActiveArrows[Index].Comp->DestroyComponent();
        ActiveArrows.RemoveAtSwap(Index);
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

FVector ARiverValleyWorld::GetRadioConsolePosCm()
{
    return GetWatchtowerTopPosCm() + FVector(-20.0f, 25.0f, 35.0f);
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

    CustomWatchtowerMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Watchtower_Complete/SM_Watchtower_Complete/StaticMeshes/SM_Watchtower_Complete.SM_Watchtower_Complete"));
    CustomCryoVaultMesh       = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_CryoVault14_Bunker/SM_CryoVault14_Bunker/StaticMeshes/SM_CryoVault14_Bunker.SM_CryoVault14_Bunker"));
    CustomLeanToMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_LeanTo_Shelter/SM_LeanTo_Shelter/StaticMeshes/SM_LeanTo_Shelter.SM_LeanTo_Shelter"));
    CustomBloomeryMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Bloomery_Smelter/SM_Bloomery_Smelter/StaticMeshes/SM_Bloomery_Smelter.SM_Bloomery_Smelter"));
    CustomStoneForgeMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Stone_Forge/SM_Stone_Forge/StaticMeshes/SM_Stone_Forge.SM_Stone_Forge"));
    CustomClayKilnMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Clay_Kiln/SM_Clay_Kiln/StaticMeshes/SM_Clay_Kiln.SM_Clay_Kiln"));
    CustomRainCollectorMesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Rain_Collector/SM_Rain_Collector/StaticMeshes/SM_Rain_Collector.SM_Rain_Collector"));
    CustomCabinFoundationMesh = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_LogCabin_Foundation/SM_LogCabin_Foundation/StaticMeshes/SM_LogCabin_Foundation.SM_LogCabin_Foundation"));
    CustomCabinWallMesh       = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_LogCabin_Wall/SM_LogCabin_Wall/StaticMeshes/SM_LogCabin_Wall.SM_LogCabin_Wall"));
    CustomCabinWindowMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_LogCabin_Window/SM_LogCabin_Window/StaticMeshes/SM_LogCabin_Window.SM_LogCabin_Window"));
    CustomCabinDoorwayMesh    = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_LogCabin_Doorway/SM_LogCabin_Doorway/StaticMeshes/SM_LogCabin_Doorway.SM_LogCabin_Doorway"));
    CustomCabinRoofMesh       = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_LogCabin_Roof/SM_LogCabin_Roof/StaticMeshes/SM_LogCabin_Roof.SM_LogCabin_Roof"));
    CustomDeerMesh            = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Wildlife_Deer/SM_Wildlife_Deer/StaticMeshes/SM_Wildlife_Deer.SM_Wildlife_Deer"));
    CustomWolfMesh            = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Wildlife_Wolf/SM_Wildlife_Wolf/StaticMeshes/SM_Wildlife_Wolf.SM_Wildlife_Wolf"));
    CustomRabbitMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Wildlife_Rabbit/SM_Wildlife_Rabbit/StaticMeshes/SM_Wildlife_Rabbit.SM_Wildlife_Rabbit"));
    CustomBridgeSegmentMesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_HighwayBridge_Segment/SM_HighwayBridge_Segment/StaticMeshes/SM_HighwayBridge_Segment.SM_HighwayBridge_Segment"));
    CustomBridgeBrokenEndMesh = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_HighwayBridge_BrokenEnd/SM_HighwayBridge_BrokenEnd/StaticMeshes/SM_HighwayBridge_BrokenEnd.SM_HighwayBridge_BrokenEnd"));
    CustomBridgeFallenSlabMesh= SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_HighwayBridge_FallenSlab/SM_HighwayBridge_FallenSlab/StaticMeshes/SM_HighwayBridge_FallenSlab.SM_HighwayBridge_FallenSlab"));
    CustomBridgePierMesh      = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_HighwayBridge_Pier/SM_HighwayBridge_Pier/StaticMeshes/SM_HighwayBridge_Pier.SM_HighwayBridge_Pier"));
    CustomBridgeCatwalkMesh   = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_HighwayBridge_Catwalk/SM_HighwayBridge_Catwalk/StaticMeshes/SM_HighwayBridge_Catwalk.SM_HighwayBridge_Catwalk"));

    DeerBodyMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Deer_Body/SM_Deer_Body/StaticMeshes/SM_Deer_Body.SM_Deer_Body"));
    DeerHeadMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Deer_Head/SM_Deer_Head/StaticMeshes/SM_Deer_Head.SM_Deer_Head"));
    DeerLegMesh               = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Deer_Leg/SM_Deer_Leg/StaticMeshes/SM_Deer_Leg.SM_Deer_Leg"));
    WolfBodyMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Wolf_Body/SM_Wolf_Body/StaticMeshes/SM_Wolf_Body.SM_Wolf_Body"));
    WolfHeadMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Wolf_Head/SM_Wolf_Head/StaticMeshes/SM_Wolf_Head.SM_Wolf_Head"));
    WolfLegMesh               = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Wolf_Leg/SM_Wolf_Leg/StaticMeshes/SM_Wolf_Leg.SM_Wolf_Leg"));
    RabbitBodyMesh            = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Rabbit_Body/SM_Rabbit_Body/StaticMeshes/SM_Rabbit_Body.SM_Rabbit_Body"));
    RabbitHeadMesh            = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Rabbit_Head/SM_Rabbit_Head/StaticMeshes/SM_Rabbit_Head.SM_Rabbit_Head"));
    RabbitLegMesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Rabbit_Leg/SM_Rabbit_Leg/StaticMeshes/SM_Rabbit_Leg.SM_Rabbit_Leg"));
    WeaponBowMesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Weapon_Bow/SM_Weapon_Bow/StaticMeshes/SM_Weapon_Bow.SM_Weapon_Bow"));
    WeaponArrowMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Weapon_Arrow/SM_Weapon_Arrow/StaticMeshes/SM_Weapon_Arrow.SM_Weapon_Arrow"));
    WeaponSpearMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Weapon_Spear/SM_Weapon_Spear/StaticMeshes/SM_Weapon_Spear.SM_Weapon_Spear"));
    CampfireRoastRackMesh     = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_Campfire_RoastRack/SM_Campfire_RoastRack/StaticMeshes/SM_Campfire_RoastRack.SM_Campfire_RoastRack"));
    RoastMeatMesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_RoastMeat/SM_RoastMeat/StaticMeshes/SM_RoastMeat.SM_RoastMeat"));
    WaterCanteenMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_WaterCanteen/SM_WaterCanteen/StaticMeshes/SM_WaterCanteen.SM_WaterCanteen"));
    BandageRollMesh           = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_BandageRoll/SM_BandageRoll/StaticMeshes/SM_BandageRoll.SM_BandageRoll"));
    WoodChipMesh              = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_WoodChip/SM_WoodChip/StaticMeshes/SM_WoodChip.SM_WoodChip"));
    FelledLogMesh             = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_FelledLog/SM_FelledLog/StaticMeshes/SM_FelledLog.SM_FelledLog"));

    PoiHunterCabinMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_POI_HunterCabin/SM_POI_HunterCabin/StaticMeshes/SM_POI_HunterCabin.SM_POI_HunterCabin"));
    PoiMineEntranceMesh       = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_POI_MineEntrance/SM_POI_MineEntrance/StaticMeshes/SM_POI_MineEntrance.SM_POI_MineEntrance"));
    PoiDownedPylonMesh        = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_POI_DownedPylon/SM_POI_DownedPylon/StaticMeshes/SM_POI_DownedPylon.SM_POI_DownedPylon"));
    PoiHeliWreckMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_POI_HeliWreck/SM_POI_HeliWreck/StaticMeshes/SM_POI_HeliWreck.SM_POI_HeliWreck"));
    PoiBoneAltarMesh          = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_POI_BoneAltar/SM_POI_BoneAltar/StaticMeshes/SM_POI_BoneAltar.SM_POI_BoneAltar"));
    PoiRadioConsoleMesh       = SafeLoadAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Custom/SM_POI_RadioConsole/SM_POI_RadioConsole/StaticMeshes/SM_POI_RadioConsole.SM_POI_RadioConsole"));
    ThunderSound              = SafeLoadAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_ThunderClap.SFX_ThunderClap"));

    MI_MeatRaw                = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/Custom/MI_MeatRaw.MI_MeatRaw"));
    MI_MeatCooked             = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/Custom/MI_MeatCooked.MI_MeatCooked"));
    MI_MeatBurnt              = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/Custom/MI_MeatBurnt.MI_MeatBurnt"));
    MI_BloodDrop              = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/Custom/MI_BloodDrop.MI_BloodDrop"));

    WeatherMPC         = SafeLoadAsset<UMaterialParameterCollection>(TEXT("/Game/Assets/Materials/MPC_Weather.MPC_Weather"));
    TerrainMat         = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_RiverValley_Terrain.M_RiverValley_Terrain"));
    WaterMat           = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_RiverWater_Flowing.M_RiverWater_Flowing"));
    FlameMat           = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_FlameEmissive.M_FlameEmissive"));
    SmokeMat           = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_CampSmoke.M_CampSmoke"));
    DustMoteMat        = SafeLoadAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_ForestDustMote.M_ForestDustMote"));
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
        BlueprintGhostMID = UMaterialInstanceDynamic::Create(GhostMasterMat, this);
        if (BlueprintGhostMID)
        {
            BlueprintGhostMID->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(0.24f, 0.78f, 0.96f, 1.0f));
            BlueprintGhostMID->SetScalarParameterValue(TEXT("Opacity"), 0.36f);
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
    if (Chosen == CustomClayKilnMesh.Get() || Chosen == CustomBloomeryMesh.Get() || Chosen == CustomStoneForgeMesh.Get())
    {
        Comp->bDisallowNanite = true;
        Comp->SetForceDisableNanite(true);
    }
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

    auto IsTreeBlocked = [](float Xm, float Ym, float MinCreekClearM = 11.5f) {
        // Water channel
        const float CreekY = 12.0f * FMath::Sin(Xm * 0.015f);
        if (FMath::Abs(Ym - CreekY) < MinCreekClearM) return true;
        // Tight clearings right around structures & sightlines so trees press close
        if (FMath::Sqrt(Xm * Xm + (Ym + 205.5f) * (Ym + 205.5f)) < 8.5f) return true;
        if (FMath::Sqrt((Xm - 5.0f) * (Xm - 5.0f) + (Ym + 190.5f) * (Ym + 190.5f)) < 7.2f) return true;
        if (FMath::Sqrt((Xm + 160.0f) * (Xm + 160.0f) + (Ym + 60.0f) * (Ym + 60.0f)) < 7.5f) return true;
        if (FMath::Sqrt((Xm + 143.5f) * (Xm + 143.5f) + (Ym + 73.5f) * (Ym + 73.5f)) < 6.0f) return true;
        // Creek & bridge showcase camera pockets
        if (FMath::Sqrt((Xm + 41.0f) * (Xm + 41.0f) + (Ym + 13.5f) * (Ym + 13.5f)) < 7.5f) return true;
        if (FMath::Sqrt((Xm + 16.5f) * (Xm + 16.5f) + (Ym + 10.5f) * (Ym + 10.5f)) < 6.5f) return true;
        // Collapsed highway roadway & North Homestead yard
        if (FMath::Abs(Xm) < 7.2f && Ym > -48.0f && Ym < 194.0f) return true;
        if (FMath::Sqrt((Xm - 24.0f) * (Xm - 24.0f) + (Ym - 181.0f) * (Ym - 181.0f)) < 10.2f) return true;
        if (FMath::Sqrt((Xm - 18.5f) * (Xm - 18.5f) + (Ym - 169.0f) * (Ym - 169.0f)) < 5.5f) return true;
        // 4A 8 Wilderness Micro-POI pockets
        if (FMath::Sqrt((Xm + 88.0f) * (Xm + 88.0f) + (Ym + 145.0f) * (Ym + 145.0f)) < 7.5f) return true;
        if (FMath::Sqrt((Xm - 118.0f) * (Xm - 118.0f) + (Ym - 215.0f) * (Ym - 215.0f)) < 8.0f) return true;
        if (FMath::Sqrt((Xm + 125.0f) * (Xm + 125.0f) + (Ym - 14.0f) * (Ym - 14.0f)) < 8.5f) return true;
        if (FMath::Sqrt((Xm - 92.0f) * (Xm - 92.0f) + (Ym + 110.0f) * (Ym + 110.0f)) < 8.5f) return true;
        if (FMath::Sqrt((Xm + 95.0f) * (Xm + 95.0f) + (Ym - 140.0f) * (Ym - 140.0f)) < 14.5f) return true;
        if (FMath::Sqrt((Xm + 87.0f) * (Xm + 87.0f) + (Ym - 134.5f) * (Ym - 134.5f)) < 6.5f) return true;
        if (FMath::Sqrt((Xm - 135.0f) * (Xm - 135.0f) + (Ym + 30.0f) * (Ym + 30.0f)) < 6.5f) return true;
        if (FMath::Sqrt((Xm - 145.0f) * (Xm - 145.0f) + (Ym - 115.0f) * (Ym - 115.0f)) < 6.5f) return true;
        return false;
    };

    auto IsGroundClutterBlocked = [](float Xm, float Ym, float MinCreekClearM = 9.5f) {
        const float CreekY = 12.0f * FMath::Sin(Xm * 0.015f);
        if (FMath::Abs(Ym - CreekY) < MinCreekClearM) return true;
        // Only clear tight footprints on bunker apron, firepits, tower interior, cabin floor & bridge asphalt
        if (FMath::Sqrt(Xm * Xm + (Ym + 207.5f) * (Ym + 207.5f)) < 5.2f) return true; // Cryo-Vault entrance apron
        if (FMath::Sqrt((Xm - 2.0f) * (Xm - 2.0f) + (Ym + 194.0f) * (Ym + 194.0f)) < 2.2f) return true; // South campfire
        if (FMath::Sqrt((Xm + 4.8f) * (Xm + 4.8f) + (Ym + 199.0f) * (Ym + 199.0f)) < 2.3f) return true; // Lean-to
        if (FMath::Sqrt((Xm - 6.2f) * (Xm - 6.2f) + (Ym + 189.5f) * (Ym + 189.5f)) < 2.5f) return true; // Camera lens pocket
        if (FMath::Sqrt((Xm + 160.0f) * (Xm + 160.0f) + (Ym + 60.0f) * (Ym + 60.0f)) < 2.9f) return true; // Watchtower base piers
        if (FMath::Sqrt((Xm + 157.5f) * (Xm + 157.5f) + (Ym + 60.0f) * (Ym + 60.0f)) < 2.0f) return true; // Ladder base
        if (FMath::Abs(Xm) < 4.5f && Ym > -48.0f && Ym < 194.0f) return true; // Bridge deck
        // North Homestead stations & log cabin interior
        if (FMath::Sqrt((Xm - 24.0f) * (Xm - 24.0f) + (Ym - 182.0f) * (Ym - 182.0f)) < 3.4f) return true;
        if (FMath::Sqrt((Xm - 18.0f) * (Xm - 18.0f) + (Ym - 179.0f) * (Ym - 179.0f)) < 1.8f) return true;
        if (FMath::Sqrt((Xm - 29.0f) * (Xm - 29.0f) + (Ym - 184.0f) * (Ym - 184.0f)) < 2.4f) return true;
        if (FMath::Sqrt((Xm - 32.0f) * (Xm - 32.0f) + (Ym - 181.0f) * (Ym - 181.0f)) < 1.8f) return true;
        if (FMath::Sqrt((Xm - 29.0f) * (Xm - 29.0f) + (Ym - 177.0f) * (Ym - 177.0f)) < 1.8f) return true;
        if (FMath::Sqrt((Xm - 20.0f) * (Xm - 20.0f) + (Ym - 184.0f) * (Ym - 184.0f)) < 1.8f) return true;
        if (FMath::Sqrt((Xm - 17.0f) * (Xm - 17.0f) + (Ym - 174.0f) * (Ym - 174.0f)) < 2.2f) return true;
        return false;
    };

    auto ScatterCanopyRing = [&](UHierarchicalInstancedStaticMeshComponent* Comp, int32 Count,
                                 float InnerShare, float ScaleMin, float ScaleMax, float SinkCm,
                                 bool bDenseSkyline = false) {
        if (!Comp || !Comp->GetStaticMesh()) return;
        for (int32 i = 0; i < Count; ++i)
        {
            float Xm = 0.0f, Ym = 0.0f;
            if (bDenseSkyline && (i % 2 == 0))
            {
                // Thick 360-degree mountain ridge conifer wall so zero bald skylines show
                const float Ang = Rng.FRandRange(0.0f, 2.0f * PI);
                const float Rad = Rng.FRandRange(165.0f, 470.0f);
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
            if (Zm < -0.10f || IsTreeBlocked(Xm, Ym, 11.5f)) continue;

            const float S = Rng.FRandRange(ScaleMin, ScaleMax);
            const FRotator Rot(Rng.FRandRange(-2.5f, 2.5f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-2.5f, 2.5f));
            AddCenteredHISMInstance(Comp, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - SinkCm), FVector(S), Rot);
        }
    };

    // 1. Dense Multi-Story Primeval Conifer Canopy (Quality-First lush ridges & horizon)
    ScatterCanopyRing(TallConiferHISM,   2400, 0.34f, 0.92f, 1.58f, 16.0f, true);
    ScatterCanopyRing(PineTreeHISM,      2200, 0.34f, 0.92f, 1.60f, 16.0f, true);
    ScatterCanopyRing(MedConiferHISM,    1850, 0.44f, 0.85f, 1.44f, 12.0f, true);
    ScatterCanopyRing(PineMedHISM,       1350, 0.46f, 0.85f, 1.40f, 12.0f, true);
    ScatterCanopyRing(BroadleafTreeHISM,  850, 0.50f, 1.05f, 1.68f, 14.0f, true);
    ScatterCanopyRing(SecondaryTreeHISM,  620, 0.52f, 0.95f, 1.48f, 12.0f, false);
    ScatterCanopyRing(JacarandaHISM,      220, 0.45f, 0.55f, 0.94f, 14.0f, false);
    ScatterCanopyRing(SaplingHISM,        620, 0.65f, 1.15f, 2.25f,  6.0f, false);
    ScatterCanopyRing(PineSaplingHISM,    620, 0.65f, 1.15f, 2.20f,  6.0f, false);

    // 2. Dense Forest Undergrowth & Hero-Zone Wild Ground Carpet (ZERO bald green lawns)
    auto ScatterUndergrowth = [&](UHierarchicalInstancedStaticMeshComponent* Comp, int32 Count,
                                  float ScaleMin, float ScaleMax, float SinkCm, bool bBankBiased, bool bSolidObstacle = false) {
        if (!Comp || !Comp->GetStaticMesh()) return;
        for (int32 i = 0; i < Count; ++i)
        {
            const int32 Zone = i % 5;
            float Xm = 0.0f, Ym = 0.0f;
            if (Zone == 0)
            {
                // Cryo-Vault Clearing Perimeter & Wild Fringe
                Xm = Rng.FRandRange(-42.0f, 42.0f);
                Ym = Rng.FRandRange(-235.0f, -155.0f);
            }
            else if (Zone == 1)
            {
                // West Watchtower Forested Ridge & Slope
                Xm = Rng.FRandRange(-195.0f, -125.0f);
                Ym = Rng.FRandRange(-95.0f, -25.0f);
            }
            else if (Zone == 2 || (bBankBiased && Zone == 3))
            {
                // Creek Shoreline Marshes & Bridge Embankments
                Xm = Rng.FRandRange(-135.0f, 135.0f);
                const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
                Ym = 12.0f * FMath::Sin(Xm * 0.015f) + Side * Rng.FRandRange(10.0f, 34.0f);
            }
            else if (Zone == 3)
            {
                // North Homestead Yard & Forest Edge
                Xm = Rng.FRandRange(-10.0f, 58.0f);
                Ym = Rng.FRandRange(150.0f, 215.0f);
            }
            else
            {
                Xm = Rng.FRandRange(-235.0f, 235.0f);
                Ym = Rng.FRandRange(-245.0f, 235.0f);
            }

            const float Zm = GetValleyHeightMeters(Xm, Ym);
            if (bSolidObstacle && FMath::Abs(Xm) < 15.0f && Ym > -212.0f && Ym < -180.0f) continue; // Keep South Camp sightlines clear
            const bool bBlocked = bSolidObstacle ? IsTreeBlocked(Xm, Ym, 9.2f) : IsGroundClutterBlocked(Xm, Ym, 9.2f);
            if (Zm < -0.20f || bBlocked) continue;

            const float S = Rng.FRandRange(ScaleMin, ScaleMax);
            const FRotator Rot(Rng.FRandRange(-5.0f, 5.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-5.0f, 5.0f));
            AddCenteredHISMInstance(Comp, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - SinkCm), FVector(S), Rot);
        }
    };

    ScatterUndergrowth(ShrubHISM,          2600, 1.02f, 1.85f,  6.0f, true, false);
    ScatterUndergrowth(FernHISM,           4400, 1.42f, 2.65f,  3.0f, true, false);
    ScatterUndergrowth(BroadleafPlantHISM, 2000, 2.00f, 3.55f,  2.0f, true, false);
    ScatterUndergrowth(AnthuriumHISM,      1400, 1.75f, 3.15f,  2.0f, true, false);
    ScatterUndergrowth(GrassHISM,          6800, 2.75f, 4.65f,  2.0f, false, false);
    ScatterUndergrowth(GrassDetailHISM,    6800, 2.85f, 4.85f,  2.0f, false, false);
    ScatterUndergrowth(NettleHISM,         1800, 2.15f, 3.50f,  2.0f, false, false);
    ScatterUndergrowth(ForestFlowerHISM,   1100, 2.55f, 4.35f,  2.0f, true, false);
    ScatterUndergrowth(DryBranchHISM,       850, 2.00f, 3.60f,  1.5f, false, false);

    // 2B. Lush Wild Grass & Fern Carpet Framing the Cryo-Vault Clearing Perimeter (zero bald ground)
    for (int32 i = 0; i < 420; ++i)
    {
        const float Angle = Rng.FRandRange(0.0f, 2.0f * PI);
        const float Rad = Rng.FRandRange(8.5f, 44.0f);
        const float Xm = FMath::Cos(Angle) * Rad;
        const float Ym = -202.0f + FMath::Sin(Angle) * Rad;
        if (FMath::Abs(Xm) < 5.2f && Ym > -206.0f && Ym < -186.0f) continue; // Keep door path & campfire hearth clear
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        const FRotator Rot(Rng.FRandRange(-4.0f, 4.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-4.0f, 4.0f));
        if (GrassHISM && GrassHISM->GetStaticMesh() && (i % 3 != 0))
        {
            AddCenteredHISMInstance(GrassHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 2.0f), FVector(Rng.FRandRange(2.6f, 4.5f)), Rot);
        }
        else if (FernHISM && FernHISM->GetStaticMesh())
        {
            AddCenteredHISMInstance(FernHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 3.0f), FVector(Rng.FRandRange(1.4f, 2.3f)), Rot);
        }
    }

    // 2B-2. Crashed Rescue Helicopter Clearing (-95m, +140m) Wild Grass, Ferns & Shrubs
    for (int32 i = 0; i < 420; ++i)
    {
        const float Angle = Rng.FRandRange(0.0f, 2.0f * PI);
        const float Rad = Rng.FRandRange(7.5f, 40.0f);
        const float Xm = -95.0f + FMath::Cos(Angle) * Rad;
        const float Ym = 140.0f + FMath::Sin(Angle) * Rad;
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        const FRotator Rot(Rng.FRandRange(-4.0f, 4.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-4.0f, 4.0f));
        if (GrassHISM && GrassHISM->GetStaticMesh() && (i % 3 == 0))
        {
            AddCenteredHISMInstance(GrassHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 2.0f), FVector(Rng.FRandRange(2.8f, 4.6f)), Rot);
        }
        else if (GrassDetailHISM && GrassDetailHISM->GetStaticMesh() && (i % 3 == 1))
        {
            AddCenteredHISMInstance(GrassDetailHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 2.0f), FVector(Rng.FRandRange(2.8f, 4.8f)), Rot);
        }
        else if (FernHISM && FernHISM->GetStaticMesh())
        {
            AddCenteredHISMInstance(FernHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 3.0f), FVector(Rng.FRandRange(1.5f, 2.5f)), Rot);
        }
    }

    // 2C. Creek Shoreline & Rapids Natural Dressing Pass (Mossy bank boulders, submerged rapids rocks, ferns, driftwood)
    for (int32 i = 0; i < 180; ++i)
    {
        const float Xm = Rng.FRandRange(-180.0f, 180.0f);
        if (FMath::Abs(Xm) < 5.5f) continue; // Keep bridge ford approach navigable
        const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
        const float CreekCy = 12.0f * FMath::Sin(Xm * 0.015f);
        const float Ym = CreekCy + Side * Rng.FRandRange(8.5f, 14.5f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        const float S = Rng.FRandRange(0.75f, 1.95f);
        const FRotator Rot(Rng.FRandRange(-8.0f, 8.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-8.0f, 8.0f));
        if (MossRockHISM && RockMoss01Mesh && (i % 3 != 2))
        {
            AddCenteredHISMInstance(MossRockHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 22.0f), FVector(S * 1.15f, S, S * 0.85f), Rot);
        }
        else if (BoulderHISM && BoulderMesh)
        {
            AddCenteredHISMInstance(BoulderHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 24.0f), FVector(S * 1.10f, S, S * 0.78f), Rot);
        }
    }
    for (int32 i = 0; i < 65; ++i)
    {
        // Partially submerged mid-creek rapids stones so DepthFade + shoreline whitewater foam wrap around them
        const float Xm = Rng.FRandRange(-170.0f, 170.0f);
        if (FMath::Abs(Xm) < 7.0f) continue;
        const float CreekCy = 12.0f * FMath::Sin(Xm * 0.015f);
        const float Ym = CreekCy + Rng.FRandRange(-6.2f, 6.2f);
        const float S = Rng.FRandRange(0.55f, 1.25f);
        const FRotator Rot(Rng.FRandRange(-6.0f, 6.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-6.0f, 6.0f));
        if (MossRockHISM && RockMoss01Mesh)
        {
            AddCenteredHISMInstance(MossRockHISM, FVector(Xm * 100.0f, Ym * 100.0f, -152.0f), FVector(S * 1.25f, S, S * 0.65f), Rot);
        }
    }
    for (int32 i = 0; i < 320; ++i)
    {
        const float Xm = Rng.FRandRange(-165.0f, 165.0f);
        if (FMath::Abs(Xm) < 5.5f) continue;
        const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
        const float CreekCy = 12.0f * FMath::Sin(Xm * 0.015f);
        const float Ym = CreekCy + Side * Rng.FRandRange(9.6f, 16.5f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        if (Zm < -0.55f) continue;
        const FRotator Rot(Rng.FRandRange(-4.0f, 4.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-4.0f, 4.0f));
        if (FernHISM && FernMesh && (i % 2 == 0))
        {
            AddCenteredHISMInstance(FernHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 3.0f), FVector(Rng.FRandRange(1.5f, 2.7f)), Rot);
        }
        else if (BroadleafPlantHISM && BroadleafPlantHISM->GetStaticMesh() && (i % 4 == 1))
        {
            AddCenteredHISMInstance(BroadleafPlantHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 3.0f), FVector(Rng.FRandRange(2.1f, 3.6f)), Rot);
        }
        else if (ShrubHISM && Shrub02Mesh)
        {
            AddCenteredHISMInstance(ShrubHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 6.0f), FVector(Rng.FRandRange(1.05f, 1.85f)), Rot);
        }
    }
    if (FallenLogHISM && DeadLogMesh)
    {
        for (int32 i = 0; i < 28; ++i)
        {
            const float Xm = Rng.FRandRange(-155.0f, 155.0f);
            if (FMath::Abs(Xm) < 10.0f) continue;
            const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
            const float Ym = 12.0f * FMath::Sin(Xm * 0.015f) + Side * Rng.FRandRange(10.5f, 16.0f);
            const float Zm = GetValleyHeightMeters(Xm, Ym);
            AddCenteredHISMInstance(FallenLogHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 10.0f),
                FVector(Rng.FRandRange(0.75f, 1.15f)), FRotator(Rng.FRandRange(-4.0f, 4.0f), Rng.FRandRange(0.0f, 360.0f), 0.0f));
        }
    }

    // 3. Boulders (> 100 automation guarantee), Mossy Stream Stones, Stumps, Roots & Fallen Trunks (cleared outside yards!)
    for (int32 i = 0; i < 480; ++i)
    {
        const float Xm = Rng.FRandRange(-390.0f, 390.0f);
        const float Ym = (i < 180) ? (12.0f * FMath::Sin(Xm * 0.015f) + Rng.FRandRange(-26.0f, 26.0f)) : Rng.FRandRange(-390.0f, 390.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym);
        if (IsTreeBlocked(Xm, Ym, 8.5f)) continue;

        const float S = Rng.FRandRange(0.85f, 2.45f);
        AddCenteredHISMInstance(BoulderHISM, FVector(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f - 18.0f * S),
            FVector(S * 1.15f, S, S * 0.85f), FRotator(Rng.FRandRange(-8.0f, 8.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-8.0f, 8.0f)));
    }

    if (RockMoss01Mesh)
    {
        ScatterUndergrowth(MossRockHISM, 620, 0.85f, 2.35f, 16.0f, true, true);
    }

    if (CoastRockMesh)
    {
        for (int32 i = 0; i < 84; ++i)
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

    ScatterUndergrowth(StumpHISM,     280, 0.95f, 1.65f,  8.0f, false, true);
    ScatterUndergrowth(RootHISM,      420, 0.95f, 1.60f, 10.0f, false, true);
    ScatterUndergrowth(FallenLogHISM, 220, 0.90f, 1.55f, 14.0f, false, true);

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
    // 1. CRYO-VAULT 14 BUNKER COMPOUND (0, -200m) — Bespoke Hillside Concrete Shelter
    // =========================================================================
    const float VaultZ = GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    if (CustomCryoVaultMesh)
    {
        SpawnMeshPart(CustomCryoVaultMesh, FVector(0.0f, -20900.0f, VaultZ - 12.0f), FVector(1.05f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
    }
    else
    {
        SpawnMeshCentered(FortGateMesh, FVector(0.0f, -20900.0f, VaultZ - 20.0f), FVector(0.95f, 1.05f, 0.56f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
    }
    SpawnMeshCentered(PowerBoxMesh,      FVector(-250.0f, -20720.0f, VaultZ + 110.0f), FVector(1.25f), FRotator(0.0f, 180.0f, 0.0f), nullptr, false);
    SpawnMeshCentered(SecurityLightMesh, FVector(   0.0f, -20620.0f, VaultZ + 335.0f), FVector(1.45f), FRotator(0.0f, 90.0f, 0.0f), nullptr, false);
    CryoVaultBeaconLight->SetWorldLocation(FVector(0.0f, -20500.0f, VaultZ + 295.0f));

    // Wilderness crates, medical cache, lantern, cedar stump + hatchet & evacuation car (zero out-of-place oil drums)
    SpawnCoveredCar(FVector(-680.0f, -19350.0f, GetValleyHeightMeters(-6.8f, -193.5f) * 100.0f - 4.0f), FRotator(0.0f, -34.0f, 0.0f));
    SpawnMeshCentered(MilitaryCrateMesh,     FVector( 330.0f, -20550.0f, VaultZ), FVector(1.15f), FRotator(0.0f, 24.0f, 0.0f), nullptr, true);
    SpawnMeshCentered(MilitaryCrateLidMesh,  FVector( 330.0f, -20550.0f, VaultZ + 26.0f), FVector(1.15f), FRotator(0.0f, 24.0f, 0.0f), nullptr, false);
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
    // 2. TIMBER FIREWATCH WATCHTOWER (-160m, -60m) — Bespoke Frame + Vertical Ladder
    // =========================================================================
    const float TowerGroundZ = GetValleyHeightMeters(-160.0f, -60.0f) * 100.0f;
    const float DeckZ = TowerGroundZ + 1000.0f;
    if (CustomWatchtowerMesh)
    {
        SpawnMeshPart(CustomWatchtowerMesh, FVector(-16000.0f, -6000.0f, TowerGroundZ), FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
    }
    SpawnMeshCentered(LanternMesh, FVector(-16045.0f, -6000.0f, DeckZ + 81.0f), FVector(1.25f), FRotator::ZeroRotator, nullptr, false);
    SpawnMeshCentered(HandsawMesh, FVector(-16060.0f, -6025.0f, DeckZ + 82.0f), FVector(1.0f),  FRotator(0.0f, 30.0f, 0.0f), nullptr, false);
    WatchtowerLanternLight->SetWorldLocation(FVector(-16020.0f, -6000.0f, DeckZ + 145.0f));

    // =========================================================================
    // 3. COLLAPSED HIGHWAY BRIDGE (X=0, Y=-35m..+185m, gap at Y=+15m..+45m)
    // =========================================================================
    if (CustomBridgeSegmentMesh && CustomBridgeBrokenEndMesh && CustomBridgePierMesh)
    {
        // Sculpted concrete twin-column piers supporting deck girders (PierCap Z = DeckTop 434 - 160 = 274cm)
        const float PierYs[7] = { -3500.0f, -1200.0f, 1100.0f, 4900.0f, 8100.0f, 11300.0f, 14500.0f };
        for (float Py : PierYs)
        {
            SpawnMeshPart(CustomBridgePierMesh, FVector(0.0f, Py, 274.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
        }

        // South deck spans (-36m..-20m, -20m..-4m, -4m..+12m) + South BrokenEnd (+12m..+16m, rebar pointing +Y North)
        const float SouthSegYs[3] = { -2800.0f, -1200.0f, 400.0f };
        for (float Sy : SouthSegYs)
        {
            SpawnMeshPart(CustomBridgeSegmentMesh, FVector(0.0f, Sy, 434.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
        }
        // glTF +Y->-Y inversion puts intact joint at local +Y (400cm) and rebar at local -Y (-493cm), so Yaw=180 aims rebar North (+Y)
        SpawnMeshPart(CustomBridgeBrokenEndMesh, FVector(0.0f, 1600.0f, 434.0f), FVector(1.0f), FRotator(0.0f, 180.0f, 0.0f), nullptr, true);

        // South earth/asphalt approach ramp down to valley floor
        for (int32 r = 0; r < 5; ++r)
        {
            const float Frac = static_cast<float>(r) / 4.0f;
            const float Ry = FMath::Lerp(-5200.0f, -3650.0f, Frac);
            const float Rz = FMath::Lerp(GetValleyHeightMeters(0.0f, -52.0f) * 100.0f - 18.0f, 412.0f, Frac);
            SpawnMeshCentered(PierPlanksMesh, FVector(0.0f, Ry, Rz), FVector(3.4f, 1.8f, 3.0f), FRotator::ZeroRotator, MI_ConcreteMoss.Get(), true);
        }

        // Dramatically collapsed viaduct slab submerged half-tilted in the creek bed
        if (CustomBridgeFallenSlabMesh)
        {
            SpawnMeshPart(CustomBridgeFallenSlabMesh, FVector(35.0f, 2950.0f, -165.0f), FVector(1.0f), FRotator(0.0f, 8.0f, 0.0f), nullptr, true);
        }

        // North BrokenEnd (+44m..+48m, rebar pointing -Y South at Yaw=0) + 8 North deck spans (+56m..+168m)
        SpawnMeshPart(CustomBridgeBrokenEndMesh, FVector(0.0f, 4400.0f, 434.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
        for (int32 n = 0; n < 8; ++n)
        {
            const float Ny = 5600.0f + n * 1600.0f;
            SpawnMeshPart(CustomBridgeSegmentMesh, FVector(0.0f, Ny, 434.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
        }
        SpawnMeshCentered(PierPlanksMesh, FVector(0.0f, 17800.0f, GetValleyHeightMeters(0.0f, 178.0f) * 100.0f - 8.0f), FVector(3.4f, 2.2f, 3.0f), FRotator::ZeroRotator, MI_ConcreteMoss.Get(), true);
    }
    else
    {
        for (int32 p = 0; p < 5; ++p)
        {
            const float Py = -3000.0f + p * 5200.0f;
            SpawnMeshCentered(FortPierEndMesh, FVector(0.0f, Py, -280.0f), FVector(1.05f, 0.90f, 0.92f), FRotator(0.0f, 90.0f, 0.0f), nullptr, true);
        }
        const float SouthSpanYs[3] = { -2700.0f, -1100.0f, 500.0f };
        for (float Sy : SouthSpanYs)
        {
            SpawnMeshCentered(FortWallThin01Mesh, FVector(0.0f, Sy, 354.0f), FVector(0.32f, 1.08f, 0.92f), FRotator(90.0f, 0.0f, 0.0f), nullptr, true);
        }
        for (int32 n = 0; n < 9; ++n)
        {
            const float Ny = 5250.0f + n * 1480.0f;
            SpawnMeshCentered(FortWallThin01Mesh, FVector(0.0f, Ny, 354.0f), FVector(0.32f, 1.02f, 0.92f), FRotator(90.0f, 0.0f, 0.0f), nullptr, true);
        }
    }
    SpawnCoveredCar(FVector(120.0f, 9600.0f, 434.0f), FRotator(0.0f, 14.0f, 0.0f));
    SpawnMeshCentered(MilitaryCrateMesh, FVector(-140.0f, 6400.0f, 434.0f), FVector(1.2f), FRotator(0.0f, -22.0f, 0.0f), nullptr, true);

    // Bridge gap lashed-timber plank catwalk spanning Y=+1500..+4500 cleanly
    if (CustomBridgeCatwalkMesh)
    {
        BridgePlankWalkway = SpawnMeshPart(CustomBridgeCatwalkMesh, FVector(0.0f, 3000.0f, 436.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, false);
    }
    else
    {
        BridgePlankWalkway = SpawnMeshCentered(PierPlanksMesh, FVector(0.0f, 3000.0f, 424.0f), FVector(1.30f, 14.2f, 2.5f), FRotator::ZeroRotator, nullptr, false);
    }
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

    // =========================================================================
    // 5. MILESTONE 2 NINE WILDERNESS MICRO-POIs (4A & 4B) + HILLSIDE ROCK BLENDING (6A)
    // =========================================================================
    // 6A Cliff crags flanking Cryo-Vault hillside
    if (RockFace01Mesh)
    {
        SpawnMeshCentered(RockFace01Mesh, FVector(-720.0f, -21150.0f, VaultZ - 65.0f), FVector(1.05f, 1.05f, 0.85f), FRotator(0.0f, 52.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(RockFace01Mesh, FVector( 740.0f, -21120.0f, VaultZ - 65.0f), FVector(1.05f, 1.05f, 0.85f), FRotator(0.0f, 128.0f, 0.0f), nullptr, true);
    }

    // 4A.1 Abandoned Hunter Cabin (-88m, -145m)
    const float CabinZ = GetValleyHeightMeters(-88.0f, -145.0f) * 100.0f;
    if (PoiHunterCabinMesh)
    {
        SpawnMeshPart(PoiHunterCabinMesh, FVector(-8800.0f, -14500.0f, CabinZ - 10.0f), FVector(1.0f), FRotator(0.0f, 32.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(StoneFirePitMesh, FVector(-8450.0f, -14180.0f, CabinZ), FVector(0.95f), FRotator::ZeroRotator, nullptr, false);
        SpawnMeshCentered(MilitaryCrateMesh, FVector(-8620.0f, -14350.0f, CabinZ), FVector(1.1f), FRotator(0.0f, 15.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(LanternMesh, FVector(-8620.0f, -14350.0f, CabinZ + 28.0f), FVector(1.2f), FRotator::ZeroRotator, nullptr, false);
    }

    // 4A.2 Collapsed Iron Mine Cave (118m, 215m)
    const float MineZ = GetValleyHeightMeters(118.0f, 215.0f) * 100.0f;
    if (PoiMineEntranceMesh)
    {
        SpawnMeshPart(PoiMineEntranceMesh, FVector(11800.0f, 21500.0f, MineZ - 14.0f), FVector(1.05f), FRotator(0.0f, -140.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(LanternMesh, FVector(11680.0f, 21320.0f, MineZ + 12.0f), FVector(1.3f), FRotator::ZeroRotator, nullptr, false);
    }

    // 4A.3 Stepped Waterfall Pool & Cascades (-125m, 14m)
    if (RockFace02Mesh)
    {
        SpawnMeshCentered(RockFace02Mesh, FVector(-12500.0f, 1650.0f, 80.0f), FVector(0.65f, 0.72f, 0.62f), FRotator(0.0f, -95.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(RockFace01Mesh ? RockFace01Mesh.Get() : BoulderMesh.Get(), FVector(-12950.0f, 1180.0f, -20.0f), FVector(0.75f), FRotator(0.0f, -45.0f, 0.0f), nullptr, true);
        if (PlaneMesh && WaterMat)
        {
            UStaticMeshComponent* Fall1 = SpawnMeshPart(PlaneMesh, FVector(-12500.0f, 1280.0f, 160.0f), FVector(2.8f, 1.4f, 1.0f), FRotator(-65.0f, -90.0f, 0.0f), WaterMat, false);
            if (Fall1) Fall1->SetCastShadow(false);
        }
        if (CreekSound && IsAudioAllowed())
        {
            UAudioComponent* FallAudio = NewObject<UAudioComponent>(this, NAME_None);
            if (FallAudio)
            {
                FallAudio->SetSound(CreekSound);
                FallAudio->SetWorldLocation(FVector(-12500.0f, 1300.0f, 80.0f));
                FallAudio->SetVolumeMultiplier(0.75f);
                FallAudio->bOverrideAttenuation = true;
                FallAudio->AttenuationOverrides.FalloffDistance = 3600.0f;
                FallAudio->RegisterComponent();
                FallAudio->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
                FallAudio->Play();
                CreekAudioComps.Add(FallAudio);
            }
        }
    }

    // 4A.4 Downed High-Voltage Transmission Pylon (92m, -110m)
    if (PoiDownedPylonMesh)
    {
        const float PylonZ = GetValleyHeightMeters(92.0f, -110.0f) * 100.0f;
        SpawnMeshPart(PoiDownedPylonMesh, FVector(9200.0f, -11000.0f, PylonZ - 12.0f), FVector(1.0f), FRotator(0.0f, 128.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(PowerBoxMesh, FVector(9450.0f, -10850.0f, PylonZ), FVector(1.2f), FRotator(15.0f, 40.0f, 0.0f), nullptr, false);
    }

    // 4A.5 Crashed Rescue Helicopter Wreckage (-95m, 140m)
    const float HeliZ = GetValleyHeightMeters(-95.0f, 140.0f) * 100.0f;
    if (PoiHeliWreckMesh)
    {
        SpawnMeshPart(PoiHeliWreckMesh, FVector(-9500.0f, 14000.0f, HeliZ - 8.0f), FVector(1.0f), FRotator(-6.0f, -28.0f, 8.0f), nullptr, true);
        SpawnMeshCentered(MedicalBoxMesh, FVector(-9240.0f, 13840.0f, HeliZ), FVector(1.2f), FRotator(0.0f, 35.0f, 0.0f), nullptr, false);
        SpawnMeshCentered(AmmoBoxMesh, FVector(-9720.0f, 14180.0f, HeliZ), FVector(1.3f), FRotator(0.0f, -45.0f, 0.0f), nullptr, false);
        if (HeliBeaconLight) HeliBeaconLight->SetWorldLocation(FVector(-9460.0f, 14020.0f, HeliZ + 185.0f));
    }

    // 4A.6 Forest Bone Altar / Antler Cairn (135m, -30m)
    if (PoiBoneAltarMesh)
    {
        const float AltarZ = GetValleyHeightMeters(135.0f, -30.0f) * 100.0f;
        SpawnMeshPart(PoiBoneAltarMesh, FVector(13500.0f, -3000.0f, AltarZ - 6.0f), FVector(1.05f), FRotator(0.0f, -155.0f, 0.0f), nullptr, true);
    }

    // 4A.7 Submerged Forest Jeep in Shallow Creek Bar (68m, -8m)
    SpawnCoveredCar(FVector(6800.0f, 1020.0f, -42.0f), FRotator(-11.0f, 52.0f, 8.0f));

    // 4A.8 Cliff Overlook Scout Lean-To Camp (145m, 115m)
    if (CustomLeanToMesh)
    {
        const float OverZ = GetValleyHeightMeters(145.0f, 115.0f) * 100.0f;
        SpawnMeshPart(CustomLeanToMesh, FVector(14500.0f, 11500.0f, OverZ - 6.0f), FVector(1.0f), FRotator(0.0f, -135.0f, 0.0f), nullptr, true);
        SpawnMeshCentered(LanternMesh, FVector(14420.0f, 11420.0f, OverZ + 4.0f), FVector(1.2f), FRotator::ZeroRotator, nullptr, false);
    }

    // 4A.9 / 4B Watchtower Emergency VHF Radio Console on top deck
    if (PoiRadioConsoleMesh)
    {
        const FVector ConsolePos = FVector(-16020.0f, -5975.0f, DeckZ + 4.0f);
        SpawnMeshPart(PoiRadioConsoleMesh, ConsolePos, FVector(0.92f), FRotator(0.0f, 15.0f, 0.0f), nullptr, true);
        if (RadioBeaconLight) RadioBeaconLight->SetWorldLocation(ConsolePos + FVector(15.0f, 0.0f, 105.0f));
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

void ARiverValleyWorld::BuildForestDustMotes()
{
    if (!PlaneMesh || !DustMoteMat) return;
    FRandomStream Rng(4409);
    const FVector2D Zones[2] = { FVector2D(1.0f, -196.0f), FVector2D(24.0f, 180.0f) };
    for (int32 i = 0; i < 20; ++i)
    {
        const FVector2D Zone = Zones[i % 2];
        const float Xm = Zone.X + Rng.FRandRange(-16.0f, 16.0f);
        const float Ym = Zone.Y + Rng.FRandRange(-16.0f, 16.0f);
        const float Zm = GetValleyHeightMeters(Xm, Ym) + Rng.FRandRange(0.9f, 5.2f);
        const FVector PosCm(Xm * 100.0f, Ym * 100.0f, Zm * 100.0f);
        UStaticMeshComponent* Mote = NewObject<UStaticMeshComponent>(this, NAME_None);
        if (!Mote) continue;
        Mote->SetStaticMesh(PlaneMesh);
        Mote->SetMaterial(0, DustMoteMat);
        Mote->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mote->SetCastShadow(false);
        Mote->SetWorldLocationAndRotation(PosCm, FRotator(90.0f, Rng.FRandRange(0.0f, 180.0f), 0.0f));
        Mote->SetWorldScale3D(FVector(Rng.FRandRange(0.09f, 0.16f)));
        Mote->RegisterComponent();
        Mote->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
        DustMotePlanes.Add(Mote);
        DustMoteBasePos.Add(PosCm);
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
    float SunPitch = -28.0f;
    float SunYaw = -38.0f;
    float Intensity = 8.4f;
    FLinearColor LightColor(1.0f, 0.84f, 0.64f);
    float SkyIntensity = 1.45f;
    FLinearColor SkyColor(0.88f, 0.95f, 1.0f);
    float AtmoMultiScatter = 1.0f;

    if (!bNight)
    {
        const float T = Phase / FMath::Max(0.05f, DayRatio);
        const float Elev = FMath::Sin(T * PI);
        // Raking golden conifer forest angle (22°..42°) so beams clear perimeter canopy into campyards
        SunPitch = -FMath::Lerp(22.0f, 42.0f, Elev);
        SunYaw = FMath::Lerp(-46.0f, 36.0f, T);
        Intensity = FMath::Lerp(6.8f, 9.2f, Elev);
        LightColor = FMath::Lerp(FLinearColor(1.0f, 0.78f, 0.52f), FLinearColor(1.0f, 0.92f, 0.78f), FMath::Clamp(Elev * 1.15f, 0.0f, 1.0f));
        SkyIntensity = FMath::Lerp(1.20f, 1.55f, Elev);
    }
    else
    {
        const float T = (Phase - DayRatio) / FMath::Max(0.05f, 1.0f - DayRatio);
        SunPitch = -FMath::Lerp(18.0f, 34.0f, FMath::Sin(T * PI));
        SunYaw = -40.0f;
        Intensity = 1.05f;
        LightColor = FLinearColor(0.42f, 0.62f, 0.95f);
        SkyIntensity = 0.44f;
        SkyColor = FLinearColor(0.55f, 0.72f, 1.0f);
    }

    float FogDensity = 0.0042f;
    float LowMistDensity = 0.0072f;
    FLinearColor FogInscatter(0.46f, 0.56f, 0.60f);
    float RainLevel = 0.0f;
    switch (Session.GetWeather())
    {
        case ReclaimedFrontier::WeatherType::Rain:
            Intensity *= 0.42f;
            LightColor = FLinearColor(0.58f, 0.68f, 0.80f);
            SkyIntensity = 0.95f;
            SkyColor = FLinearColor(0.60f, 0.70f, 0.80f);
            AtmoMultiScatter = 0.68f;
            FogDensity = 0.0095f;
            LowMistDensity = 0.012f;
            FogInscatter = FLinearColor(0.28f, 0.34f, 0.40f);
            RainLevel = 1.0f;
            break;
        case ReclaimedFrontier::WeatherType::Fog:
            Intensity *= 0.62f;
            SkyIntensity = 1.18f;
            AtmoMultiScatter = 0.82f;
            FogDensity = 0.0135f;
            LowMistDensity = 0.019f;
            FogInscatter = FLinearColor(0.54f, 0.62f, 0.65f);
            RainLevel = 0.35f;
            break;
        case ReclaimedFrontier::WeatherType::ColdSnap:
            FogDensity = 0.0072f;
            LowMistDensity = 0.0095f;
            LightColor = FLinearColor(0.72f, 0.86f, 1.0f);
            SkyIntensity = 1.05f;
            FogInscatter = FLinearColor(0.46f, 0.62f, 0.80f);
            break;
        default:
            break;
    }

    const int32 CurWeatherInt = static_cast<int32>(Session.GetWeather());
    const bool bWeatherChanged = !bAtmosphereInitialized || (CurWeatherInt != LastWeatherEnum) || (bNight != bLastNightState);
    const bool bSunMoved = !bAtmosphereInitialized || FMath::Abs(SunPitch - LastSunPitch) > 0.35f || FMath::Abs(SunYaw - LastSunYaw) > 0.35f;
    const bool bSkyNeedsRecapture = !bAtmosphereInitialized || bWeatherChanged || FMath::Abs(SunPitch - LastSkyRecapturePitch) > 2.5f;

    if (RainStreakMat && bWeatherChanged)
    {
        RainStreakMat->SetScalarParameterValue(TEXT("Opacity"), (RainLevel > 0.6f) ? 0.28f : 0.16f);
    }
    if (SkyAtmosphere && bWeatherChanged)
    {
        SkyAtmosphere->SetMultiScatteringFactor(AtmoMultiScatter);
    }
    if (RadioBeaconLight)
    {
        RadioBeaconLight->SetLightColor(Session.IsWatchtowerSignalRestored()
            ? FLinearColor(0.24f, 0.96f, 0.45f)
            : FLinearColor(1.0f, 0.55f, 0.12f));
        RadioBeaconLight->SetIntensity(Session.IsWatchtowerSignalRestored() ? 3800.0f : 1800.0f);
    }
    bWorldRaining = (Session.GetWeather() == ReclaimedFrontier::WeatherType::Rain);

    if (SunLight && LightningFlashRemaining <= 0.0f)
    {
        if (bSunMoved)
        {
            SunLight->SetRelativeRotation(FRotator(SunPitch, SunYaw, 0.0f));
        }
        if (bSunMoved || bWeatherChanged)
        {
            SunLight->SetIntensity(Intensity);
            SunLight->SetLightColor(LightColor);
        }
    }
    if (SkyLight && bSkyNeedsRecapture)
    {
        SkyLight->SetIntensity(SkyIntensity);
        SkyLight->SetLightColor(SkyColor);
        SkyLight->RecaptureSky();
        LastSkyRecapturePitch = SunPitch;
    }
    if (ValleyFog && bWeatherChanged)
    {
        ValleyFog->SetFogDensity(FogDensity);
        ValleyFog->SetFogInscatteringColor(FogInscatter);
        FExponentialHeightFogData SecFog;
        SecFog.FogDensity = LowMistDensity;
        SecFog.FogHeightFalloff = 0.18f;
        SecFog.FogHeightOffset = -120.0f;
        ValleyFog->SetSecondFogData(SecFog);
        ValleyFog->MarkRenderStateDirty();
    }

    bAtmosphereInitialized = true;
    LastWeatherEnum = CurWeatherInt;
    bLastNightState = bNight;
    if (bSunMoved)
    {
        LastSunPitch = SunPitch;
        LastSunYaw = SunYaw;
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

void ARiverValleyWorld::BuildStructureVisual(const FString& IdStr, const FString& StructId, const FVector& BasePosCm, float YawDeg, bool bGhostMode, FStructureVisualGroup& OutGroup)
{
    UMaterialInterface* ConcreteMat = MI_ConcreteMoss ? MI_ConcreteMoss.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.45f, 0.44f, 0.42f)));
    UMaterialInterface* TimberMat   = MI_TimberPlanks ? MI_TimberPlanks.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.48f, 0.32f, 0.18f)));
    UMaterialInterface* LeatherMat  = MI_LeatherTarp ? MI_LeatherTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.55f, 0.42f, 0.25f)));
    UMaterialInterface* RelicMat    = MI_RelicTarp ? MI_RelicTarp.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.18f, 0.65f, 0.72f)));

    const FRotator YawRot(0.0f, YawDeg, 0.0f);
    auto ApplyGhostIfNeeded = [&](UStaticMeshComponent* P) {
        if (bGhostMode && P && BlueprintGhostMID)
        {
            const int32 NumMats = P->GetNumMaterials();
            for (int32 m = 0; m < FMath::Max(1, NumMats); ++m)
            {
                P->SetMaterial(m, BlueprintGhostMID);
            }
            P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            P->SetCastShadow(false);
        }
    };

    auto AddCentered = [&](UStaticMesh* Mesh, const FVector& Offset, const FVector& Scale, const FRotator& Rot, UMaterialInterface* Mat = nullptr, bool bColl = true) {
        const FVector RotOff = YawRot.RotateVector(Offset);
        const FRotator WorldRot = (YawRot.Quaternion() * Rot.Quaternion()).Rotator();
        if (UStaticMeshComponent* P = SpawnMeshCentered(Mesh, BasePosCm + RotOff, Scale, WorldRot, Mat, bColl && !bGhostMode))
        {
            ApplyGhostIfNeeded(P);
            OutGroup.Parts.Add(P);
            return P;
        }
        return static_cast<UStaticMeshComponent*>(nullptr);
    };

    auto AddPart = [&](UStaticMesh* Mesh, const FVector& Offset, const FVector& Scale, const FRotator& Rot, UMaterialInterface* Mat = nullptr, bool bColl = true) {
        const FVector RotOff = YawRot.RotateVector(Offset);
        const FRotator WorldRot = (YawRot.Quaternion() * Rot.Quaternion()).Rotator();
        if (UStaticMeshComponent* P = SpawnMeshPart(Mesh, BasePosCm + RotOff, Scale, WorldRot, Mat, bColl && !bGhostMode))
        {
            ApplyGhostIfNeeded(P);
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
            FireLt->SetLightColor(FLinearColor(1.0f, 0.48f, 0.14f));
            FireLt->SetIntensity(8500.0f);
            FireLt->SetAttenuationRadius(1800.0f);
            FireLt->SetCastShadows(false);
            FireLt->RegisterComponent();
            FireLt->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
            OutGroup.Light = FireLt;
        }
        if (SmokeMat && PlaneMesh)
        {
            for (int32 s = 0; s < 4; ++s)
            {
                UStaticMeshComponent* Smk = NewObject<UStaticMeshComponent>(this, NAME_None);
                if (!Smk) continue;
                Smk->SetStaticMesh(PlaneMesh);
                Smk->SetMaterial(0, SmokeMat);
                Smk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Smk->SetCastShadow(false);
                const FVector BaseSmk = BasePosCm + FlameOffset + FVector(0.0f, 0.0f, 45.0f);
                Smk->SetWorldLocationAndRotation(BaseSmk, FRotator(90.0f, s * 45.0f, 0.0f));
                Smk->SetWorldScale3D(FVector(0.65f));
                Smk->RegisterComponent();
                Smk->AttachToComponent(RootScene, FAttachmentTransformRules::KeepWorldTransform);
                OutGroup.SmokePlanes.Add(Smk);
                OutGroup.SmokeBaseLocs.Add(BaseSmk);
            }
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
        if (CampfireRoastRackMesh && !bGhostMode)
        {
            OutGroup.RoastRack = AddPart(CampfireRoastRackMesh, FVector(0.0f, 0.0f, 0.0f), FVector(1.0f), FRotator::ZeroRotator, nullptr, false);
            for (int32 m = 0; m < 2; ++m)
            {
                const FVector MeatOff((m == 0) ? -22.0f : 22.0f, 0.0f, 66.0f);
                OutGroup.RoastMeats[m] = AddPart(RoastMeatMesh ? RoastMeatMesh.Get() : SphereMesh.Get(), MeatOff, FVector(1.1f), FRotator::ZeroRotator, MI_MeatRaw.Get(), false);
                if (OutGroup.RoastMeats[m]) OutGroup.RoastMeats[m]->SetVisibility(false);
            }
        }
        if (!bGhostMode) AddFireGlow(FVector(0.0f, 0.0f, 42.0f), 115.0f);
    }
    else if (StructId == TEXT("bp_lean_to"))
    {
        if (CustomLeanToMesh)
        {
            AddPart(CustomLeanToMesh, FVector::ZeroVector, FVector(1.05f), FRotator::ZeroRotator, nullptr, true);
        }
        else
        {
            AddCentered(PierPlanksMesh, FVector(0.0f, -8.0f, -6.0f), FVector(1.18f, 1.25f, 1.8f), FRotator(0.0f, 0.0f, -38.0f), LeatherMat, true);
        }
    }
    else if (StructId == TEXT("mod_foundation") || StructId == TEXT("mod_stone_foundation"))
    {
        AddPart(CustomCabinFoundationMesh ? CustomCabinFoundationMesh.Get() : PierPlanksMesh.Get(), FVector::ZeroVector, FVector(1.0f), FRotator::ZeroRotator, nullptr, true);
    }
    else if (StructId == TEXT("mod_wall"))
    {
        const float AutoYaw = (FMath::Abs(BasePosCm.X - FMath::RoundToFloat(BasePosCm.X / 200.0f) * 200.0f) > 35.0f) ? 90.0f : 0.0f;
        AddPart(CustomCabinWallMesh ? CustomCabinWallMesh.Get() : PierPlanksMesh.Get(), FVector(0.0f, 0.0f, 36.0f), FVector(1.0f), FRotator(0.0f, FMath::IsNearlyZero(YawDeg) ? AutoYaw : 0.0f, 0.0f), nullptr, true);
    }
    else if (StructId == TEXT("mod_window_wall"))
    {
        const float AutoYaw = (FMath::Abs(BasePosCm.X - FMath::RoundToFloat(BasePosCm.X / 200.0f) * 200.0f) > 35.0f) ? 90.0f : 0.0f;
        AddPart(CustomCabinWindowMesh ? CustomCabinWindowMesh.Get() : PierPlanksMesh.Get(), FVector(0.0f, 0.0f, 36.0f), FVector(1.0f), FRotator(0.0f, FMath::IsNearlyZero(YawDeg) ? AutoYaw : 0.0f, 0.0f), nullptr, true);
    }
    else if (StructId == TEXT("mod_doorway"))
    {
        const float AutoYaw = (FMath::Abs(BasePosCm.X - FMath::RoundToFloat(BasePosCm.X / 200.0f) * 200.0f) > 35.0f) ? 90.0f : 0.0f;
        OutGroup.DoorPanel = AddPart(CustomCabinDoorwayMesh ? CustomCabinDoorwayMesh.Get() : PierPlanksMesh.Get(), FVector(0.0f, 0.0f, 36.0f), FVector(1.0f), FRotator(0.0f, FMath::IsNearlyZero(YawDeg) ? AutoYaw : 0.0f, 0.0f), nullptr, true);
    }
    else if (StructId == TEXT("mod_tarp_roof") || StructId == TEXT("mod_roof") || StructId == TEXT("mod_gable_roof"))
    {
        AddPart(CustomCabinRoofMesh ? CustomCabinRoofMesh.Get() : PierPlanksMesh.Get(), FVector(0.0f, 0.0f, 314.0f), FVector(1.0f), FRotator::ZeroRotator, StructId == TEXT("mod_tarp_roof") ? RelicMat : nullptr, true);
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
        if (UStaticMeshComponent* P = AddPart(CustomClayKilnMesh ? CustomClayKilnMesh.Get() : MasonryHeaterMesh.Get(), FVector::ZeroVector, FVector(1.0f), FRotator::ZeroRotator, nullptr, true))
        {
            P->bDisallowNanite = true;
        }
        if (StructId == TEXT("fac_clay_kiln"))
        {
            AddCentered(CeramicPotMesh, FVector(110.0f, 55.0f, 0.0f), FVector(0.95f), FRotator(0.0f, 25.0f, 0.0f), nullptr, false);
        }
        if (!bGhostMode) AddFireGlow(FVector(55.0f, 0.0f, 38.0f), 115.0f);
    }
    else if (StructId == TEXT("fac_smelter"))
    {
        if (UStaticMeshComponent* P = AddPart(CustomBloomeryMesh ? CustomBloomeryMesh.Get() : MasonryHeaterMesh.Get(), FVector::ZeroVector, FVector(1.05f), FRotator::ZeroRotator, nullptr, true))
        {
            P->bDisallowNanite = true;
        }
        if (!bGhostMode) AddFireGlow(FVector(42.0f, 0.0f, 40.0f), 125.0f);
    }
    else if (StructId == TEXT("fac_forge"))
    {
        if (UStaticMeshComponent* P = AddPart(CustomStoneForgeMesh ? CustomStoneForgeMesh.Get() : MasonryHeaterMesh.Get(), FVector::ZeroVector, FVector(1.05f), FRotator::ZeroRotator, nullptr, true))
        {
            P->bDisallowNanite = true;
        }
        AddCentered(HammerMesh, FVector(82.0f, -44.0f, 95.0f), FVector(1.25f), FRotator(90.0f, 35.0f, 0.0f), nullptr, false);
        AddCentered(LanternMesh, FVector(-40.0f, -55.0f, 98.0f), FVector(1.2f), FRotator::ZeroRotator, nullptr, false);
        if (!bGhostMode) AddFireGlow(FVector(-38.0f, 0.0f, 98.0f), 145.0f);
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
        // Wooden cedar stave rain barrel + catchment trough (zero industrial steel oil drums)
        AddPart(CustomRainCollectorMesh ? CustomRainCollectorMesh.Get() : WoodenTableMesh.Get(), FVector::ZeroVector, FVector(1.10f), FRotator::ZeroRotator, nullptr, true);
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
    UStaticMesh* BodyM = nullptr;
    UStaticMesh* HeadM = nullptr;
    UStaticMesh* LegM  = nullptr;

    if (SpeciesId == TEXT("wild_rabbit"))
    {
        BodyM = RabbitBodyMesh.Get();
        HeadM = RabbitHeadMesh.Get();
        LegM  = RabbitLegMesh.Get();
        OutGroup.HeadOffset = FVector(12.0f, 0.0f, 18.0f);
        OutGroup.LegOffsets[0] = FVector(11.0f, -5.0f, 10.0f);
        OutGroup.LegOffsets[1] = FVector(11.0f,  5.0f, 10.0f);
        OutGroup.LegOffsets[2] = FVector(-8.0f, -8.0f, 10.0f);
        OutGroup.LegOffsets[3] = FVector(-8.0f,  8.0f, 10.0f);
    }
    else if (SpeciesId == TEXT("wild_wolf"))
    {
        BodyM = WolfBodyMesh.Get();
        HeadM = WolfHeadMesh.Get();
        LegM  = WolfLegMesh.Get();
        OutGroup.HeadOffset = FVector(34.0f, 0.0f, 62.0f);
        OutGroup.LegOffsets[0] = FVector(26.0f, -13.0f, 48.0f);
        OutGroup.LegOffsets[1] = FVector(26.0f,  13.0f, 48.0f);
        OutGroup.LegOffsets[2] = FVector(-30.0f, -13.0f, 48.0f);
        OutGroup.LegOffsets[3] = FVector(-30.0f,  13.0f, 48.0f);
    }
    else
    {
        BodyM = DeerBodyMesh.Get();
        HeadM = DeerHeadMesh.Get();
        LegM  = DeerLegMesh.Get();
        OutGroup.HeadOffset = FVector(44.0f, 0.0f, 90.0f);
        OutGroup.LegOffsets[0] = FVector(36.0f, -14.0f, 74.0f);
        OutGroup.LegOffsets[1] = FVector(36.0f,  14.0f, 74.0f);
        OutGroup.LegOffsets[2] = FVector(-36.0f, -15.0f, 76.0f);
        OutGroup.LegOffsets[3] = FVector(-36.0f,  15.0f, 76.0f);
    }

    if (BodyM && HeadM && LegM)
    {
        OutGroup.bIsArticulated = true;
        OutGroup.BodyPart = SpawnMeshPart(BodyM, BasePosCm, FVector(1.0f), FRotator::ZeroRotator, nullptr, false);
        OutGroup.HeadPart = SpawnMeshPart(HeadM, BasePosCm + OutGroup.HeadOffset, FVector(1.0f), FRotator::ZeroRotator, nullptr, false);
        if (OutGroup.BodyPart) OutGroup.Parts.Add(OutGroup.BodyPart);
        if (OutGroup.HeadPart) OutGroup.Parts.Add(OutGroup.HeadPart);
        for (int32 l = 0; l < 4; ++l)
        {
            OutGroup.LegParts[l] = SpawnMeshPart(LegM, BasePosCm + OutGroup.LegOffsets[l], FVector(1.0f), FRotator::ZeroRotator, nullptr, false);
            if (OutGroup.LegParts[l]) OutGroup.Parts.Add(OutGroup.LegParts[l]);
        }
    }
    else
    {
        UStaticMesh* WildlifeMesh = (SpeciesId == TEXT("wild_rabbit")) ? CustomRabbitMesh.Get()
            : ((SpeciesId == TEXT("wild_wolf")) ? CustomWolfMesh.Get() : CustomDeerMesh.Get());
        if (WildlifeMesh)
        {
            UStaticMeshComponent* Comp = SpawnMeshPart(WildlifeMesh, BasePosCm, FVector(1.0f), FRotator::ZeroRotator, nullptr, false);
            if (Comp)
            {
                OutGroup.Parts.Add(Comp);
                OutGroup.LocalOffsets.Add(FVector::ZeroVector);
                OutGroup.LocalRots.Add(FRotator::ZeroRotator);
            }
        }
        else
        {
            UMaterialInterface* FurMat = GetOrCreateTintMaterial(
                SpeciesId == TEXT("wild_wolf")   ? FLinearColor(0.24f, 0.26f, 0.30f) :
                SpeciesId == TEXT("wild_rabbit") ? FLinearColor(0.54f, 0.46f, 0.38f) :
                                                   FLinearColor(0.50f, 0.31f, 0.16f));
            UStaticMeshComponent* Comp = SpawnMeshPart(SphereMesh.Get(), BasePosCm + FVector(0, 0, 50), FVector(0.5f), FRotator::ZeroRotator, FurMat, false);
            if (Comp)
            {
                OutGroup.Parts.Add(Comp);
                OutGroup.LocalOffsets.Add(FVector(0, 0, 50));
                OutGroup.LocalRots.Add(FRotator::ZeroRotator);
            }
        }
    }
    OutGroup.PrevLocation = BasePosCm;
}

UStaticMesh* ARiverValleyWorld::GetPreviewMeshForBlueprint(const FString& BpId, FVector& OutScale, float& OutZOffsetCm) const
{
    OutScale = FVector(1.0f);
    OutZOffsetCm = 0.0f;

    if (BpId == TEXT("bp_campfire") && StoneFirePitMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 12.0f; return StoneFirePitMesh; }
    if (BpId == TEXT("bp_lean_to") && CustomLeanToMesh) { OutScale = FVector(1.05f); OutZOffsetCm = 0.0f; return CustomLeanToMesh; }
    if ((BpId == TEXT("mod_foundation") || BpId == TEXT("mod_stone_foundation")) && CustomCabinFoundationMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 0.0f; return CustomCabinFoundationMesh; }
    if (BpId == TEXT("mod_wall") && CustomCabinWallMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 0.0f; return CustomCabinWallMesh; }
    if (BpId == TEXT("mod_window_wall") && CustomCabinWindowMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 0.0f; return CustomCabinWindowMesh; }
    if (BpId == TEXT("mod_doorway") && CustomCabinDoorwayMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 0.0f; return CustomCabinDoorwayMesh; }
    if ((BpId == TEXT("mod_roof") || BpId == TEXT("mod_tarp_roof") || BpId == TEXT("mod_gable_roof")) && CustomCabinRoofMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 282.0f; return CustomCabinRoofMesh; }
    if (BpId == TEXT("bp_farm_plot") && PlanterBoxMesh) { OutScale = FVector(1.25f); OutZOffsetCm = 0.0f; return PlanterBoxMesh; }
    if (BpId == TEXT("bp_rain_collector") && CustomRainCollectorMesh) { OutScale = FVector(1.10f); OutZOffsetCm = 0.0f; return CustomRainCollectorMesh; }
    if (BpId == TEXT("fac_smelter") && CustomBloomeryMesh) { OutScale = FVector(1.05f); OutZOffsetCm = 0.0f; return CustomBloomeryMesh; }
    if (BpId == TEXT("fac_workbench") && WoodenTableMesh) { OutScale = FVector(1.15f, 1.15f, 1.35f); OutZOffsetCm = 0.0f; return WoodenTableMesh; }
    if (BpId == TEXT("fac_forge") && CustomStoneForgeMesh) { OutScale = FVector(1.05f); OutZOffsetCm = 0.0f; return CustomStoneForgeMesh; }
    if ((BpId == TEXT("fac_charcoal_kiln") || BpId == TEXT("fac_clay_kiln") || BpId == TEXT("fac_stone_hearth")) && CustomClayKilnMesh) { OutScale = FVector(1.0f); OutZOffsetCm = 0.0f; return CustomClayKilnMesh; }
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

    // 1. Resource nodes (standing fir/pine for trees, rock boulder for ore)
    TSet<FString> ActiveNodeIds;
    for (const auto& Node : Session.GetResourceNodes())
    {
        const FString IdStr = UTF8_TO_TCHAR(Node.id.c_str());
        ActiveNodeIds.Add(IdStr);
        TObjectPtr<UStaticMeshComponent>* Found = NodeVisuals.Find(IdStr);
        if (!Found || !*Found)
        {
            const bool bStoneNode = (Node.itemId == "mat_iron_ore" || Node.itemId == "mat_stone" || Node.itemId == "mat_flint");
            const bool bLogTreeNode = (Node.itemId == "mat_log");
            const bool bStickNode = (Node.itemId == "mat_stick");
            UStaticMesh* MeshToUse = (bStoneNode && BoulderMesh) ? BoulderMesh.Get()
                : (bLogTreeNode ? (PineMedMesh ? PineMedMesh.Get() : (FirMedMesh ? FirMedMesh.Get() : DeadLogMesh.Get()))
                : (bStickNode ? (DeadLogMesh ? DeadLogMesh.Get() : DryBranchesMesh.Get())
                : (Shrub03Mesh ? Shrub03Mesh.Get() : (FernMesh ? FernMesh.Get() : BoulderMesh.Get()))));
            const FVector Scale = (MeshToUse == BoulderMesh) ? FVector(0.75f)
                : (bLogTreeNode ? FVector(0.95f)
                : ((MeshToUse == Shrub03Mesh) ? FVector(2.2f) : ((MeshToUse == FernMesh) ? FVector(1.35f) : FVector(0.65f))));
            UStaticMeshComponent* Comp = SpawnMeshCentered(MeshToUse, MetersToUE(Node.position), Scale, FRotator::ZeroRotator, nullptr, bLogTreeNode || bStoneNode);
            NodeVisuals.Add(IdStr, Comp);
            Found = NodeVisuals.Find(IdStr);
        }
        if (Found && *Found && !FellingProgress.Contains(IdStr))
        {
            (*Found)->SetVisibility(!Node.harvested);
            (*Found)->SetCollisionEnabled(!Node.harvested && (Node.itemId == "mat_log" || Node.itemId == "mat_iron_ore" || Node.itemId == "mat_stone")
                ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        }
    }
    TArray<FString> StaleNodes;
    for (const auto& Pair : NodeVisuals) if (!ActiveNodeIds.Contains(Pair.Key)) StaleNodes.Add(Pair.Key);
    for (const FString& Key : StaleNodes)
    {
        if (TObjectPtr<UStaticMeshComponent>* C = NodeVisuals.Find(Key); C && *C) (*C)->DestroyComponent();
        NodeVisuals.Remove(Key);
    }

    // 2. Sculpted & Articulated Wildlife + Blood Trail Tracking Drops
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
            const bool bShowModel = Wild.alive || !Wild.skinned;
            const FVector Delta = BasePosCm - Group->PrevLocation;
            const float DistMoved = Delta.Size2D();
            if (Wild.alive && DistMoved > 2.0f)
            {
                Group->CurrentYaw = Delta.Rotation().Yaw;
                Group->WalkPhase += DistMoved * (Wild.fleeing ? 0.085f : 0.055f);
                Group->IdleTime = 0.0f;
            }
            else if (Wild.alive)
            {
                Group->IdleTime += 0.1f;
            }

            if (Group->bIsArticulated && Group->BodyPart)
            {
                if (!Wild.alive)
                {
                    // Carcass lying collapsed on its side awaiting [E] skinning
                    const FRotator DeadRot(0.0f, Group->CurrentYaw, 86.0f);
                    const FVector CollapsedBase = BasePosCm + FVector(0.0f, 0.0f, 22.0f);
                    Group->BodyPart->SetVisibility(bShowModel);
                    Group->BodyPart->SetWorldLocationAndRotation(CollapsedBase, DeadRot);
                    if (Group->HeadPart)
                    {
                        Group->HeadPart->SetVisibility(bShowModel);
                        Group->HeadPart->SetWorldLocationAndRotation(CollapsedBase + DeadRot.RotateVector(Group->HeadOffset), DeadRot);
                    }
                    for (int32 l = 0; l < 4; ++l)
                    {
                        if (Group->LegParts[l])
                        {
                            Group->LegParts[l]->SetVisibility(bShowModel);
                            Group->LegParts[l]->SetWorldLocationAndRotation(CollapsedBase + DeadRot.RotateVector(Group->LegOffsets[l]), DeadRot);
                        }
                    }
                }
                else
                {
                    const bool bMoving = DistMoved > 2.0f;
                    const float StrideAmp = Wild.fleeing ? 36.0f : (bMoving ? 22.0f : 0.0f);
                    const float BounceZ = bMoving ? FMath::Abs(FMath::Sin(Group->WalkPhase)) * (Wild.fleeing ? 7.5f : 3.5f) : 0.0f;
                    const float PitchTilt = bMoving ? FMath::Sin(Group->WalkPhase) * 2.5f : 0.0f;
                    const FRotator BodyRot(PitchTilt, Group->CurrentYaw, 0.0f);
                    const FVector BodyWorld = BasePosCm + FVector(0.0f, 0.0f, BounceZ);

                    Group->BodyPart->SetVisibility(true);
                    Group->BodyPart->SetWorldLocationAndRotation(BodyWorld, BodyRot);

                    // Head grazing when calm, snapped upright when alerted/fleeing
                    float HeadPitch = 0.0f;
                    if (!bMoving && !Wild.alerted)
                    {
                        HeadPitch = -24.0f + 10.0f * FMath::Sin(VisualTimeAccum * 1.4f + Group->IdleTime * 0.2f);
                    }
                    else if (Wild.alerted)
                    {
                        HeadPitch = 8.0f;
                    }
                    if (Group->HeadPart)
                    {
                        const FRotator HeadRot = (BodyRot.Quaternion() * FRotator(HeadPitch, 0.0f, 0.0f).Quaternion()).Rotator();
                        Group->HeadPart->SetVisibility(true);
                        Group->HeadPart->SetWorldLocationAndRotation(BodyWorld + BodyRot.RotateVector(Group->HeadOffset), HeadRot);
                    }

                    // Diagonal quadruped gait for legs (FL+BR vs FR+BL)
                    const float S = FMath::Sin(Group->WalkPhase) * StrideAmp;
                    const float LegPitches[4] = { S, -S, -S, S };
                    for (int32 l = 0; l < 4; ++l)
                    {
                        if (Group->LegParts[l])
                        {
                            const FRotator LegRot = (BodyRot.Quaternion() * FRotator(LegPitches[l], 0.0f, 0.0f).Quaternion()).Rotator();
                            Group->LegParts[l]->SetVisibility(true);
                            Group->LegParts[l]->SetWorldLocationAndRotation(BodyWorld + BodyRot.RotateVector(Group->LegOffsets[l]), LegRot);
                        }
                    }
                }
            }
            else
            {
                const FRotator Facing(DistMoved > 2.0f ? FMath::Sin(Group->WalkPhase) * 2.2f : 0.0f, Group->CurrentYaw, Wild.alive ? 0.0f : 86.0f);
                const float StrideBobZ = (Wild.alive && DistMoved > 2.0f) ? FMath::Abs(FMath::Sin(Group->WalkPhase)) * 5.0f : 0.0f;
                for (int32 i = 0; i < Group->Parts.Num(); ++i)
                {
                    if (Group->Parts[i])
                    {
                        Group->Parts[i]->SetVisibility(bShowModel);
                        const FVector RotOff = Facing.RotateVector(Group->LocalOffsets[i]) + FVector(0.0f, 0.0f, StrideBobZ);
                        const FRotator PartRot = (Facing.Quaternion() * Group->LocalRots[i].Quaternion()).Rotator();
                        Group->Parts[i]->SetWorldLocationAndRotation(BasePosCm + RotOff, PartRot);
                    }
                }
            }

            // Sync crimson blood trail drops for tracking wounded prey
            while (Group->BloodDrops.Num() < static_cast<int32>(Wild.bloodTrailPoints.size()))
            {
                UStaticMeshComponent* Drop = SpawnMeshPart(CylinderMesh ? CylinderMesh.Get() : SphereMesh.Get(),
                    BasePosCm, FVector(0.38f, 0.38f, 0.03f), FRotator::ZeroRotator,
                    MI_BloodDrop ? MI_BloodDrop.Get() : Cast<UMaterialInterface>(GetOrCreateTintMaterial(FLinearColor(0.68f, 0.04f, 0.04f))),
                    false);
                if (Drop) Drop->SetCastShadow(false);
                Group->BloodDrops.Add(Drop);
            }
            for (int32 b = 0; b < Group->BloodDrops.Num(); ++b)
            {
                if (!Group->BloodDrops[b]) continue;
                const bool bVis = Wild.bloodTrailActive && b < static_cast<int32>(Wild.bloodTrailPoints.size());
                Group->BloodDrops[b]->SetVisibility(bVis);
                if (bVis)
                {
                    const FVector DropPos = MetersToUE(Wild.bloodTrailPoints[static_cast<size_t>(b)]) + FVector(0.0f, 0.0f, 5.0f);
                    Group->BloodDrops[b]->SetWorldLocation(DropPos);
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
        for (auto& D : WildlifeGroups[Key].BloodDrops) if (D) D->DestroyComponent();
        WildlifeGroups.Remove(Key);
    }

    // 3. Player & World Structures (Yaw, Blueprint Ghosts & Roast Rack Meat State)
    TSet<FString> ActiveStructIds;
    for (const auto& Str : Session.GetStructures())
    {
        const FString IdStr = UTF8_TO_TCHAR(Str.placedId.c_str());
        const FString StructId = UTF8_TO_TCHAR(Str.structureId.c_str());
        const FString Desc = FString::Printf(TEXT("%s|%.1f|%.1f|%.1f|%.0f|%d"),
            *StructId, Str.position.x, Str.position.y, Str.position.z, Str.facingYawDeg, Str.underConstruction ? 1 : 0);
        ActiveStructIds.Add(IdStr);

        if (const FString* PrevDesc = StructureDescriptors.Find(IdStr); !PrevDesc || *PrevDesc != Desc)
        {
            if (FStructureVisualGroup* OldG = StructureGroups.Find(IdStr))
            {
                for (auto& P : OldG->Parts) if (P) P->DestroyComponent();
                for (auto& S : OldG->SmokePlanes) if (S) S->DestroyComponent();
                if (OldG->Light) OldG->Light->DestroyComponent();
                if (OldG->LoopAudio) OldG->LoopAudio->DestroyComponent();
                StructureGroups.Remove(IdStr);
            }

            FStructureVisualGroup NewG;
            BuildStructureVisual(IdStr, StructId, MetersToUE(Str.position), Str.facingYawDeg, Str.underConstruction, NewG);
            StructureGroups.Add(IdStr, MoveTemp(NewG));
            StructureDescriptors.Add(IdStr, Desc);
        }

        if (FStructureVisualGroup* Group = StructureGroups.Find(IdStr))
        {
            if (Group->DoorPanel)
            {
                Group->DoorPanel->SetCollisionProfileName((Str.doorOpen || Str.underConstruction) ? TEXT("NoCollision") : TEXT("BlockAll"));
                Group->DoorPanel->SetCollisionEnabled((Str.doorOpen || Str.underConstruction) ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
                Group->DoorPanel->SetVisibility(!Str.doorOpen);
            }
            if (Group->Light)
            {
                const bool bLit = !Str.underConstruction && ((Str.fuelRemainingSec > 0.0f) || (StructId == TEXT("fac_forge")) || (StructId == TEXT("fac_smelter")));
                Group->Light->SetVisibility(bLit);
                if (Group->LoopAudio)
                {
                    if (bLit && !Group->LoopAudio->IsPlaying()) Group->LoopAudio->Play();
                    else if (!bLit && Group->LoopAudio->IsPlaying()) Group->LoopAudio->Stop();
                }
            }
            if (StructId == TEXT("bp_campfire"))
            {
                for (int32 m = 0; m < 2; ++m)
                {
                    if (UStaticMeshComponent* MeatComp = Group->RoastMeats[m])
                    {
                        const bool bHasSlot = m < static_cast<int32>(Str.cookSlots.size()) && Str.cookSlots[static_cast<size_t>(m)].occupied;
                        MeatComp->SetVisibility(bHasSlot);
                        if (bHasSlot)
                        {
                            const auto& Cs = Str.cookSlots[static_cast<size_t>(m)];
                            UMaterialInterface* MMat = Cs.burnt
                                ? (MI_MeatBurnt ? MI_MeatBurnt.Get() : nullptr)
                                : (Cs.cooked ? (MI_MeatCooked ? MI_MeatCooked.Get() : nullptr) : (MI_MeatRaw ? MI_MeatRaw.Get() : nullptr));
                            if (MMat) MeatComp->SetMaterial(0, MMat);
                        }
                    }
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
        for (auto& S : StructureGroups[Key].SmokePlanes) if (S) S->DestroyComponent();
        if (StructureGroups[Key].Light) StructureGroups[Key].Light->DestroyComponent();
        if (StructureGroups[Key].LoopAudio) StructureGroups[Key].LoopAudio->DestroyComponent();
        StructureGroups.Remove(Key);
        StructureDescriptors.Remove(Key);
    }
}
