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

    HeldArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldArrowMesh"));
    HeldArrowMesh->SetupAttachment(FirstPersonCamera);
    HeldArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeldArrowMesh->SetCastShadow(false);
    HeldArrowMesh->SetVisibility(false);

    BreathVaporMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BreathVaporMesh"));
    BreathVaporMesh->SetupAttachment(FirstPersonCamera);
    BreathVaporMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BreathVaporMesh->SetCastShadow(false);
    BreathVaporMesh->SetVisibility(false);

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

    DayAmbienceComp = CreateDefaultSubobject<UAudioComponent>(TEXT("DayAmbienceComp"));
    DayAmbienceComp->SetupAttachment(GetCapsuleComponent());
    DayAmbienceComp->bAutoActivate = false;
    DayAmbienceComp->bAllowSpatialization = false;
    DayAmbienceComp->SetVolumeMultiplier(0.0f);

    NightAmbienceComp = CreateDefaultSubobject<UAudioComponent>(TEXT("NightAmbienceComp"));
    NightAmbienceComp->SetupAttachment(GetCapsuleComponent());
    NightAmbienceComp->bAutoActivate = false;
    NightAmbienceComp->bAllowSpatialization = false;
    NightAmbienceComp->SetVolumeMultiplier(0.0f);

    MusicAudioComp = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicAudioComp"));
    MusicAudioComp->SetupAttachment(GetCapsuleComponent());
    MusicAudioComp->bAutoActivate = false;
    MusicAudioComp->bAllowSpatialization = false;
    MusicAudioComp->SetVolumeMultiplier(0.0f);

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

    if (UMaterialInterface* SmokeMat = SafeLoadCharAsset<UMaterialInterface>(TEXT("/Game/Assets/Materials/M_CampSmoke.M_CampSmoke")))
    {
        if (BreathVaporMesh && PlaneAsset)
        {
            BreathVaporMesh->SetStaticMesh(PlaneAsset);
            BreathVaporMesh->SetMaterial(0, SmokeMat);
            BreathVaporMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
        }
    }

    SfxWind        = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_ForestWind.SFX_ForestWind"));
    SfxRain        = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_RainLoop.SFX_RainLoop"));
    SfxFootDirt    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_FootstepDirt.SFX_FootstepDirt"));
    SfxFootWater   = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_FootstepWater.SFX_FootstepWater"));
    SfxFootWood    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_FootstepWood.SFX_FootstepWood"));
    SfxFootRock    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_FootstepRock.SFX_FootstepRock"));
    SfxChop        = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_AxeChop.SFX_AxeChop"));
    SfxBuildSnap   = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_BuildSnap.SFX_BuildSnap"));
    SfxPaperRustle = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_PaperRustle.SFX_PaperRustle"));
    SfxBowShoot    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_BowShoot.SFX_BowShoot"));
    SfxWolfHowl    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_WolfHowl.SFX_WolfHowl"));
    SfxDayBirds    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_DayBirdsLoop.SFX_DayBirdsLoop"));
    SfxNightCrickets = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_NightCricketsLoop.SFX_NightCricketsLoop"));
    SfxRadioStatic = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/SFX_RadioStatic.SFX_RadioStatic"));
    MusMainMenu    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/MUS_MainMenu_Strings.MUS_MainMenu_Strings"));
    MusWatchtower  = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/MUS_Watchtower_Swell.MUS_Watchtower_Swell"));
    MusStormNight  = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/MUS_StormNight_Pulse.MUS_StormNight_Pulse"));
    MusDuskCamp    = SafeLoadCharAsset<USoundBase>(TEXT("/Game/Assets/Audio/MUS_DuskCamp_Guitar.MUS_DuskCamp_Guitar"));

    if (CanPlayCharAudio())
    {
        auto InitAmb = [](UAudioComponent* Comp, USoundBase* Snd, float Vol) {
            if (Comp && Snd)
            {
                Comp->SetSound(Snd);
                Comp->SetLowPassFilterEnabled(true);
                Comp->SetLowPassFilterFrequency(18000.0f);
                Comp->SetVolumeMultiplier(Vol);
                Comp->Play();
            }
        };
        InitAmb(WindAudioComp, SfxWind, 0.22f);
        InitAmb(RainAudioComp, SfxRain, 0.01f);
        InitAmb(DayAmbienceComp, SfxDayBirds, 0.18f);
        InitAmb(NightAmbienceComp, SfxNightCrickets, 0.01f);
        if (MusicAudioComp && MusMainMenu)
        {
            MusicAudioComp->SetSound(MusMainMenu);
            MusicAudioComp->SetVolumeMultiplier(0.20f);
            MusicAudioComp->Play();
            ActiveMusicCue = MusMainMenu;
        }
    }
}

void AReclaimedFrontierCharacter::PlayFoley2D(USoundBase* Sound, float Volume)
{
    if (Sound && CanPlayCharAudio())
    {
        float SfxMult = 1.0f;
        if (const AReclaimedFrontierGameMode* GM = GetRFGameMode())
        {
            SfxMult = GM->GetUserSettings().MasterVolume * GM->GetUserSettings().SfxVolume;
        }
        UGameplayStatics::PlaySound2D(this, Sound, Volume * SfxMult);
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

void AReclaimedFrontierCharacter::ApplyHitStop(float RealSec)
{
    if (UWorld* W = GetWorld())
    {
        UGameplayStatics::SetGlobalTimeDilation(W, 0.16f);
        HitStopRemainingRealSec = FMath::Max(HitStopRemainingRealSec, RealSec);
    }
}

void AReclaimedFrontierCharacter::EquipWeaponMode(EEquippedWeapon NewMode)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && GM->GetSession())
    {
        auto* Session = GM->GetSession();
        if (NewMode == EEquippedWeapon::Bow && Session->GetItemCount("wpn_simple_bow") <= 0)
        {
            GM->SetLastToast(TEXT("背包暂无简易猎弓（打开 [Tab] 在木工台或背包制作）"));
            return;
        }
        if (NewMode == EEquippedWeapon::Spear && Session->GetItemCount("wpn_wood_spear") <= 0)
        {
            GM->SetLastToast(TEXT("背包暂无长木矛（打开 [Tab] 制作）"));
            return;
        }
        if (NewMode == EEquippedWeapon::Torch)
        {
            if (!Session->GetAwakener().holdingLitTorch)
            {
                ToggleTorchAction();
            }
            EquippedWeapon = EEquippedWeapon::Torch;
            return;
        }
        if (Session->GetAwakener().holdingLitTorch && NewMode != EEquippedWeapon::Torch)
        {
            Session->SetHoldingLitTorch(false);
            if (TorchLight) TorchLight->SetVisibility(false);
        }
    }
    EquippedWeapon = NewMode;
    bBuildPreviewActive = false;
    bIsAimingBow = false;
    bIsBlockingMelee = false;
    BowDrawFrac = 0.0f;
    UpdateHeldGearVisual(0.0f);
}

void AReclaimedFrontierCharacter::ToggleBuildModeForWheel()
{
    CycleBlueprintAction();
}

