#include "ReclaimedFrontierCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "ReclaimedFrontierGameMode.h"
#include "ReclaimedFrontierHUD.h"
#include "RiverValleyWorld.h"
#include "Sound/SoundBase.h"

namespace {

template <typename T>
T* SafeLoadCharAsset(const TCHAR* ObjectPath)
{
    FString Pkg(ObjectPath);
    int32 Dot = INDEX_NONE;
    if (Pkg.FindChar(TEXT('.'), Dot)) Pkg.LeftInline(Dot);
    if (!FPackageName::DoesPackageExist(Pkg)) return nullptr;
    return LoadObject<T>(nullptr, ObjectPath);
}

bool CanPlayCharAudio()
{
    return !IsRunningCommandlet() && !FApp::IsUnattended() && GEngine && GEngine->UseSound();
}

const FString& LookupDisplayName(const TMap<FString, FString>& Table, const FString& Key, const FString& Fallback)
{
    if (const FString* Found = Table.Find(Key))
    {
        return *Found;
    }
    return Fallback;
}

FString GetDisplayItemName(const FString& ItemId)
{
    static const TMap<FString, FString> Items = {
        { TEXT("mat_stick"),             TEXT("树枝") },
        { TEXT("mat_log"),               TEXT("原木") },
        { TEXT("mat_stone"),             TEXT("石块") },
        { TEXT("mat_flint"),             TEXT("燧石") },
        { TEXT("mat_berry"),             TEXT("野莓") },
        { TEXT("mat_vine"),              TEXT("藤蔓") },
        { TEXT("mat_fiber"),             TEXT("植物纤维") },
        { TEXT("mat_clay"),              TEXT("黏土") },
        { TEXT("mat_ore_iron"),          TEXT("铁矿石") },
        { TEXT("mat_charcoal"),          TEXT("木炭") },
        { TEXT("mat_raw_meat"),          TEXT("生肉") },
        { TEXT("mat_hide"),              TEXT("兽皮") },
        { TEXT("mat_bone"),              TEXT("兽骨") },
        { TEXT("mat_ginger"),            TEXT("姜根") },
        { TEXT("proc_iron_ingot"),       TEXT("锻铁锭") },
        { TEXT("proc_leather"),          TEXT("鞣制皮革") },
        { TEXT("food_cooked_meat"),      TEXT("烤肉") },
        { TEXT("food_clean_water"),      TEXT("洁净饮水") },
        { TEXT("med_bandage"),           TEXT("草药绷带") },
        { TEXT("med_splint"),            TEXT("木夹板") },
        { TEXT("stew_ginger_meat"),      TEXT("热姜肉汤") },
        { TEXT("tool_torch"),            TEXT("松脂火把") },
        { TEXT("wpn_wood_spear"),        TEXT("长木矛") },
        { TEXT("wpn_simple_bow"),        TEXT("简易猎弓") },
        { TEXT("ammo_bone_arrow"),       TEXT("骨箭") },
        { TEXT("relic_waterproof_tarp"), TEXT("旧世防水篷布") }
    };
    return LookupDisplayName(Items, ItemId, TEXT("野外物资"));
}

FString GetDisplayBlueprintName(const FString& BpId)
{
    static const TMap<FString, FString> Names = {
        { TEXT("bp_campfire"),          TEXT("石圈篝火") },
        { TEXT("bp_lean_to"),           TEXT("树枝窝棚") },
        { TEXT("bp_drying_rack"),       TEXT("木制晾肉架") },
        { TEXT("bp_fish_trap"),         TEXT("编织鱼笼") },
        { TEXT("bp_farm_plot"),         TEXT("露天农田") },
        { TEXT("bp_rain_collector"),    TEXT("蓄水雨桶") },
        { TEXT("bp_tanning_rack"),      TEXT("木制晒皮架") },
        { TEXT("mod_foundation"),       TEXT("木质地基") },
        { TEXT("mod_stone_foundation"), TEXT("石质地基") },
        { TEXT("mod_wall"),             TEXT("木板墙体") },
        { TEXT("mod_window_wall"),      TEXT("开窗木墙") },
        { TEXT("mod_doorway"),          TEXT("木门框") },
        { TEXT("mod_roof"),             TEXT("斜坡木顶") },
        { TEXT("mod_gable_roof"),       TEXT("山墙屋顶") },
        { TEXT("mod_tarp_roof"),        TEXT("防水篷布顶") },
        { TEXT("mod_spike_fence"),      TEXT("尖木拒马栅栏") },
        { TEXT("fac_workbench"),        TEXT("木工工作台") },
        { TEXT("fac_charcoal_kiln"),    TEXT("木炭烧窑") },
        { TEXT("fac_clay_kiln"),        TEXT("制陶窑炉") },
        { TEXT("fac_smelter"),          TEXT("铁矿土高炉") },
        { TEXT("fac_forge"),            TEXT("石砌锻造台") },
        { TEXT("fac_stone_hearth"),     TEXT("温暖石壁炉") },
        { TEXT("fac_hide_bed"),         TEXT("兽皮木床") },
        { TEXT("fac_storage_rack"),     TEXT("军用储物箱") }
    };
    return LookupDisplayName(Names, BpId, TEXT("生存设施"));
}

FString GetDisplayWildlifeName(const FString& SpeciesId)
{
    static const TMap<FString, FString> Species = {
        { TEXT("wild_deer"),   TEXT("梅花鹿") },
        { TEXT("wild_rabbit"), TEXT("林间野兔") },
        { TEXT("wild_wolf"),   TEXT("森林灰狼") }
    };
    return LookupDisplayName(Species, SpeciesId, TEXT("野生动物"));
}

FString GetDisplayRecipeName(const FString& RecipeId)
{
    static const TMap<FString, FString> Recipes = {
        { TEXT("rcp_torch"),        TEXT("松脂火把") },
        { TEXT("rcp_cook_meat"),    TEXT("篝火烤肉") },
        { TEXT("rcp_clean_water"),  TEXT("煮沸净水") },
        { TEXT("rcp_bandage"),      TEXT("草药绷带") },
        { TEXT("rcp_splint"),       TEXT("应急木夹板") },
        { TEXT("rcp_wood_spear"),   TEXT("削尖木矛") },
        { TEXT("rcp_simple_bow"),   TEXT("简易猎弓") },
        { TEXT("rcp_bone_arrow"),   TEXT("骨簇猎箭") },
        { TEXT("rcp_ginger_stew"),  TEXT("热姜肉汤") }
    };
    return LookupDisplayName(Recipes, RecipeId, RecipeId);
}

} // namespace

AReclaimedFrontierCharacter::AReclaimedFrontierCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    GetCapsuleComponent()->InitCapsuleSize(38.0f, 88.0f);

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f));
    FirstPersonCamera->bUsePawnControlRotation = true;

    HeldGearMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldGearMesh"));
    HeldGearMesh->SetupAttachment(FirstPersonCamera);
    HeldGearMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeldGearMesh->SetCastShadow(false);
    HeldGearMesh->SetRelativeLocation(FVector(36.0f, 22.0f, -18.0f));

    HeldFlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldFlameMesh"));
    HeldFlameMesh->SetupAttachment(HeldGearMesh);
    HeldFlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeldFlameMesh->SetCastShadow(false);
    HeldFlameMesh->SetVisibility(false);

    TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
    TorchLight->SetupAttachment(FirstPersonCamera);
    TorchLight->SetRelativeLocation(FVector(42.0f, 24.0f, -6.0f));
    TorchLight->SetLightColor(FLinearColor(1.0f, 0.56f, 0.18f));
    TorchLight->SetIntensity(3800.0f);
    TorchLight->SetAttenuationRadius(1300.0f);
    TorchLight->SetCastShadows(false);
    TorchLight->SetVisibility(false);

    BuildGhostMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BuildGhostMesh"));
    BuildGhostMesh->SetupAttachment(GetCapsuleComponent());
    BuildGhostMesh->SetUsingAbsoluteLocation(true);
    BuildGhostMesh->SetUsingAbsoluteRotation(true);
    BuildGhostMesh->SetUsingAbsoluteScale(true);
    BuildGhostMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BuildGhostMesh->SetCastShadow(false);
    BuildGhostMesh->SetVisibility(false);

    WindAudioComp = CreateDefaultSubobject<UAudioComponent>(TEXT("WindAudioComp"));
    WindAudioComp->SetupAttachment(GetCapsuleComponent());
    WindAudioComp->bAutoActivate = false;
    WindAudioComp->bAllowSpatialization = false;
    WindAudioComp->SetVolumeMultiplier(0.24f);

    RainAudioComp = CreateDefaultSubobject<UAudioComponent>(TEXT("RainAudioComp"));
    RainAudioComp->SetupAttachment(GetCapsuleComponent());
    RainAudioComp->bAutoActivate = false;
    RainAudioComp->bAllowSpatialization = false;
    RainAudioComp->SetVolumeMultiplier(0.0f);

    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->MaxWalkSpeed = 460.0f;
        Move->MaxWalkSpeedCrouched = 230.0f;
        Move->GetNavAgentPropertiesRef().bCanCrouch = true;
        Move->JumpZVelocity = 480.0f;
    }

    BuildBlueprints = {
        TEXT("bp_campfire"),
        TEXT("bp_lean_to"),
        TEXT("bp_drying_rack"),
        TEXT("bp_fish_trap"),
        TEXT("bp_farm_plot"),
        TEXT("bp_rain_collector"),
        TEXT("mod_foundation"),
        TEXT("mod_wall"),
        TEXT("mod_window_wall"),
        TEXT("mod_doorway"),
        TEXT("mod_roof"),
        TEXT("mod_tarp_roof"),
        TEXT("mod_spike_fence"),
        TEXT("fac_workbench"),
        TEXT("fac_charcoal_kiln"),
        TEXT("fac_clay_kiln"),
        TEXT("fac_smelter"),
        TEXT("fac_forge"),
        TEXT("fac_stone_hearth"),
        TEXT("fac_hide_bed"),
        TEXT("fac_storage_rack")
    };

    QuickCraftOrder = {
        TEXT("rcp_rope"),
        TEXT("rcp_fire_drill"),
        TEXT("rcp_torch"),
        TEXT("rcp_stone_axe"),
        TEXT("rcp_cook_meat"),
        TEXT("rcp_roast_tuber"),
        TEXT("rcp_bandage"),
        TEXT("rcp_splint"),
        TEXT("rcp_grass_pack"),
        TEXT("rcp_wood_spear"),
        TEXT("rcp_simple_bow"),
        TEXT("rcp_bone_arrow"),
        TEXT("rcp_leather_pack"),
        TEXT("rcp_iron_crowbar"),
        TEXT("rcp_stew_ginger")
    };
}

void AReclaimedFrontierCharacter::BeginPlay()
{
    Super::BeginPlay();

    const float GroundZ = ARiverValleyWorld::GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    SetActorLocation(FVector(0.0f, -20000.0f, GroundZ + 110.0f));
    PrevTickLoc = GetActorLocation();

    LoadAudioAndGearAssets();
    UpdateHeldGearVisual(0.0f);
}