void AReclaimedFrontierCharacter::UseConsumableFromHud(const char* ItemId, const TCHAR* Label, int32 SlotIdx)
{
    QuickConsumeItem(ItemId, Label, SlotIdx);
}

void AReclaimedFrontierCharacter::TriggerFirstPersonAction(const FString& ActionTag)
{
    if (ActionTag == TEXT("Eat")) { ActiveFpAnim = EFirstPersonAnim::Eat; FpAnimDuration = 0.72f; }
    else if (ActionTag == TEXT("Drink")) { ActiveFpAnim = EFirstPersonAnim::DrinkCanteen; FpAnimDuration = 0.85f; }
    else if (ActionTag == TEXT("Bandage")) { ActiveFpAnim = EFirstPersonAnim::WrapBandage; FpAnimDuration = 0.90f; }
    else if (ActionTag == TEXT("Fire")) { ActiveFpAnim = EFirstPersonAnim::RubFire; FpAnimDuration = 0.85f; }
    else { ActiveFpAnim = EFirstPersonAnim::MeleeHeavy; FpAnimDuration = 0.42f; }
    FpAnimTimer = FpAnimDuration;
}

void AReclaimedFrontierCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // 1A Hit-stop restore in real time (unaffected by dilation)
    if (HitStopRemainingRealSec > 0.0f)
    {
        const float RealDt = FApp::GetDeltaTime();
        HitStopRemainingRealSec -= FMath::Max(0.008f, RealDt);
        if (HitStopRemainingRealSec <= 0.0f)
        {
            HitStopRemainingRealSec = 0.0f;
            if (UWorld* W = GetWorld()) UGameplayStatics::SetGlobalTimeDilation(W, 1.0f);
        }
    }

    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    const bool bPlaying = GM && GM->IsPlayingMode();
    auto* Session = GM ? GM->GetSession() : nullptr;

    if (bPlaying && GetCharacterMovement() && !bIsClimbingLadder && GetCharacterMovement()->IsFalling())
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

        // 1C Creek wading resistance, splash rings & deep-water feedback
        const bool bInCreekWater = (FMath::Abs(CurLoc.Y - 1200.0f * FMath::Sin((CurLoc.X / 100.0f) * 0.015f)) < 2200.0f)
            && (CurLoc.Z < 75.0f) && !bIsClimbingLadder;
        if (UCharacterMovementComponent* Move = GetCharacterMovement())
        {
            if (bInCreekWater)
            {
                Move->MaxWalkSpeed = 285.0f;
            }
        }
        if (bInCreekWater && StepDist > 0.8f)
        {
            SplashAccum += StepDist;
            if (SplashAccum >= 95.0f && GM->GetValleyWorld())
            {
                SplashAccum = 0.0f;
                GM->GetValleyWorld()->SpawnSplashEffect(CurLoc);
            }
        }

        // 1C Continuous vertical ladder climb boundary check
        if (bIsClimbingLadder)
        {
            const float CurZ = CurLoc.Z;
            if (CurZ >= LadderMaxZ - 12.0f)
            {
                ExitLadderClimb(true);
            }
            else if (CurZ <= LadderMinZ + 4.0f && GetInputAxisValue(TEXT("MoveForward")) < -0.1f)
            {
                ExitLadderClimb(false);
            }
        }
        else if (GetCharacterMovement() && !GetCharacterMovement()->IsFalling() && StepDist > 0.5f)
        {
            StrideAccum += StepDist;
            WalkBobPhase += StepDist * 0.032f;
            if (StrideAccum >= 115.0f)
            {
                StrideAccum = 0.0f;
                // 5A Four-surface dynamic footstep selection (Water / Wood / Rock / Dirt)
                USoundBase* StepSfx = SfxFootDirt.Get();
                if (bInCreekWater)
                {
                    StepSfx = SfxFootWater.Get();
                }
                else
                {
                    const bool bOnWoodBridgeOrTower = (FVector::Dist2D(CurLoc, ARiverValleyWorld::GetWatchtowerTopPosCm()) < 360.0f && CurLoc.Z > 1500.0f)
                        || (FMath::Abs(CurLoc.X) < 350.0f && CurLoc.Y > 1200.0f && CurLoc.Y < 4700.0f && CurLoc.Z > 320.0f);
                    const bool bOnRockOrConcrete = (FMath::Abs(CurLoc.X) < 420.0f && CurLoc.Y > -4500.0f && CurLoc.Y < 18500.0f && CurLoc.Z > 260.0f)
                        || (FVector::Dist2D(CurLoc, FVector(0.0f, -20600.0f, 0.0f)) < 520.0f);
                    if (bOnWoodBridgeOrTower && SfxFootWood) StepSfx = SfxFootWood.Get();
                    else if (bOnRockOrConcrete && SfxFootRock) StepSfx = SfxFootRock.Get();
                }
                PlayFoley2D(StepSfx, 0.46f);
            }
        }

        // 2A Bow draw tension & heavy melee charge timer
        if (bPrimaryHeld)
        {
            PrimaryHoldSec += DeltaSeconds;
        }
        if (EquippedWeapon == EEquippedWeapon::Bow && bIsAimingBow && Session)
        {
            BowDrawFrac = FMath::Clamp(BowDrawFrac + DeltaSeconds * 1.45f, 0.0f, 1.0f);
            Session->ConsumeStamina(DeltaSeconds * 4.0f);
            if (Session->GetAwakener().vitals.stamina <= 2.0f)
            {
                bIsAimingBow = false;
                BowDrawFrac = 0.0f;
            }
        }
        else
        {
            BowDrawFrac = FMath::FInterpTo(BowDrawFrac, 0.0f, DeltaSeconds, 12.0f);
        }
    }

    if (SwingTimer > 0.0f)
    {
        SwingTimer = FMath::Max(0.0f, SwingTimer - DeltaSeconds * 3.8f);
    }
    if (FpAnimTimer > 0.0f)
    {
        FpAnimTimer = FMath::Max(0.0f, FpAnimTimer - DeltaSeconds);
        if (FpAnimTimer <= 0.0f) ActiveFpAnim = EFirstPersonAnim::None;
    }

    BreathTime += DeltaSeconds;
    SwayYaw   = FMath::FInterpTo(SwayYaw,   0.0f, DeltaSeconds, 9.0f);
    SwayPitch = FMath::FInterpTo(SwayPitch, 0.0f, DeltaSeconds, 9.0f);
    CameraKickPitch = FMath::FInterpTo(CameraKickPitch, 0.0f, DeltaSeconds, 11.0f);
    CameraKickRoll  = FMath::FInterpTo(CameraKickRoll,  0.0f, DeltaSeconds, 11.0f);

    const float BaseFov = GM ? GM->GetUserSettings().FovDeg : 90.0f;
    const float TargetFov = (bIsAimingBow && BowDrawFrac > 0.05f) ? FMath::Lerp(BaseFov, BaseFov - 20.0f, BowDrawFrac) : BaseFov;
    CurrentFov = FMath::FInterpTo(CurrentFov, TargetFov, DeltaSeconds, 10.0f);

    const float TargetCrouchZ = bIsCrouched ? -32.0f : 0.0f;
    CrouchEyeOffset = FMath::FInterpTo(CrouchEyeOffset, TargetCrouchZ, DeltaSeconds, 10.0f);
    if (FirstPersonCamera)
    {
        FirstPersonCamera->SetFieldOfView(CurrentFov);
        FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f + CrouchEyeOffset));
        const float AimSwayP = bIsAimingBow ? FMath::Sin(BreathTime * 2.1f) * 0.45f : 0.0f;
        const float AimSwayY = bIsAimingBow ? FMath::Cos(BreathTime * 1.4f) * 0.35f : 0.0f;
        FirstPersonCamera->SetRelativeRotation(FRotator(CameraKickPitch + AimSwayP, AimSwayY, CameraKickRoll));
    }

    // 3A Cold breath vapor puff when ambient < 8C
    if (BreathVaporMesh)
    {
        const bool bColdBreath = bPlaying && Session && (Session->GetAmbientTempC() < 8.0f);
        if (bColdBreath)
        {
            ColdBreathCycle = FMath::Fmod(ColdBreathCycle + DeltaSeconds * 0.32f, 1.0f);
            const bool bShowExhale = ColdBreathCycle < 0.42f;
            BreathVaporMesh->SetVisibility(bShowExhale);
            if (bShowExhale)
            {
                const float P = ColdBreathCycle / 0.42f;
                BreathVaporMesh->SetRelativeLocation(FVector(42.0f + P * 46.0f, 0.0f, -12.0f + P * 14.0f));
                BreathVaporMesh->SetRelativeScale3D(FVector(FMath::Lerp(0.06f, 0.28f, P)));
            }
        }
        else
        {
            BreathVaporMesh->SetVisibility(false);
        }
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
        if (HeldArrowMesh) HeldArrowMesh->SetVisibility(false);
        return;
    }

    const auto* Session = GM->GetSession();
    ARiverValleyWorld* WorldRef = GM->GetValleyWorld();
    const bool bTorch = Session->GetAwakener().holdingLitTorch;
    const float BreathY = FMath::Sin(BreathTime * 1.6f) * 0.35f;
    const float BreathZ = FMath::Cos(BreathTime * 3.2f) * 0.25f;
    const float BobY = FMath::Sin(WalkBobPhase) * 1.4f + BreathY + SwayYaw * 0.65f;
    const float BobZ = FMath::Abs(FMath::Cos(WalkBobPhase)) * 1.1f + BreathZ - SwayPitch * 0.55f;
    const float SwingAngle = FMath::Sin(SwingTimer * PI) * 48.0f;

    HeldGearMesh->SetVisibility(true);
    HeldGearMesh->EmptyOverrideMaterials();
    if (HeldArrowMesh) HeldArrowMesh->SetVisibility(false);

    // 1B First-person consumable/utility animation override
    if (ActiveFpAnim != EFirstPersonAnim::None && FpAnimTimer > 0.0f)
    {
        const float Alpha = 1.0f - (FpAnimTimer / FMath::Max(0.1f, FpAnimDuration));
        const float Wave = FMath::Sin(Alpha * PI);
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
        if (ActiveFpAnim == EFirstPersonAnim::DrinkCanteen)
        {
            UStaticMesh* CanteenM = WorldRef && WorldRef->GetWaterCanteenMesh() ? WorldRef->GetWaterCanteenMesh() : CubeAsset.Get();
            HeldGearMesh->SetStaticMesh(CanteenM);
            HeldGearMesh->SetRelativeLocation(FVector(26.0f - Wave * 8.0f, 14.0f - Wave * 12.0f, -16.0f + Wave * 12.0f));
            HeldGearMesh->SetRelativeRotation(FRotator(-Wave * 55.0f, 0.0f, Wave * 22.0f));
            HeldGearMesh->SetRelativeScale3D(WorldRef && WorldRef->GetWaterCanteenMesh() ? FVector(1.0f) : FVector(0.12f));
            return;
        }
        if (ActiveFpAnim == EFirstPersonAnim::Eat)
        {
            UStaticMesh* MeatM = WorldRef && WorldRef->GetRoastMeatMesh() ? WorldRef->GetRoastMeatMesh() : CubeAsset.Get();
            HeldGearMesh->SetStaticMesh(MeatM);
            HeldGearMesh->SetRelativeLocation(FVector(24.0f - Wave * 6.0f, 12.0f - Wave * 10.0f, -15.0f + Wave * 10.0f + FMath::Sin(Alpha * PI * 4.0f) * 1.5f));
            HeldGearMesh->SetRelativeRotation(FRotator(15.0f, 30.0f, 0.0f));
            HeldGearMesh->SetRelativeScale3D(WorldRef && WorldRef->GetRoastMeatMesh() ? FVector(0.8f) : FVector(0.10f));
            return;
        }
        if (ActiveFpAnim == EFirstPersonAnim::WrapBandage)
        {
            UStaticMesh* BandM = WorldRef && WorldRef->GetBandageRollMesh() ? WorldRef->GetBandageRollMesh() : CubeAsset.Get();
            HeldGearMesh->SetStaticMesh(BandM);
            HeldGearMesh->SetRelativeLocation(FVector(28.0f, FMath::Sin(Alpha * PI * 3.0f) * 14.0f, -16.0f));
            HeldGearMesh->SetRelativeRotation(FRotator(0.0f, Alpha * 360.0f, 20.0f));
            HeldGearMesh->SetRelativeScale3D(WorldRef && WorldRef->GetBandageRollMesh() ? FVector(1.1f) : FVector(0.10f));
            return;
        }
    }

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
    else if (EquippedWeapon == EEquippedWeapon::Bow && WorldRef && WorldRef->GetWeaponBowMesh())
    {
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
        HeldGearMesh->SetStaticMesh(WorldRef->GetWeaponBowMesh());
        const FVector RestLoc(34.0f, -14.0f + BobY * 0.6f, -14.0f + BobZ * 0.6f);
        const FVector AimLoc(30.0f, 4.0f, -4.0f);
        HeldGearMesh->SetRelativeLocation(FMath::Lerp(RestLoc, AimLoc, BowDrawFrac > 0.01f ? 1.0f : (bIsAimingBow ? 1.0f : 0.0f)));
        HeldGearMesh->SetRelativeRotation(FRotator(BowDrawFrac * 6.0f + SwayPitch, BowDrawFrac > 0.01f ? -8.0f : -28.0f + SwayYaw, -18.0f));
        HeldGearMesh->SetRelativeScale3D(FVector(0.90f));
        if (HeldArrowMesh && WorldRef->GetWeaponArrowMesh() && (bIsAimingBow || BowDrawFrac > 0.02f))
        {
            HeldArrowMesh->SetStaticMesh(WorldRef->GetWeaponArrowMesh());
            HeldArrowMesh->SetRelativeLocation(FVector(34.0f - BowDrawFrac * 18.0f, 4.0f, -4.0f));
            HeldArrowMesh->SetRelativeRotation(FRotator(0.0f, -2.0f, 0.0f));
            HeldArrowMesh->SetRelativeScale3D(FVector(0.95f));
            HeldArrowMesh->SetVisibility(true);
        }
    }
    else if (EquippedWeapon == EEquippedWeapon::Spear && WorldRef && WorldRef->GetWeaponSpearMesh())
    {
        if (HeldFlameMesh) HeldFlameMesh->SetVisibility(false);
        HeldGearMesh->SetStaticMesh(WorldRef->GetWeaponSpearMesh());
        const float GuardRoll = bIsBlockingMelee ? 68.0f : 0.0f;
        const float GuardZ = bIsBlockingMelee ? 6.0f : 0.0f;
        HeldGearMesh->SetRelativeLocation(FVector(36.0f + SwingTimer * 24.0f, 18.0f + BobY - (bIsBlockingMelee ? 14.0f : 0.0f), -28.0f + BobZ + GuardZ));
        HeldGearMesh->SetRelativeRotation(FRotator(-62.0f + SwingAngle * 0.6f + SwayPitch, -10.0f + SwayYaw, GuardRoll));
        HeldGearMesh->SetRelativeScale3D(FVector(0.85f));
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
        const float BlockRot = bIsBlockingMelee ? 65.0f : 0.0f;
        HeldGearMesh->SetRelativeLocation(FVector(35.0f, 21.0f + BobY - (bIsBlockingMelee ? 12.0f : 0.0f), -21.0f + BobZ + (bIsBlockingMelee ? 7.0f : 0.0f)));
        if (SurvivalTool == HatchetAsset)
        {
            HeldGearMesh->SetRelativeRotation(FRotator(26.0f - SwingAngle + SwayPitch, -78.0f + SwayYaw + BlockRot, -12.0f + (bIsBlockingMelee ? 35.0f : 0.0f)));
            HeldGearMesh->SetRelativeScale3D(FVector(0.95f));
        }
        else
        {
            HeldGearMesh->SetRelativeRotation(FRotator(12.0f - SwingAngle + SwayPitch, -82.0f + SwayYaw + BlockRot, -14.0f));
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

FVector AReclaimedFrontierCharacter::ComputeBuildSnappedPosCm(
    const FString& BpId, int32& OutGridX, int32& OutGridY, int32& OutGridZ, float& OutYawDeg) const
{
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    FVector PlaceLocCm = GetActorLocation() + Forward * 290.0f;
    OutYawDeg = BuildYawDeg;

    const bool bModular = BpId.StartsWith(TEXT("mod_"));
    const bool bWall = (BpId == TEXT("mod_wall") || BpId == TEXT("mod_window_wall") || BpId == TEXT("mod_doorway") || BpId == TEXT("mod_half_wall_rail") || BpId == TEXT("mod_pillar_beam"));
    const bool bRoof = (BpId == TEXT("mod_roof") || BpId == TEXT("mod_tarp_roof") || BpId == TEXT("mod_gable_roof"));
    OutGridZ = bWall ? 1 : (bRoof ? 2 : 0);

    // 3C Magnetic snapping to existing foundation/wall grid corners when placing modular structures
    if (bModular)
    {
        if (AReclaimedFrontierGameMode* GM = GetRFGameMode(); GM && GM->GetSession())
        {
            float BestDist = 260.0f;
            const ReclaimedFrontier::PlacedStructure* BestAnchor = nullptr;
            for (const auto& S : GM->GetSession()->GetStructures())
            {
                if (S.structureId == "mod_foundation" || S.structureId == "mod_stone_foundation")
                {
                    const float D = FVector::Dist2D(PlaceLocCm, ARiverValleyWorld::MetersToUE(S.position));
                    if (D < BestDist)
                    {
                        BestDist = D;
                        BestAnchor = &S;
                    }
                }
            }
            if (BestAnchor)
            {
                const FVector AnchorCm = ARiverValleyWorld::MetersToUE(BestAnchor->position);
                if (BpId == TEXT("mod_foundation") || BpId == TEXT("mod_stone_foundation"))
                {
                    const FVector Delta = PlaceLocCm - AnchorCm;
                    if (FMath::Abs(Delta.X) >= FMath::Abs(Delta.Y))
                        PlaceLocCm = AnchorCm + FVector(Delta.X >= 0 ? 400.0f : -400.0f, 0.0f, 0.0f);
                    else
                        PlaceLocCm = AnchorCm + FVector(0.0f, Delta.Y >= 0 ? 400.0f : -400.0f, 0.0f);
                }
                else if (bWall)
                {
                    const FVector Delta = PlaceLocCm - AnchorCm;
                    if (FMath::Abs(Delta.X) >= FMath::Abs(Delta.Y))
                    {
                        PlaceLocCm = AnchorCm + FVector(Delta.X >= 0 ? 200.0f : -200.0f, 0.0f, 0.0f);
                        OutYawDeg = 90.0f;
                    }
                    else
                    {
                        PlaceLocCm = AnchorCm + FVector(0.0f, Delta.Y >= 0 ? 200.0f : -200.0f, 0.0f);
                        OutYawDeg = 0.0f;
                    }
                }
                else if (bRoof)
                {
                    PlaceLocCm = AnchorCm;
                }
            }
        }
    }

    OutGridX = FMath::RoundToInt(static_cast<float>(PlaceLocCm.X / 100.0) / 2.0f);
    OutGridY = FMath::RoundToInt(static_cast<float>(PlaceLocCm.Y / 100.0) / 2.0f);
    const float SnappedXm = bModular ? static_cast<float>(PlaceLocCm.X / 100.0) : (OutGridX * 2.0f);
    const float SnappedYm = bModular ? static_cast<float>(PlaceLocCm.Y / 100.0) : (OutGridY * 2.0f);
    const float GroundZ = ARiverValleyWorld::GetValleyHeightMeters(SnappedXm, SnappedYm) * 100.0f;
    return FVector(SnappedXm * 100.0f, SnappedYm * 100.0f, GroundZ);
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
    int32 GX = 0, GY = 0, GZ = 0;
    float EffectiveYaw = BuildYawDeg;
    const FVector GroundPos = ComputeBuildSnappedPosCm(BpId, GX, GY, GZ, EffectiveYaw);

    FVector PreviewScale;
    float ZOff = 0.0f;
    UStaticMesh* PreviewMesh = GM->GetValleyWorld()->GetPreviewMeshForBlueprint(BpId, PreviewScale, ZOff);
    BuildGhostMesh->SetStaticMesh(PreviewMesh ? PreviewMesh : CubeAsset.Get());
    BuildGhostMesh->SetWorldLocation(GroundPos + FVector(0.0f, 0.0f, ZOff));
    BuildGhostMesh->SetWorldRotation(FRotator(0.0f, EffectiveYaw, 0.0f));
    BuildGhostMesh->SetWorldScale3D(PreviewScale);
    BuildGhostMesh->SetVisibility(true);

    if (BuildGhostMID)
    {
        const bool bValid = bGhostConstructionMode || IsBlueprintAffordable(BpId);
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

    if (Session->HasClimbedWatchtower() && !Session->IsWatchtowerSignalRestored() &&
        FVector::Dist(Loc, ARiverValleyWorld::GetRadioConsolePosCm()) < 340.0f)
    {
        Out.Kind = EInteractKind::WatchtowerRadio;
        Out.PromptText = TEXT("[E] 启动瞭望塔 VHF 应急电台 · 恢复停电前最后通讯信号");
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
        int32 ArrowIdx = INDEX_NONE;
        if (WorldRef->FindNearestStuckArrow(Loc, 340.0f, ArrowIdx))
        {
            Out.Kind = EInteractKind::StuckArrow;
            Out.ExtraIndex = ArrowIdx;
            Out.PromptText = TEXT("[E] 拔取回收骨箭 (+1)");
            return Out;
        }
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

        if (Str.underConstruction)
        {
            Out.Kind = EInteractKind::GhostStructure;
            Out.TargetId = UTF8_TO_TCHAR(Str.placedId.c_str());
            Out.PromptText = FString::Printf(TEXT("[E] 填入建材质料 (%d / %d)"), Str.buildStepsCompleted, Str.buildStepsTotal);
            return Out;
        }
        if (Str.structureId == "bp_campfire" && Str.fuelRemainingSec > 0.0f)
        {
            Out.Kind = EInteractKind::CampfireCook;
            Out.TargetId = UTF8_TO_TCHAR(Str.placedId.c_str());
            bool bAnyCooked = false;
            int32 Occ = 0;
            for (const auto& C : Str.cookSlots) { if (C.occupied) { ++Occ; if (C.cooked) bAnyCooked = true; } }
            Out.PromptText = bAnyCooked ? TEXT("[E] 取下烤好的烤肉")
                : ((Occ < 2 && Session->GetItemCount("mat_raw_meat") > 0) ? TEXT("[E] 把生肉架上篝火慢烤") : TEXT("[E] 查看篝火烤架"));
            return Out;
        }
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
            if (Node.maxHits > 1)
            {
                Out.PromptText = FString::Printf(TEXT("[左键 / E] 挥斧砍伐/开采%s (%d/%d 击)"),
                    *GetDisplayItemName(UTF8_TO_TCHAR(Node.itemId.c_str())),
                    Node.hitsRemaining, Node.maxHits);
            }
            else
            {
                Out.PromptText = FString::Printf(TEXT("[E] 采集%s (+%d)"), *GetDisplayItemName(UTF8_TO_TCHAR(Node.itemId.c_str())), Node.yieldCount);
            }
            return Out;
        }
    }

    for (const auto& Wild : Session->GetWildlife())
    {
        const float DistM = FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Wild.position)) / 100.0f;
        if (!Wild.alive && !Wild.skinned && DistM <= 4.0f)
        {
            Out.Kind = EInteractKind::WildlifeCarcass;
            Out.TargetId = UTF8_TO_TCHAR(Wild.entityId.c_str());
            Out.PromptText = FString::Printf(TEXT("[E] 剥皮取肉 (%s)"), *GetDisplayWildlifeName(UTF8_TO_TCHAR(Wild.speciesId.c_str())));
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
    const bool bNightNow = Session->IsNight();
    const float AmbScale = GM->GetUserSettings().MasterVolume * GM->GetUserSettings().AmbientMusicVolume;

    if (WindAudioComp)
    {
        WindAudioComp->SetLowPassFilterFrequency(LpfFreq);
        WindAudioComp->SetVolumeMultiplier((bRaining ? 0.42f : 0.22f) * AmbScale);
    }
    if (RainAudioComp)
    {
        RainAudioComp->SetLowPassFilterFrequency(LpfFreq);
        RainAudioComp->SetVolumeMultiplier((bRaining ? (bSheltered ? 0.28f : 0.60f) : 0.0f) * AmbScale);
    }
    if (DayAmbienceComp)
    {
        DayAmbienceComp->SetLowPassFilterFrequency(LpfFreq);
        DayAmbienceComp->SetVolumeMultiplier(((!bNightNow && !bRaining) ? 0.24f : 0.04f) * AmbScale);
    }
    if (NightAmbienceComp)
    {
        NightAmbienceComp->SetLowPassFilterFrequency(LpfFreq);
        NightAmbienceComp->SetVolumeMultiplier((bNightNow ? 0.28f : 0.01f) * AmbScale);
    }

    // 5B Minimalist adaptive music director
    if (MusicAudioComp && CanPlayCharAudio())
    {
        USoundBase* DesiredCue = nullptr;
        if (GM->GetUiMode() == ERFUiMode::MainMenu) DesiredCue = MusMainMenu.Get();
        else if (Session->IsWatchtowerSignalRestored() || Loc.Z > 1800.0f) DesiredCue = MusWatchtower.Get();
        else if (bRaining && bNightNow) DesiredCue = MusStormNight.Get();
        else if (bNightNow) DesiredCue = MusDuskCamp.Get();

        if (DesiredCue && DesiredCue != ActiveMusicCue)
        {
            ActiveMusicCue = DesiredCue;
            MusicAudioComp->SetSound(DesiredCue);
            MusicAudioComp->Play();
        }
        MusicAudioComp->SetVolumeMultiplier((DesiredCue ? 0.16f : 0.0f) * AmbScale);
    }

    if (GM->GetValleyWorld())
    {
        GM->GetValleyWorld()->UpdateRainAnchor(Loc, bRaining);
    }

    // 4C Wolf Night-Raid & predator lunge threat
    const bool bRaidNow = Session->HasPendingAttractionRaid();
    if (bRaidNow && !bWasRaidActive)
    {
        PlayFoley2D(SfxWolfHowl, 0.85f);
        GM->SetLastToast(TEXT("⚠ 狼群循血腥与肉味夜袭营地！举起火把 [F] 驱离或持武器迎战"));
    }
    bWasRaidActive = bRaidNow;

    if (WolfAttackCooldownSec > 0.0f) WolfAttackCooldownSec -= 0.1f;
    if (GM->IsPlayingMode() && WolfAttackCooldownSec <= 0.0f)
    {
        for (const auto& W : Session->GetWildlife())
        {
            if (W.alive && !W.fleeing && W.speciesId == "wild_wolf")
            {
                const float DistM = FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(W.position)) / 100.0f;
                if (DistM < 2.6f)
                {
                    WolfAttackCooldownSec = 6.0f;
                    Session->ApplyWildlifeAttack(W.entityId, bIsBlockingMelee);
                    PlayFoley2D(SfxChop, 0.72f);
                    CameraKickPitch = bIsBlockingMelee ? -1.2f : -4.2f;
                    GM->SyncPawnIfEpochChanged();
                    GM->SetLastToast(bIsBlockingMelee ? TEXT("成功格挡灰狼扑咬！") : TEXT("遭灰狼扑咬负伤！（按 4 绷带止血 / 右键格挡 / F 举火把）"));
                    break;
                }
            }
        }
    }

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
    PlayerInputComponent->BindAction(TEXT("PrimaryAction"), IE_Pressed, this, &AReclaimedFrontierCharacter::PrimaryActionPressed);
    PlayerInputComponent->BindAction(TEXT("PrimaryAction"), IE_Released, this, &AReclaimedFrontierCharacter::PrimaryActionReleased);
    PlayerInputComponent->BindAction(TEXT("SecondaryAction"), IE_Pressed, this, &AReclaimedFrontierCharacter::SecondaryActionPressed);
    PlayerInputComponent->BindAction(TEXT("SecondaryAction"), IE_Released, this, &AReclaimedFrontierCharacter::SecondaryActionReleased);
    PlayerInputComponent->BindAction(TEXT("TogglePause"), IE_Pressed, this, &AReclaimedFrontierCharacter::TogglePauseAction);
    PlayerInputComponent->BindAction(TEXT("ToggleInventory"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleInventoryAction);
    PlayerInputComponent->BindAction(TEXT("QuickWheel"), IE_Pressed, this, &AReclaimedFrontierCharacter::QuickWheelPressed);
    PlayerInputComponent->BindAction(TEXT("QuickWheel"), IE_Released, this, &AReclaimedFrontierCharacter::QuickWheelReleased);
    PlayerInputComponent->BindAction(TEXT("RotateBuildLeft"), IE_Pressed, this, &AReclaimedFrontierCharacter::RotateBuildLeftAction);
    PlayerInputComponent->BindAction(TEXT("RotateBuildRight"), IE_Pressed, this, &AReclaimedFrontierCharacter::RotateBuildRightAction);
    PlayerInputComponent->BindAction(TEXT("ToggleGhostBuild"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleGhostBuildAction);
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
    if (bIsClimbingLadder)
    {
        if (FMath::Abs(Value) > 0.05f)
        {
            const float Dz = Value * 220.0f * GetWorld()->GetDeltaSeconds();
            FVector L = GetActorLocation();
            L.Z = FMath::Clamp(L.Z + Dz, LadderMinZ, LadderMaxZ);
            SetActorLocation(L);
            LadderRungAccumCm += FMath::Abs(Dz);
            WalkBobPhase += FMath::Abs(Dz) * 0.14f;
            if (LadderRungAccumCm >= 34.0f)
            {
                LadderRungAccumCm = 0.0f;
                PlayFoley2D(SfxBuildSnap, 0.55f);
            }
        }
        return;
    }
    if (Value != 0.0f) AddMovementInput(GetActorForwardVector(), Value);
}

void AReclaimedFrontierCharacter::MoveRight(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if ((GM && !GM->IsPlayingMode()) || bIsClimbingLadder) return;
    if (Value != 0.0f) AddMovementInput(GetActorRightVector(), Value);
}

void AReclaimedFrontierCharacter::TurnInput(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    if (AReclaimedFrontierHUD* Hud = GetRFHUD(); Hud && Hud->ShouldBlockLookInput()) return;
    const float Sens = GM ? GM->GetUserSettings().MouseSensitivity : 1.0f;
    AddControllerYawInput(Value * Sens);
    SwayYaw = FMath::Clamp(SwayYaw - Value * 2.2f * Sens, -6.5f, 6.5f);
}

void AReclaimedFrontierCharacter::LookUpInput(float Value)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    if (AReclaimedFrontierHUD* Hud = GetRFHUD(); Hud && Hud->ShouldBlockLookInput()) return;
    const float Sens = GM ? GM->GetUserSettings().MouseSensitivity : 1.0f;
    AddControllerPitchInput(Value * Sens);
    SwayPitch = FMath::Clamp(SwayPitch + Value * 1.8f * Sens, -5.0f, 5.0f);
}

void AReclaimedFrontierCharacter::StartJumpAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (GM && !GM->IsPlayingMode()) return;
    if (bIsClimbingLadder)
    {
        ExitLadderClimb(GetActorLocation().Z > 0.5f * (LadderMinZ + LadderMaxZ));
        return;
    }
    Jump();
}

void AReclaimedFrontierCharacter::ExitLadderClimb(bool bAtTop)
{
    bIsClimbingLadder = false;
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->SetMovementMode(MOVE_Walking);
    }
    if (bAtTop)
    {
        const FVector TowerTopPos = ARiverValleyWorld::GetWatchtowerTopPosCm();
        SetActorLocation(FVector(-15860.0f, -6000.0f, TowerTopPos.Z + 48.0f), false, nullptr, ETeleportType::TeleportPhysics);
        if (AController* PC = GetController()) PC->SetControlRotation(FRotator(-6.0f, 22.0f, 0.0f));
        if (auto* GM = GetRFGameMode()) GM->SetLastToast(TEXT("稳步攀上西岭瞭望塔平台！按 E 眺望测绘全谷"));
    }
    else
    {
        const float GroundZ = ARiverValleyWorld::GetValleyHeightMeters(-156.8f, -60.0f) * 100.0f;
        SetActorLocation(FVector(-15660.0f, -6000.0f, GroundZ + 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
        if (auto* GM = GetRFGameMode()) GM->SetLastToast(TEXT("沿木梯稳步下到地面"));
    }
    PlayFoley2D(SfxBuildSnap, 0.65f);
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

void AReclaimedFrontierCharacter::FireBowArrow()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession() || !GM->GetValleyWorld()) return;
    auto* Session = GM->GetSession();
    if (Session->GetItemCount("ammo_bone_arrow") <= 0)
    {
        GM->SetLastToast(TEXT("箭袋已空（按 Tab 在背包/工作台制造骨箭）"));
        return;
    }
    // Consume 1 arrow cleanly (AttackWildlife would also consume when pre-targeted; physics arrow hits deduct on impact or here? Wait: deduct here so miss still costs arrow!)
    // Actually AttackWildlife deducts 1 ammo_bone_arrow ONLY on wildlife hit, so if we deduct 1 here we would double-charge! Instead check if wildlife hit deducts OR let SpawnArrowProjectile call Hit?
    // Even cleaner: spawn projectile; if it hits ground/tree, player can retrieve +1! On fire, show crisp recoil & sound:
    const FVector CamLoc = FirstPersonCamera ? FirstPersonCamera->GetComponentLocation() : GetActorLocation();
    const FVector AimDir = FirstPersonCamera ? FirstPersonCamera->GetForwardVector() : GetActorForwardVector();
    GM->GetValleyWorld()->SpawnArrowProjectile(CamLoc + AimDir * 25.0f, AimDir + FVector(0, 0, 0.03f), FMath::Max(0.35f, BowDrawFrac));
    PlayFoley2D(SfxBowShoot, 0.78f);
    CameraKickPitch = -2.4f;
    BowDrawFrac = 0.0f;
}

void AReclaimedFrontierCharacter::PerformMeleeStrike(bool bHeavy)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;
    auto* Session = GM->GetSession();
    Session->ConsumeStamina(bHeavy ? 22.0f : 11.0f);
    SwingTimer = 1.0f;
    CameraKickPitch = bHeavy ? -3.0f : -1.4f;
    CameraKickRoll  = bHeavy ? 2.2f : 1.0f;

    const FInteractCandidate Cand = FindNearestInteractable();
    if (Cand.Kind == EInteractKind::ResourceNode)
    {
        InteractAction();
        return;
    }
    const FVector Loc = GetActorLocation();
    const std::string WeaponId = (EquippedWeapon == EEquippedWeapon::Spear && Session->GetItemCount("wpn_wood_spear") > 0)
        ? "wpn_wood_spear" : "";
    for (const auto& Wild : Session->GetWildlife())
    {
        if (!Wild.alive) continue;
        const float DistM = FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Wild.position)) / 100.0f;
        if (DistM <= 4.5f)
        {
            const auto Res = Session->AttackWildlife(Wild.entityId, WeaponId, DistM, true);
            if (GM->GetValleyWorld()) GM->GetValleyWorld()->SpawnBloodHitEffect(ARiverValleyWorld::MetersToUE(Wild.position) + FVector(0, 0, 60.0f));
            ApplyHitStop(0.042f);
            PlayFoley2D(SfxChop, 0.80f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? TEXT("近战命中猎物！") : UTF8_TO_TCHAR(Res.reason.c_str()));
            return;
        }
    }
    PlayFoley2D(SfxChop, 0.40f);
}