void AReclaimedFrontierCharacter::LoadAudioAndGearAssets()
{
    CubeAsset    = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    PlaneAsset   = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    HandsawAsset = SafeLoadCharAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/handsaw_wood/StaticMeshes/handsaw_wood.handsaw_wood"));
    HammerAsset  = SafeLoadCharAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/cross_pein_hammer/StaticMeshes/cross_pein_hammer.cross_pein_hammer"));
    HatchetAsset = SafeLoadCharAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/hatchet/hatchet_2k/StaticMeshes/hatchet_2k.hatchet_2k"));
    CrowbarAsset = SafeLoadCharAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/crowbar_01/crowbar_01_2k/StaticMeshes/crowbar_01_2k.crowbar_01_2k"));
    LanternAsset = SafeLoadCharAsset<UStaticMesh>(TEXT("/Game/Assets/Meshes/Lantern_01/Lantern_01_2k/StaticMeshes/Lantern_01.Lantern_01"));

    if (UMaterialInterface* GhostMat = SafeLoadCharAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_BuildGhost.M_BuildGhost")))
    {
        BuildGhostMID = UMaterialInstanceDynamic::Create(GhostMat, this);
        if (BuildGhostMesh && BuildGhostMID)
        {
            BuildGhostMesh->SetMaterial(0, BuildGhostMID);
        }
    }
    if (UMaterialInterface* FlameMat = SafeLoadCharAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_FlameEmissive.M_FlameEmissive")))
    {
        if (HeldFlameMesh && PlaneAsset)
        {
            HeldFlameMesh->SetStaticMesh(PlaneAsset);
            HeldFlameMesh->SetMaterial(0, FlameMat);
        }
    }

    SfxWind        = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_ForestWind.SFX_ForestWind"));
    SfxRain        = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_RainLoop.SFX_RainLoop"));
    SfxFootDirt    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_FootstepDirt.SFX_FootstepDirt"));
    SfxFootWater   = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_FootstepWater.SFX_FootstepWater"));
    SfxChop        = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_AxeChop.SFX_AxeChop"));
    SfxBuildSnap   = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_BuildSnap.SFX_BuildSnap"));
    SfxPaperRustle = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_PaperRustle.SFX_PaperRustle"));
    SfxBowShoot    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_BowShoot.SFX_BowShoot"));
    SfxWolfHowl    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_WolfHowl.SFX_WolfHowl"));

    if (CanPlayCharAudio())
    {
        if (SfxWind && WindAudioComp)
        {
            WindAudioComp->SetSound(SfxWind);
            WindAudioComp->SetLowPassFilterEnabled(true);
            WindAudioComp->SetLowPassFilterFrequency(18000.0f);
            WindAudioComp->Play();
        }
        if (SfxRain && RainAudioComp)
        {
            RainAudioComp->SetSound(SfxRain);
            RainAudioComp->SetLowPassFilterEnabled(true);
            RainAudioComp->SetLowPassFilterFrequency(18000.0f);
            RainAudioComp->SetVolumeMultiplier(0.01f);
            RainAudioComp->Play();
        }
    }
}

void AReclaimedFrontierCharacter::PlayFoley2D(USoundBase* Sound, float Volume)
{
    if (Sound && CanPlayCharAudio())
    {
        UGameplayStatics::PlaySound2D(this, Sound, Volume);
    }
}

void AReclaimedFrontierCharacter::SyncVisualStateToSession()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;
    const auto& Aw = GM->GetSession()->GetAwakener();

    const FVector TargetLoc = ARiverValleyWorld::MetersToUE(Aw.position) + FVector(0.0f, 0.0f, 95.0f);
    SetActorLocation(TargetLoc, false, nullptr, ETeleportType::TeleportPhysics);
    PrevTickLoc = TargetLoc;
    TorchLight->SetVisibility(Aw.holdingLitTorch);
    if (Aw.crouching && !bIsCrouched) Crouch();
    else if (!Aw.crouching && bIsCrouched) UnCrouch();
    UpdateHeldGearVisual(0.0f);
}

void AReclaimedFrontierCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    const bool bPlaying = GM && GM->IsPlayingMode();

    if (bPlaying && GetCharacterMovement() && GetCharacterMovement()->IsFalling())
    {
        if (!bWasFalling)
        {
            bWasFalling = true;
            PeakAirZ = GetActorLocation().Z;
        }
        else
        {
            PeakAirZ = FMath::Max(PeakAirZ, GetActorLocation().Z);
        }
    }

    if (bPlaying)
    {
        const FVector CurLoc = GetActorLocation();
        const float StepDist = FVector::Dist2D(CurLoc, PrevTickLoc);
        PrevTickLoc = CurLoc;
        if (GetCharacterMovement() && !GetCharacterMovement()->IsFalling() && StepDist > 0.5f)
        {
            StrideAccum += StepDist;
            WalkBobPhase += StepDist * 0.032f;
            if (StrideAccum >= 115.0f)
            {
                StrideAccum = 0.0f;
                const bool bInWater = CurLoc.Z < -15.0f;
                PlayFoley2D(bInWater ? SfxFootWater.Get() : SfxFootDirt.Get(), 0.42f);
            }
        }
    }

    if (SwingTimer > 0.0f)
    {
        SwingTimer = FMath::Max(0.0f, SwingTimer - DeltaSeconds * 3.8f);
    }

    BreathTime += DeltaSeconds;
    SwayYaw   = FMath::FInterpTo(SwayYaw,   0.0f, DeltaSeconds, 9.0f);
    SwayPitch = FMath::FInterpTo(SwayPitch, 0.0f, DeltaSeconds, 9.0f);
    CameraKickPitch = FMath::FInterpTo(CameraKickPitch, 0.0f, DeltaSeconds, 11.0f);
    CameraKickRoll  = FMath::FInterpTo(CameraKickRoll,  0.0f, DeltaSeconds, 11.0f);

    const float TargetCrouchZ = bIsCrouched ? -32.0f : 0.0f;
    CrouchEyeOffset = FMath::FInterpTo(CrouchEyeOffset, TargetCrouchZ, DeltaSeconds, 10.0f);
    if (FirstPersonCamera)
    {
        FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f + CrouchEyeOffset));
        FirstPersonCamera->SetRelativeRotation(FRotator(CameraKickPitch, 0.0f, CameraKickRoll));
    }

    UpdateHeldGearVisual(DeltaSeconds);
    if (bBuildPreviewActive && bPlaying)
    {
        UpdateBuildGhost();
    }
    else if (BuildGhostMesh)
    {
        BuildGhostMesh->SetVisibility(false);
    }

    PromptAccum += DeltaSeconds;
    if (PromptAccum >= 0.1f)
    {
        PromptAccum = 0.0f;
        UpdateAmbientAudioAndContext(0.1f);
    }
}

void AReclaimedFrontierCharacter::UpdateHeldGearVisual(float)
{
    if (!HeldGearMesh) return;
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession() || GM->GetUiMode() == ERFUiMode::MainMenu)
    {
        HeldGearMesh->SetVisibility(false);
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
        return;
    }

    const auto* Session = GM->GetSession();
    const bool bTorch = Session->GetAwakener().holdingLitTorch;
    const float BreathY = FMath::Sin(BreathTime * 1.6f) * 0.35f;
    const float BreathZ = FMath::Cos(BreathTime * 3.2f) * 0.25f;
    const float BobY = FMath::Sin(WalkBobPhase) * 1.4f + BreathY + SwayYaw * 0.65f;
    const float BobZ = FMath::Abs(FMath::Cos(WalkBobPhase)) * 1.1f + BreathZ - SwayPitch * 0.55f;
    const float SwingAngle = FMath::Sin(SwingTimer * PI) * 44.0f;

    HeldGearMesh->SetVisibility(true);
    HeldGearMesh->EmptyOverrideMaterials();
    if (bTorch)
    {
        if (LanternAsset)
        {
            HeldGearMesh->SetStaticMesh(LanternAsset);
            HeldGearMesh->SetRelativeLocation(FVector(36.0f, 22.0f + BobY, -22.0f + BobZ));
            HeldGearMesh->SetRelativeRotation(FRotator(6.0f - SwingAngle * 0.4f + SwayPitch, -18.0f + SwayYaw, -4.0f));
            HeldGearMesh->SetRelativeScale3D(FVector(1.05f));
            if (HeldFlameMesh)
            {
                HeldFlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 11.0f));
                HeldFlameMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
                HeldFlameMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.18f));
                HeldFlameMesh->SetVisibility(true);
            }
        }
        else if (CubeAsset)
        {
            HeldGearMesh->SetStaticMesh(CubeAsset);
            HeldGearMesh->SetRelativeLocation(FVector(36.0f, 22.0f + BobY, -16.0f + BobZ));
            HeldGearMesh->SetRelativeRotation(FRotator(18.0f - SwingAngle + SwayPitch, SwayYaw, -8.0f));
            HeldGearMesh->SetRelativeScale3D(FVector(0.045f, 0.045f, 0.42f));
            if (HeldFlameMesh)
            {
                HeldFlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 52.0f));
                HeldFlameMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
                HeldFlameMesh->SetRelativeScale3D(FVector(2.8f, 2.8f, 3.6f));
                HeldFlameMesh->SetVisibility(true);
            }
        }
    }
    else if (bBuildPreviewActive && HammerAsset)
    {
        HeldGearMesh->SetStaticMesh(HammerAsset);
        HeldGearMesh->SetRelativeLocation(FVector(34.0f, 21.0f + BobY, -18.0f + BobZ));
        HeldGearMesh->SetRelativeRotation(FRotator(24.0f - SwingAngle + SwayPitch, 15.0f + SwayYaw, -8.0f));
        HeldGearMesh->SetRelativeScale3D(FVector(0.85f));
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
    }
    else if (HatchetAsset || HandsawAsset || HammerAsset)
    {
        UStaticMesh* SurvivalTool = HatchetAsset ? HatchetAsset.Get() : (HammerAsset ? HammerAsset.Get() : HandsawAsset.Get());
        HeldGearMesh->SetStaticMesh(SurvivalTool);
        HeldGearMesh->SetRelativeLocation(FVector(35.0f, 21.0f + BobY, -21.0f + BobZ));
        if (SurvivalTool == HatchetAsset)
        {
            HeldGearMesh->SetRelativeRotation(FRotator(26.0f - SwingAngle + SwayPitch, -78.0f + SwayYaw, -12.0f));
            HeldGearMesh->SetRelativeScale3D(FVector(0.95f));
        }
        else
        {
            HeldGearMesh->SetRelativeRotation(FRotator(12.0f - SwingAngle + SwayPitch, -82.0f + SwayYaw, -14.0f));
            HeldGearMesh->SetRelativeScale3D(FVector(0.75f));
        }
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
    }
    else
    {
        HeldGearMesh->SetVisibility(false);
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
    }
}

bool AReclaimedFrontierCharacter::IsBlueprintAffordable(const FString& BpId) const
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return false;
    const auto* Session = GM->GetSession();
    const ReclaimedFrontier::StructureDef* Def = Session->GetRegistry().FindStructure(TCHAR_TO_UTF8(*BpId));
    if (!Def) return false;
    for (const auto& Ing : Def->costs)
    {
        if (Session->GetItemCount(Ing.itemId) < Ing.count) return false;
    }
    return true;
}

void AReclaimedFrontierCharacter::UpdateBuildGhost()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetValleyWorld() || !BuildGhostMesh) return;

    const FString& BpId = GetActiveBlueprintId();
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    const FVector PlaceLocCm = GetActorLocation() + Forward * 280.0f;
    const int GridX = FMath::RoundToInt(static_cast<float>(PlaceLocCm.X / 100.0) / 2.0f);
    const int GridY = FMath::RoundToInt(static_cast<float>(PlaceLocCm.Y / 100.0) / 2.0f);
    const float SnappedXm = GridX * 2.0f;
    const float SnappedYm = GridY * 2.0f;
    const float GroundZ = ARiverValleyWorld::GetValleyHeightMeters(SnappedXm, SnappedYm) * 100.0f;

    FVector PreviewScale;
    float ZOff = 0.0f;
    UStaticMesh* PreviewMesh = GM->GetValleyWorld()->GetPreviewMeshForBlueprint(BpId, PreviewScale, ZOff);
    BuildGhostMesh->SetStaticMesh(PreviewMesh ? PreviewMesh : CubeAsset.Get());
    BuildGhostMesh->SetWorldLocation(FVector(SnappedXm * 100.0f, SnappedYm * 100.0f, GroundZ + ZOff));
    BuildGhostMesh->SetWorldRotation(FRotator::ZeroRotator);
    BuildGhostMesh->SetWorldScale3D(PreviewScale);
    BuildGhostMesh->SetVisibility(true);

    if (BuildGhostMID)
    {
        const bool bValid = IsBlueprintAffordable(BpId);
        BuildGhostMID->SetVectorParameterValue(TEXT("TintColor"), bValid ? FLinearColor(0.12f, 0.92f, 0.38f, 1.0f) : FLinearColor(0.95f, 0.18f, 0.16f, 1.0f));
        BuildGhostMID->SetScalarParameterValue(TEXT("Opacity"), 0.42f);
    }
}

void AReclaimedFrontierCharacter::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    if (bWasFalling)
    {
        bWasFalling = false;
        const float FallMeters = (PeakAirZ - GetActorLocation().Z) / 100.0f;
        if (FallMeters > 2.0f)
        {
            if (AReclaimedFrontierGameMode* GM = GetRFGameMode(); GM && GM->GetSession())
            {
                GM->GetSession()->ApplyFallDamage(FallMeters);
                GM->SyncPawnIfEpochChanged();
                if (FallMeters >= 4.0f && !GM->GetSession()->IsGameOver())
                {
                    GM->SetLastToast(TEXT("高处跌落骨折！按 H 制作木夹板 / 按 5 使用固定"));
                }
            }
        }
    }
}