void AReclaimedFrontierCharacter::PrimaryActionPressed()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode()) return;
    if (AReclaimedFrontierHUD* Hud = GetRFHUD(); Hud && Hud->ShouldBlockLookInput()) return;

    bPrimaryHeld = true;
    PrimaryHoldSec = 0.0f;
    if (bBuildPreviewActive)
    {
        PlaceStructureAction();
        return;
    }
    if (EquippedWeapon == EEquippedWeapon::Bow)
    {
        if (bIsAimingBow)
        {
            FireBowArrow();
        }
        else
        {
            bIsAimingBow = true;
        }
        return;
    }
    PerformMeleeStrike(false);
}

void AReclaimedFrontierCharacter::PrimaryActionReleased()
{
    if (bPrimaryHeld && EquippedWeapon == EEquippedWeapon::Bow && !bBuildPreviewActive && !bIsAimingBow && BowDrawFrac > 0.15f)
    {
        FireBowArrow();
    }
    else if (bPrimaryHeld && PrimaryHoldSec >= 0.38f && EquippedWeapon != EEquippedWeapon::Bow && !bBuildPreviewActive)
    {
        PerformMeleeStrike(true);
    }
    bPrimaryHeld = false;
    PrimaryHoldSec = 0.0f;
}

void AReclaimedFrontierCharacter::SecondaryActionPressed()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->IsPlayingMode()) return;
    if (bBuildPreviewActive)
    {
        bBuildPreviewActive = false;
        if (BuildGhostMesh) BuildGhostMesh->SetVisibility(false);
        GM->SetLastToast(TEXT("已收起建造预览（按 B 重新开启）"));
        return;
    }
    if (EquippedWeapon == EEquippedWeapon::Bow)
    {
        bIsAimingBow = true;
    }
    else
    {
        bIsBlockingMelee = true;
    }
}

void AReclaimedFrontierCharacter::SecondaryActionReleased()
{
    bIsAimingBow = false;
    bIsBlockingMelee = false;
}

void AReclaimedFrontierCharacter::ToggleInventoryAction()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        PlayFoley2D(SfxPaperRustle, 0.65f);
        Hud->ToggleInventoryOverlay();
    }
}

void AReclaimedFrontierCharacter::QuickWheelPressed()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        Hud->SetQuickWheelOpen(true);
    }
}

void AReclaimedFrontierCharacter::QuickWheelReleased()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        Hud->SetQuickWheelOpen(false);
    }
}

void AReclaimedFrontierCharacter::RotateBuildLeftAction()
{
    if (bBuildPreviewActive) BuildYawDeg = FMath::Fmod(BuildYawDeg - 15.0f + 360.0f, 360.0f);
}

void AReclaimedFrontierCharacter::RotateBuildRightAction()
{
    if (bBuildPreviewActive) BuildYawDeg = FMath::Fmod(BuildYawDeg + 15.0f, 360.0f);
}

void AReclaimedFrontierCharacter::ToggleGhostBuildAction()
{
    if (!bBuildPreviewActive) return;
    bGhostConstructionMode = !bGhostConstructionMode;
    if (auto* GM = GetRFGameMode())
    {
        GM->SetLastToast(bGhostConstructionMode
            ? TEXT("已切换：写实分步建造模式（先放置幽灵蓝图，近身按 E 逐根填料）")
            : TEXT("已切换：快速整件建造模式"));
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
            if (bIsClimbingLadder)
            {
                ExitLadderClimb(false);
                return;
            }
            const FVector TowerTopPos = ARiverValleyWorld::GetWatchtowerTopPosCm();
            LadderMinZ = ARiverValleyWorld::GetValleyHeightMeters(-157.55f, -60.0f) * 100.0f + 85.0f;
            LadderMaxZ = TowerTopPos.Z + 48.0f;
            bIsClimbingLadder = true;
            if (UCharacterMovementComponent* Move = GetCharacterMovement())
            {
                Move->StopMovementImmediately();
                Move->SetMovementMode(MOVE_Flying);
            }
            const float StartZ = (Cand.TargetId == TEXT("UP")) ? (LadderMinZ + 12.0f) : (LadderMaxZ - 18.0f);
            SetActorLocation(FVector(-15725.0f, -6000.0f, StartZ), false, nullptr, ETeleportType::TeleportPhysics);
            if (AController* PC = GetController()) PC->SetControlRotation(FRotator(8.0f, 180.0f, 0.0f));
            GM->SetLastToast(TEXT("抓住木梯横档！W 向上攀爬 / S 向下攀爬 / Space 脱离"));
            PlayFoley2D(SfxBuildSnap, 0.65f);
            return;
        }

        case EInteractKind::GhostStructure:
        {
            const std::string StId = TCHAR_TO_UTF8(*Cand.TargetId);
            const auto Res = Session->ContributeStructureMaterial(StId);
            if (Res.ok) PlayFoley2D(SfxBuildSnap, 0.72f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(UTF8_TO_TCHAR(Res.reason.c_str()));
            return;
        }

        case EInteractKind::CampfireCook:
        {
            const std::string FireId = TCHAR_TO_UTF8(*Cand.TargetId);
            if (Session->TakeMeatFromFire(FireId).ok)
            {
                PlayFoley2D(SfxBuildSnap, 0.65f);
                TriggerFirstPersonAction(TEXT("Eat"));
                GM->SyncWorldImmediate();
                GM->SetLastToast(TEXT("从烤肉架收集了烤熟的肉（按 1 食用）"));
            }
            else if (Session->PlaceRawMeatOnFire(FireId).ok)
            {
                PlayFoley2D(SfxBuildSnap, 0.55f);
                GM->SyncWorldImmediate();
                GM->SetLastToast(TEXT("已将生肉串上篝火烤肉架（约 18 秒烤熟，留意焦糊）"));
            }
            else
            {
                GM->SetLastToast(TEXT("烤肉架慢烤中（需生肉放入，按 E 取肉）"));
            }
            return;
        }

        case EInteractKind::StuckArrow:
        {
            if (GM->GetValleyWorld())
            {
                GM->GetValleyWorld()->CollectStuckArrow(Cand.ExtraIndex);
                Session->AddItem("ammo_bone_arrow", 1);
                PlayFoley2D(SfxBuildSnap, 0.55f);
                GM->SetLastToast(TEXT("已回收骨箭 +1"));
            }
            return;
        }

        case EInteractKind::WildlifeCarcass:
        {
            const auto Res = Session->SkinWildlifeCarcass(TCHAR_TO_UTF8(*Cand.TargetId));
            if (Res.ok) PlayFoley2D(SfxChop, 0.72f);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? TEXT("剥皮拆分完成！已收获生肉、兽皮与兽骨") : UTF8_TO_TCHAR(Res.reason.c_str()));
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
            int32 ZoneNum = 1;
            for (const auto& Def : Session->GetRegistry().archives)
            {
                if (Def.id == ArcIdStr)
                {
                    ArcText = UTF8_TO_TCHAR(Def.text.c_str());
                    ZoneNum = Def.zone;
                    break;
                }
            }
            if (AReclaimedFrontierHUD* Hud = GetRFHUD())
            {
                Hud->OpenArchiveInspectModal(
                    FString::Printf(TEXT("旧世档案 · 第 %d 区 · %s"), ZoneNum, *Cand.ExtraLabel),
                    ArcText);
            }
            GM->SetLastToast(FString::Printf(TEXT("【%s】%s"), *Cand.ExtraLabel, *ArcText));
            return;
        }

        case EInteractKind::WatchtowerRadio:
        {
            const auto Res = Session->RestoreWatchtowerSignal();
            PlayFoley2D(SfxRadioStatic, 0.85f);
            GM->SyncWorldImmediate();
            if (Res.ok)
            {
                if (AReclaimedFrontierHUD* Hud = GetRFHUD())
                {
                    Hud->OpenArchiveInspectModal(
                        TEXT("VHF 应急通讯记录 · 大停电前最后信标 [F05_RADIO_SIGNAL]"),
                        TEXT("……滋滋……这里是大停电第零日 04:17 北岸森林中继站……\n"
                             "休眠舱 14 号深层封存序列已进入自主苏醒倒计时。所有区域电网已离线，但高山谷底尚存洁净溪水与铁矿脉。\n"
                             "若有人听到这段循环信号：跨越北方坍塌公路桥，那里仍有先遣哨所与锻炉……祝你们重建人间之火。"));
                }
                GM->SetLastToast(TEXT("瞭望塔 VHF 应急信号已恢复发射！（解锁里程碑 F05_RADIO_SIGNAL）"));
            }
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
            const std::string NodeId = TCHAR_TO_UTF8(*Cand.TargetId);
            bool bWood = true;
            FVector NodePos = GetActorLocation() + GetActorForwardVector() * 180.0f;
            int32 PreHits = 1;
            for (const auto& N : Session->GetResourceNodes())
            {
                if (N.id == NodeId)
                {
                    bWood = (N.itemId == "mat_log" || N.itemId == "mat_stick");
                    NodePos = ARiverValleyWorld::MetersToUE(N.position);
                    PreHits = N.hitsRemaining;
                    break;
                }
            }
            if (PreHits > 1)
            {
                const auto Res = Session->HitWorldNode(NodeId, 1, true);
                bool bFelled = false;
                int32 Rem = 0;
                for (const auto& N : Session->GetResourceNodes())
                {
                    if (N.id == NodeId) { bFelled = N.harvested; Rem = N.hitsRemaining; break; }
                }
                if (GM->GetValleyWorld()) GM->GetValleyWorld()->TriggerNodeHitEffect(Cand.TargetId, NodePos, bWood, bFelled);
                ApplyHitStop(0.045f);
                CameraKickPitch = -2.2f;
                PlayFoley2D(SfxChop, 0.85f);
                GM->SyncWorldImmediate();
                GM->SetLastToast(bFelled
                    ? (bWood ? TEXT("树木轰然倒下！原木与树枝已收入行囊") : TEXT("矿脉崩裂！矿石已收入行囊"))
                    : FString::Printf(TEXT("重击命中！还需 %d 击 (%s)"), Rem, UTF8_TO_TCHAR(Res.reason.c_str())));
            }
            else
            {
                const auto Res = Session->GatherWorldNode(NodeId);
                if (Res.ok) PlayFoley2D(SfxChop, 0.72f);
                GM->SyncWorldImmediate();
                GM->SetLastToast(Res.ok ? TEXT("采集资源成功") : UTF8_TO_TCHAR(Res.reason.c_str()));
            }
            return;
        }

        case EInteractKind::Wildlife:
        {
            const bool bHasBow = Session->GetItemCount("wpn_simple_bow") > 0 && Session->GetItemCount("ammo_bone_arrow") > 0;
            const std::string Weapon = bHasBow ? "wpn_simple_bow"
                : (Session->GetItemCount("wpn_wood_spear") > 0 ? "wpn_wood_spear" : "");
            PlayFoley2D(bHasBow ? SfxBowShoot.Get() : SfxChop.Get(), 0.75f);
            const auto Res = Session->AttackWildlife(TCHAR_TO_UTF8(*Cand.TargetId), Weapon, Cand.DistM, true);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? TEXT("狩猎命中！（倒地后近身按 E 剥皮，受伤逃窜可追踪血迹）") : UTF8_TO_TCHAR(Res.reason.c_str()));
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
    int32 GridX = 0, GridY = 0, GridZ = 0;
    float EffectiveYaw = BuildYawDeg;
    const FVector GroundPosCm = ComputeBuildSnappedPosCm(BpId, GridX, GridY, GridZ, EffectiveYaw);
    const ReclaimedFrontier::WorldPosition PosM = {
        static_cast<float>(GroundPosCm.X / 100.0),
        static_cast<float>(GroundPosCm.Y / 100.0),
        static_cast<float>(GroundPosCm.Z / 100.0)
    };

    const auto Res = GM->GetSession()->PlaceStructure(TCHAR_TO_UTF8(*BpId), PosM, GridX, GridY, GridZ, "", EffectiveYaw, bGhostConstructionMode);
    if (Res.ok) PlayFoley2D(SfxBuildSnap, 0.78f);
    GM->SyncWorldImmediate();
    const FString BpDisplay = GetDisplayBlueprintName(BpId);
    GM->SetLastToast(Res.ok
        ? (bGhostConstructionMode ? FString::Printf(TEXT("已放置线框蓝图：%s（近身按 E 填入木材石料）"), *BpDisplay) : FString::Printf(TEXT("已建造：%s"), *BpDisplay))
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
    if (bBuildPreviewActive)
    {
        RotateBuildRightAction();
        if (AReclaimedFrontierGameMode* GM = GetRFGameMode())
        {
            GM->SetLastToast(FString::Printf(TEXT("蓝图朝向已旋转至 %.0f°"), BuildYawDeg));
        }
        return;
    }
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
        if (Res.ok)
        {
            if (SlotIdx == 2) TriggerFirstPersonAction(TEXT("Drink"));
            else if (SlotIdx == 3 || SlotIdx == 4) TriggerFirstPersonAction(TEXT("Bandage"));
            else TriggerFirstPersonAction(TEXT("Eat"));
            PlayFoley2D(SfxPaperRustle, 0.45f);
        }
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