AReclaimedFrontierCharacter::FInteractCandidate AReclaimedFrontierCharacter::FindNearestInteractable() const
{
    FInteractCandidate Out;
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return Out;

    const auto* Session = GM->GetSession();
    const FVector Loc = GetActorLocation();

    const FVector TowerTopPos = ARiverValleyWorld::GetWatchtowerTopPosCm();
    if (!Session->HasClimbedWatchtower() &&
        FVector::Dist2D(Loc, TowerTopPos) < 550.0f &&
        Loc.Z > TowerTopPos.Z - 250.0f)
    {
        Out.Kind = EInteractKind::Watchtower;
        Out.PromptText = TEXT("[E] 登顶瞭望塔眺望测绘（解锁北岸路线 & 结束新手引导 M06）");
        return Out;
    }

    // Vertical Firewatch Wooden Ladder Base/Top Climb Interaction (Ladder sits at +X face: X=-15755, Y=-6000)
    const FVector LadderBasePos(-15755.0f, -6000.0f, ARiverValleyWorld::GetValleyHeightMeters(-157.55f, -60.0f) * 100.0f);
    if (Loc.Z < TowerTopPos.Z - 220.0f && FVector::Dist2D(Loc, LadderBasePos) < 420.0f)
    {
        Out.Kind = EInteractKind::WatchtowerLadder;
        Out.TargetId = TEXT("UP");
        Out.PromptText = TEXT("[E] 沿木梯攀登西岭瞭望塔");
        return Out;
    }
    if (Session->HasClimbedWatchtower() && Loc.Z > TowerTopPos.Z - 200.0f && FVector::Dist2D(Loc, FVector(-15780.0f, -6000.0f, TowerTopPos.Z)) < 260.0f)
    {
        Out.Kind = EInteractKind::WatchtowerLadder;
        Out.TargetId = TEXT("DOWN");
        Out.PromptText = TEXT("[E] 沿木梯返回林间地面");
        return Out;
    }

    if (!Session->HasCrossedBridge() && FVector::Dist2D(Loc, ARiverValleyWorld::GetBridgeGapPosCm()) < 900.0f)
    {
        Out.Kind = EInteractKind::BridgeGap;
        Out.PromptText = TEXT("[E] 搭建木跳板跨越坍塌公路桥");
        return Out;
    }

    if (Session->HasCrossedBridge())
    {
        bool bRelicCollected = false;
        for (const auto& R : Session->GetRelics())
        {
            if (R.id == "relic_bridge_tarp") bRelicCollected = R.collected;
        }
        if (!bRelicCollected && FVector::Dist2D(Loc, ARiverValleyWorld::GetBridgeRelicPosCm()) < 600.0f)
        {
            Out.Kind = EInteractKind::BridgeRelic;
            Out.PromptText = TEXT("[E] 拾取旧世防水篷布残件");
            return Out;
        }
    }

    if (ARiverValleyWorld* WorldRef = GM->GetValleyWorld())
    {
        for (const FArchiveBeaconVisual& Arc : WorldRef->GetArchiveBeacons())
        {
            if (FVector::Dist(Loc, Arc.WorldPosCm) < 550.0f)
            {
                Out.Kind = EInteractKind::Archive;
                Out.TargetId = Arc.Id;
                Out.ExtraLabel = Arc.LocationLabel;
                Out.PromptText = FString::Printf(TEXT("[E] 查看遗留线索：%s"), *Arc.LocationLabel);
                return Out;
            }
        }
    }

    for (const auto& Str : Session->GetStructures())
    {
        if (FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Str.position)) >= 450.0f) continue;

        if (Str.structureId == "bp_farm_plot")
        {
            Out.Kind = EInteractKind::FarmPlot;
            Out.TargetId = UTF8_TO_TCHAR(Str.placedId.c_str());
            Out.PromptText = TEXT("[E] 播种或收获露天田垄作物");
            return Out;
        }
        if (Str.structureId == "bp_fish_trap" || Str.structureId == "bp_rain_collector" ||
            Str.structureId == "bp_drying_rack" || Str.structureId == "bp_tanning_rack")
        {
            Out.Kind = EInteractKind::PassiveStation;
            Out.TargetId = UTF8_TO_TCHAR(Str.placedId.c_str());
            Out.PromptText = FString::Printf(TEXT("[E] 收集 / 挂放 (%s)"), *GetDisplayBlueprintName(UTF8_TO_TCHAR(Str.structureId.c_str())));
            return Out;
        }
        if (Str.structureId == "mod_doorway")
        {
            Out.Kind = EInteractKind::Doorway;
            Out.TargetId = UTF8_TO_TCHAR(Str.placedId.c_str());
            Out.PromptText = Str.doorOpen ? TEXT("[E] 关闭木门") : TEXT("[E] 打开木门");
            return Out;
        }
    }

    for (const auto& Node : Session->GetResourceNodes())
    {
        if (!Node.harvested && FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Node.position)) < 500.0f)
        {
            Out.Kind = EInteractKind::ResourceNode;
            Out.TargetId = UTF8_TO_TCHAR(Node.id.c_str());
            Out.PromptText = FString::Printf(TEXT("[E] 采集%s (+%d)"), *GetDisplayItemName(UTF8_TO_TCHAR(Node.itemId.c_str())), Node.yieldCount);
            return Out;
        }
    }

    const bool bHasLoadedBow = Session->GetItemCount("wpn_simple_bow") > 0 && Session->GetItemCount("ammo_bone_arrow") > 0;
    const float MaxHuntMeters = bHasLoadedBow ? 45.0f : 5.0f;
    for (const auto& Wild : Session->GetWildlife())
    {
        const float DistM = FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Wild.position)) / 100.0f;
        if (Wild.alive && DistM <= MaxHuntMeters)
        {
            Out.Kind = EInteractKind::Wildlife;
            Out.TargetId = UTF8_TO_TCHAR(Wild.entityId.c_str());
            Out.DistM = DistM;
            Out.PromptText = FString::Printf(TEXT("[E] 狩猎%s · 按 C 蹲伏潜行"), *GetDisplayWildlifeName(UTF8_TO_TCHAR(Wild.speciesId.c_str())));
            return Out;
        }
    }

    if (FMath::Abs(Loc.Y) < 1800.0f && Loc.Z < 100.0f)
    {
        Out.Kind = EInteractKind::CreekWater;
        Out.PromptText = TEXT("[E] 饮用浅溪水（警告：生水可能引起感染）");
        return Out;
    }

    Out.Kind = EInteractKind::ForageFallback;
    return Out;
}

void AReclaimedFrontierCharacter::UpdateAmbientAudioAndContext(float)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;

    ReclaimedFrontier::SurvivalSession* Session = GM->GetSession();
    const FVector Loc = GetActorLocation();

    if (GM->IsPlayingMode())
    {
        GM->SyncPawnIfEpochChanged();
        Session->SetPlayerPosition(ARiverValleyWorld::UEToMeters(Loc));
        Session->SetCrouching(bIsCrouched);
        Session->SetElevationMeters(static_cast<float>(Loc.Z / 100.0) + 58.0f);
    }

    const bool bSheltered = Session->IsPlayerInShelter();
    const float LpfFreq = bSheltered ? 650.0f : 18000.0f;
    const bool bRaining = Session->GetWeather() == ReclaimedFrontier::WeatherType::Rain;

    if (WindAudioComp) WindAudioComp->SetLowPassFilterFrequency(LpfFreq);
    if (RainAudioComp)
    {
        RainAudioComp->SetLowPassFilterFrequency(LpfFreq);
        RainAudioComp->SetVolumeMultiplier(bRaining ? 0.55f : 0.0f);
    }
    if (GM->GetValleyWorld())
    {
        GM->GetValleyWorld()->UpdateRainAnchor(Loc, bRaining);
    }

    const bool bNightNow = Session->IsNight();
    if (bNightNow && !bWasNight)
    {
        PlayFoley2D(SfxWolfHowl, 0.50f);
    }
    bWasNight = bNightNow;

    ContextPrompt = FindNearestInteractable().PromptText;
}

void AReclaimedFrontierCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (!PlayerInputComponent) return;

    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AReclaimedFrontierCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AReclaimedFrontierCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AReclaimedFrontierCharacter::TurnInput);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AReclaimedFrontierCharacter::LookUpInput);

    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &AReclaimedFrontierCharacter::StartJumpAction);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &AReclaimedFrontierCharacter::StartSprint);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &AReclaimedFrontierCharacter::StopSprint);
    PlayerInputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleCrouchAction);
    PlayerInputComponent->BindAction(TEXT("ToggleTorch"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleTorchAction);
    PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &AReclaimedFrontierCharacter::InteractAction);
    PlayerInputComponent->BindAction(TEXT("PrimaryAction"), IE_Pressed, this, &AReclaimedFrontierCharacter::PrimaryAction);
    PlayerInputComponent->BindAction(TEXT("CancelBuild"), IE_Pressed, this, &AReclaimedFrontierCharacter::CancelBuildAction);
    PlayerInputComponent->BindAction(TEXT("TogglePause"), IE_Pressed, this, &AReclaimedFrontierCharacter::TogglePauseAction);
    PlayerInputComponent->BindAction(TEXT("CycleBlueprint"), IE_Pressed, this, &AReclaimedFrontierCharacter::CycleBlueprintAction);
    PlayerInputComponent->BindAction(TEXT("PlaceStructure"), IE_Pressed, this, &AReclaimedFrontierCharacter::PlaceStructureAction);
    PlayerInputComponent->BindAction(TEXT("DismantleNearest"), IE_Pressed, this, &AReclaimedFrontierCharacter::DismantleNearestAction);
    PlayerInputComponent->BindAction(TEXT("QuickCraft"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickCraftAction);
    PlayerInputComponent->BindAction(TEXT("RestSave"), IE_Pressed, this, &AReclaimedFrontierCharacter::RestAndSaveAction);
    PlayerInputComponent->BindAction(TEXT("ToggleMap"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleMapAction);
    PlayerInputComponent->BindAction(TEXT("ToggleJournal"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleJournalAction);
    PlayerInputComponent->BindAction(TEXT("DropMarker"), IE_Pressed, this, &AReclaimedFrontierCharacter::DropMarkerAction);

    PlayerInputComponent->BindAction(TEXT("QuickEatMeat"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickEatMeat);
    PlayerInputComponent->BindAction(TEXT("QuickEatBerry"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickEatBerry);
    PlayerInputComponent->BindAction(TEXT("QuickDrinkWater"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickDrinkWater);
    PlayerInputComponent->BindAction(TEXT("QuickUseBandage"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickBandage);
    PlayerInputComponent->BindAction(TEXT("QuickUseSplint"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickSplint);
    PlayerInputComponent->BindAction(TEXT("QuickStew"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickStew);

    PlayerInputComponent->BindAction(TEXT("SaveCheckpoint"), IE_Pressed, this, &AReclaimedFrontierCharacter::SaveAction);
    PlayerInputComponent->BindAction(TEXT("LoadCheckpoint"), IE_Pressed, this, &AReclaimedFrontierCharacter::LoadAction);
    PlayerInputComponent->BindAction(TEXT("CycleWeather"), IE_Pressed, this, &AReclaimedFrontierCharacter::WeatherAction);
    PlayerInputComponent->BindAction(TEXT("SkipTime4H"), IE_Pressed, this, &AReclaimedFrontierCharacter::SkipTimeAction);
    PlayerInputComponent->BindAction(TEXT("ToggleDebugHud"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleDebugHudAction);
}

AReclaimedFrontierGameMode* AReclaimedFrontierCharacter::GetRFGameMode() const
{
    return GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
}

AReclaimedFrontierHUD* AReclaimedFrontierCharacter::GetRFHUD() const
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    return PC ? Cast<AReclaimedFrontierHUD>(PC->GetHUD()) : nullptr;
}

void AReclaimedFrontierCharacter::MoveForward(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    if (Value != 0.0f) AddMovementInput(GetActorForwardVector(), Value);
}

void AReclaimedFrontierCharacter::MoveRight(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    if (Value != 0.0f) AddMovementInput(GetActorRightVector(), Value);
}

void AReclaimedFrontierCharacter::TurnInput(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    AddControllerYawInput(Value);
    SwayYaw = FMath::Clamp(SwayYaw - Value * 2.2f, -6.5f, 6.5f);
}

void AReclaimedFrontierCharacter::LookUpInput(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    AddControllerPitchInput(Value);
    SwayPitch = FMath::Clamp(SwayPitch + Value * 1.8f, -5.0f, 5.0f);
}

void AReclaimedFrontierCharacter::StartJumpAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    Jump();
}

void AReclaimedFrontierCharacter::StartSprint()
{
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        float CostMult = 1.0f;
        if (AReclaimedFrontierGameMode* GM = GetRFGameMode(); GM && GM->GetSession())
        {
            CostMult = GM->GetSession()->GetAwakener().vitals.staminaCostMultiplier;
        }
        Move->MaxWalkSpeed = (CostMult < 0.9f) ? 740.0f : 680.0f;
    }
}

void AReclaimedFrontierCharacter::StopSprint()
{
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->MaxWalkSpeed = 460.0f;
    }
}

void AReclaimedFrontierCharacter::ToggleCrouchAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession()) return;
    const bool bTargetCrouch = !bIsCrouched;
    if (bTargetCrouch) Crouch(); else UnCrouch();
    GM->GetSession()->SetCrouching(bTargetCrouch);
    GM->SetLastToast(bTargetCrouch ? TEXT("潜行蹲伏：可安静靠近梅花鹿而不被惊走") : TEXT("恢复站立姿态"));
}

void AReclaimedFrontierCharacter::ToggleTorchAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession()) return;
    auto* Session = GM->GetSession();

    const bool bNextLit = !Session->GetAwakener().holdingLitTorch;
    if (bNextLit && Session->GetItemCount("tool_torch") <= 0)
    {
        GM->SetLastToast(TEXT("背包暂无火把，请先按 H 制作火把"));
        return;
    }

    Session->SetHoldingLitTorch(bNextLit);
    TorchLight->SetVisibility(bNextLit);
    UpdateHeldGearVisual(0.0f);
    if (bNextLit)
    {
        const auto Repel = Session->RepelWolvesWithTorch();
        GM->SyncWorldImmediate();
        GM->SetLastToast(Repel.ok ? TEXT("举起火把！附近灰狼已被火光惊退") : TEXT("点燃火把：夜间可驱离狼群并提供照明"));
    }
    else
    {
        GM->SetLastToast(TEXT("熄灭火把"));
    }
}

void AReclaimedFrontierCharacter::PrimaryAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode()) return;
    if (bBuildPreviewActive)
    {
        PlaceStructureAction();
    }
    else
    {
        InteractAction();
    }
}

void AReclaimedFrontierCharacter::CancelBuildAction()
{
    if (bBuildPreviewActive)
    {
        bBuildPreviewActive = false;
        if (BuildGhostMesh) BuildGhostMesh->SetVisibility(false);
        if (auto* GM = GetRFGameMode()) GM->SetLastToast(TEXT("已收起建造预览（按 B 重新开启）"));
    }
}

void AReclaimedFrontierCharacter::TogglePauseAction()
{
    if (auto* GM = GetRFGameMode())
    {
        GM->TogglePauseMenu();
    }
}

void AReclaimedFrontierCharacter::InteractAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession()) return;
    auto* Session = GM->GetSession();
    SwingTimer = 1.0f;
    CameraKickPitch = -1.6f;
    CameraKickRoll  = 1.2f;

    const FInteractCandidate Cand = FindNearestInteractable();
    switch (Cand.Kind)
    {
        case EInteractKind::Watchtower:
            Session->ClimbWatchtower();
            PlayFoley2D(SfxPaperRustle, 0.8f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(TEXT("登顶林地瞭望塔！整片河谷地图已绘入草图，新手指引圆满完成，去跨过断桥探索北岸吧！"));
            return;

        case EInteractKind::WatchtowerLadder:
        {
            const FVector TowerTopPos = ARiverValleyWorld::GetWatchtowerTopPosCm();
            if (Cand.TargetId == TEXT("UP"))
            {
                SetActorLocation(FVector(-15845.0f, -6000.0f, TowerTopPos.Z + 45.0f), false, nullptr, ETeleportType::TeleportPhysics);
                if (AController* PC = GetController()) PC->SetControlRotation(FRotator(-6.0f, 22.0f, 0.0f));
                GM->SetLastToast(TEXT("沿木梯登上西岭瞭望塔平台"));
            }
            else
            {
                const float GroundZ = ARiverValleyWorld::GetValleyHeightMeters(-156.8f, -60.0f) * 100.0f;
                SetActorLocation(FVector(-15680.0f, -6000.0f, GroundZ + 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
                GM->SetLastToast(TEXT("沿木梯安全回到地面"));
            }
            PlayFoley2D(SfxBuildSnap, 0.65f);
            return;
        }

        case EInteractKind::BridgeGap:
            Session->CrossCollapsedBridge();
            PlayFoley2D(SfxBuildSnap, 0.85f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(TEXT("木跳板已架设！坍塌公路桥通道打通，北端尽头有旧世防水篷布！"));
            return;

        case EInteractKind::BridgeRelic:
            if (Session->CollectRelic("relic_bridge_tarp").ok)
            {
                PlayFoley2D(SfxPaperRustle, 0.7f);
                GM->SyncWorldImmediate();
                GM->SetLastToast(TEXT("获得旧世残骸：防水篷布残件！现可建造永久免维修防水屋顶"));
            }
            return;

        case EInteractKind::Archive:
        {
            const std::string ArcIdStr = TCHAR_TO_UTF8(*Cand.TargetId);
            Session->DiscoverArchive(ArcIdStr);
            PlayFoley2D(SfxPaperRustle, 0.75f);
            FString ArcText = TEXT("档案内容已记录到手记 [J]");
            for (const auto& Def : Session->GetRegistry().archives)
            {
                if (Def.id == ArcIdStr)
                {
                    ArcText = UTF8_TO_TCHAR(Def.text.c_str());
                    break;
                }
            }
            GM->SetLastToast(FString::Printf(TEXT("【%s】%s"), *Cand.ExtraLabel, *ArcText));
            return;
        }

        case EInteractKind::FarmPlot:
        {
            const std::string FarmId = TCHAR_TO_UTF8(*Cand.TargetId);
            if (Session->HarvestCrop(FarmId, 0).ok)
            {
                PlayFoley2D(SfxChop, 0.55f);
                GM->SetLastToast(TEXT("已收获露天田垄作物！"));
            }
            else if (Session->PlantCrop(FarmId, 0, "crop_fiber").ok)
            {
                PlayFoley2D(SfxChop, 0.45f);
                GM->SetLastToast(TEXT("已在田垄第 1 格播下纤维草种子"));
            }
            else
            {
                GM->SetLastToast(TEXT("田垄生长中（无枯萎惩罚），如需种植请准备种子包"));
            }
            return;
        }

        case EInteractKind::PassiveStation:
        {
            const std::string StId = TCHAR_TO_UTF8(*Cand.TargetId);
            if (Session->CollectPassiveOutputs(StId).ok)
            {
                PlayFoley2D(SfxBuildSnap, 0.6f);
                GM->SetLastToast(TEXT("已收取被动加工产物！"));
            }
            else if (Session->StartPassiveJob(StId, "rcp_make_jerky").ok || Session->StartPassiveJob(StId, "rcp_tan_hide").ok)
            {
                GM->SetLastToast(TEXT("已放入风干/晒皮架，等待 0.5~1 游戏日自动熟成"));
            }
            else
            {
                GM->SetLastToast(TEXT("加工装置运行中（或暂无对应生肉/生皮原料）"));
            }
            return;
        }

        case EInteractKind::Doorway:
        {
            const std::string DoorId = TCHAR_TO_UTF8(*Cand.TargetId);
            bool bNowOpen = true;
            for (const auto& S : Session->GetStructures())
            {
                if (S.placedId == DoorId) { bNowOpen = !S.doorOpen; break; }
            }
            Session->ToggleDoor(DoorId, bNowOpen);
            PlayFoley2D(SfxBuildSnap, 0.65f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(bNowOpen ? TEXT("木门已打开（可自由穿行）") : TEXT("木门已关闭（恢复密闭庇护所保暖）"));
            return;
        }

        case EInteractKind::ResourceNode:
        {
            const auto Res = Session->GatherWorldNode(TCHAR_TO_UTF8(*Cand.TargetId));
            if (Res.ok) PlayFoley2D(SfxChop, 0.72f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? TEXT("采集资源成功") : UTF8_TO_TCHAR(Res.reason.c_str()));
            return;
        }

        case EInteractKind::Wildlife:
        {
            const bool bHasBow = Session->GetItemCount("wpn_simple_bow") > 0 && Session->GetItemCount("ammo_bone_arrow") > 0;
            const std::string Weapon = bHasBow ? "wpn_simple_bow"
                : (Session->GetItemCount("wpn_wood_spear") > 0 ? "wpn_wood_spear" : "");
            PlayFoley2D(bHasBow ? SfxBowShoot.Get() : SfxChop.Get(), 0.75f);
            const auto Res = Session->AttackWildlife(TCHAR_TO_UTF8(*Cand.TargetId), Weapon, Cand.DistM);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? TEXT("狩猎命中！") : UTF8_TO_TCHAR(Res.reason.c_str()));
            return;
        }

        case EInteractKind::CreekWater:
            Session->DrinkRawWater();
            GM->SetLastToast(TEXT("饮用了溪水（解渴 +25，但引发轻度感染：按 4 用草药绷带或 6 喝草药热茶清除）"));
            return;

        default:
            PlayFoley2D(SfxChop, 0.52f);
            Session->GatherResource("mat_stick", 2, false);
            Session->GatherResource("mat_stone", 2, false);
            Session->GatherResource("mat_vine", 2, false);
            GM->SetLastToast(TEXT("在林地灌木与碎石堆拾取：树枝+2 石块+2 藤蔓+2"));
            return;
    }
}

void AReclaimedFrontierCharacter::CycleBlueprintAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || BuildBlueprints.Num() == 0) return;
    if (!bBuildPreviewActive)
    {
        bBuildPreviewActive = true;
    }
    else
    {
        BuildIndex = (BuildIndex + 1) % BuildBlueprints.Num();
    }
    GM->SetLastToast(FString::Printf(TEXT("建造蓝图：%s（左键/G 放置 | 右键取消 | X 原价拆解）"), *GetDisplayBlueprintName(BuildBlueprints[BuildIndex])));
}

void AReclaimedFrontierCharacter::PlaceStructureAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession()) return;

    const FString& BpId = GetActiveBlueprintId();
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    const FVector PlaceLocCm = GetActorLocation() + Forward * 280.0f;
    const int GridX = FMath::RoundToInt(static_cast<float>(PlaceLocCm.X / 100.0) / 2.0f);
    const int GridY = FMath::RoundToInt(static_cast<float>(PlaceLocCm.Y / 100.0) / 2.0f);
    const bool bWall = (BpId == TEXT("mod_wall") || BpId == TEXT("mod_window_wall") || BpId == TEXT("mod_doorway"));
    const bool bRoof = (BpId == TEXT("mod_roof") || BpId == TEXT("mod_tarp_roof"));
    const int GridZ = bWall ? 1 : (bRoof ? 2 : 0);
    const float SnappedXm = GridX * 2.0f;
    const float SnappedYm = GridY * 2.0f;
    const ReclaimedFrontier::WorldPosition PosM = {
        SnappedXm,
        SnappedYm,
        ARiverValleyWorld::GetValleyHeightMeters(SnappedXm, SnappedYm)
    };

    const auto Res = GM->GetSession()->PlaceStructure(TCHAR_TO_UTF8(*BpId), PosM, GridX, GridY, GridZ);
    if (Res.ok) PlayFoley2D(SfxBuildSnap, 0.78f);
    GM->SyncWorldImmediate();
    const FString BpDisplay = GetDisplayBlueprintName(BpId);
    GM->SetLastToast(Res.ok
        ? FString::Printf(TEXT("已建造：%s"), *BpDisplay)
        : FString::Printf(TEXT("无法建造 %s：%s"), *BpDisplay, UTF8_TO_TCHAR(Res.reason.c_str())));
}

void AReclaimedFrontierCharacter::DismantleNearestAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession()) return;
    auto* Session = GM->GetSession();

    const FVector Loc = GetActorLocation();
    std::string BestId;
    float BestDist = 600.0f;
    for (const auto& Str : Session->GetStructures())
    {
        const float D = FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Str.position));
        if (D < BestDist)
        {
            BestDist = D;
            BestId = Str.placedId;
        }
    }
    if (BestId.empty())
    {
        GM->SetLastToast(TEXT("附近 6 米内无可拆解构筑"));
        return;
    }

    const auto Res = Session->DismantleStructure(BestId);
    if (Res.ok) PlayFoley2D(SfxBuildSnap, 0.6f);
    GM->SyncWorldImmediate();
    GM->SetLastToast(Res.ok ? TEXT("已拆解构筑：100% 材料已无损退还") : UTF8_TO_TCHAR(Res.reason.c_str()));
}

void AReclaimedFrontierCharacter::QuickCraftAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession() || QuickCraftOrder.Num() == 0) return;

    const FString& RecipeId = QuickCraftOrder[CraftIndex];
    const auto Res = GM->GetSession()->CraftRecipe(TCHAR_TO_UTF8(*RecipeId));
    if (Res.ok) PlayFoley2D(SfxBuildSnap, 0.7f);
    CraftIndex = (CraftIndex + 1) % QuickCraftOrder.Num();

    const FString CurRecipe = GetDisplayRecipeName(RecipeId);
    const FString NextRecipe = GetDisplayRecipeName(QuickCraftOrder[CraftIndex]);
    GM->SetLastToast(Res.ok
        ? FString::Printf(TEXT("制作完成：%s（下个配方：%s）"), *CurRecipe, *NextRecipe)
        : FString::Printf(TEXT("尝试制作 %s：%s（再按 H 切换下一配方或 E 采集）"), *CurRecipe, UTF8_TO_TCHAR(Res.reason.c_str())));
}

void AReclaimedFrontierCharacter::RestAndSaveAction()
{
    if (AReclaimedFrontierGameMode* GM = GetRFGameMode())
    {
        GM->SaveCheckpointToDisk();
    }
}

void AReclaimedFrontierCharacter::ToggleMapAction()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        PlayFoley2D(SfxPaperRustle, 0.7f);
        Hud->ToggleMapOverlay();
    }
}

void AReclaimedFrontierCharacter::ToggleJournalAction()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        PlayFoley2D(SfxPaperRustle, 0.7f);
        Hud->ToggleJournalOverlay();
    }
}

void AReclaimedFrontierCharacter::DropMarkerAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode() || !GM->GetSession()) return;
    auto* Session = GM->GetSession();
    const auto PosM = ARiverValleyWorld::UEToMeters(GetActorLocation());

    for (const auto& M : Session->GetCartography().markers)
    {
        const float DistSq = (M.position.x - PosM.x) * (M.position.x - PosM.x) + (M.position.y - PosM.y) * (M.position.y - PosM.y);
        if (DistSq <= 225.0f)
        {
            Session->RemoveMapMarker(M.id);
            GM->SetLastToast(TEXT("已移除附近的地图自定义路标"));
            return;
        }
    }

    Session->AddMapMarker("路标", PosM);
    PlayFoley2D(SfxPaperRustle, 0.65f);
    GM->SetLastToast(FString::Printf(TEXT("已在测绘地图标记坐标 (%.0f, %.0f) [同点再按K取消]"), PosM.x, PosM.y));
}

void AReclaimedFrontierCharacter::QuickConsumeItem(const char* ItemId, const TCHAR* Label, int32 SlotIdx)
{
    ActiveHotbarSlot = SlotIdx;
    if (AReclaimedFrontierGameMode* GM = GetRFGameMode(); GM && GM->IsPlayingMode() && GM->GetSession())
    {
        const auto Res = GM->GetSession()->ConsumeItem(ItemId);
        GM->SetLastToast(Res.ok ? FString::Printf(TEXT("已使用：%s"), Label) : FString::Printf(TEXT("背包中暂无 %s"), Label));
    }
}

void AReclaimedFrontierCharacter::QuickEatMeat()   { QuickConsumeItem("food_cooked_meat", TEXT("烤肉"), 0); }
void AReclaimedFrontierCharacter::QuickEatBerry()  { QuickConsumeItem("mat_berry", TEXT("浆果"), 1); }
void AReclaimedFrontierCharacter::QuickDrinkWater(){ QuickConsumeItem("food_clean_water", TEXT("洁净饮水"), 2); }
void AReclaimedFrontierCharacter::QuickBandage()   { QuickConsumeItem("med_bandage", TEXT("草药绷带"), 3); }
void AReclaimedFrontierCharacter::QuickSplint()    { QuickConsumeItem("med_splint", TEXT("木夹板"), 4); }
void AReclaimedFrontierCharacter::QuickStew()      { QuickConsumeItem("stew_ginger_meat", TEXT("热姜肉汤"), 5); }

void AReclaimedFrontierCharacter::SaveAction() { RestAndSaveAction(); }
void AReclaimedFrontierCharacter::LoadAction() { if (auto* GM = GetRFGameMode()) GM->LoadCheckpointFromDisk(); }
void AReclaimedFrontierCharacter::WeatherAction() { if (auto* GM = GetRFGameMode()) GM->CycleWeather(); }
void AReclaimedFrontierCharacter::SkipTimeAction() { if (auto* GM = GetRFGameMode()) GM->AdvanceHours(4.0f); }
void AReclaimedFrontierCharacter::ToggleDebugHudAction()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        Hud->ToggleDebugOverlay();
    }
}
