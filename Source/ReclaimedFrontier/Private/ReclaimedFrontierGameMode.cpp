#include "ReclaimedFrontierGameMode.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ReclaimedFrontier/CheckpointCodec.h"
#include "ReclaimedFrontierCharacter.h"
#include "ReclaimedFrontierHUD.h"
#include "RHI.h"
#include "RiverValleyWorld.h"
#include "UnrealClient.h"

AReclaimedFrontierGameMode::AReclaimedFrontierGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = AReclaimedFrontierCharacter::StaticClass();
    HUDClass = AReclaimedFrontierHUD::StaticClass();
}

void AReclaimedFrontierGameMode::BeginPlay()
{
    Super::BeginPlay();
    LoadUserSettingsFromDisk();

    const FString DataDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Data"));
    std::string LoadErr;
    if (!ReclaimedFrontier::CheckpointCodec::LoadDataFromDirectory(TCHAR_TO_UTF8(*DataDir), Registry, &LoadErr))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed loading Data dir %s: %s"), *DataDir, UTF8_TO_TCHAR(LoadErr.c_str()));
        LastToast = TEXT("数据加载失败");
        return;
    }

    ValleyWorld = GetWorld()->SpawnActor<ARiverValleyWorld>(ARiverValleyWorld::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);

    const bool bWantShowcase = FParse::Param(FCommandLine::Get(), TEXT("CaptureShowcaseShots"));
    const bool bWantBench2K  = FParse::Param(FCommandLine::Get(), TEXT("Benchmark2K"));
    const bool bAutomated    = IsRunningCommandlet() || FApp::IsUnattended();

    if (bWantShowcase)
    {
        UiMode = ERFUiMode::ShowcaseCapture;
        InitShowcaseSequence();
        return;
    }

    if (bWantBench2K)
    {
        UiMode = ERFUiMode::Benchmark2K;
        InitBenchmark2K();
        return;
    }

    InitializeStandardSession(false);
    UiMode = bAutomated ? ERFUiMode::Playing : ERFUiMode::MainMenu;
    ApplyInputModeForUiState();
}

void AReclaimedFrontierGameMode::InitializeStandardSession(bool bIronman)
{
    Session = MakeUnique<ReclaimedFrontier::SurvivalSession>(Registry);
    Session->WakeFromCryoVault(bIronman);
    LastKnownEpoch = Session->GetStateEpoch();
    LastKnownDeathCount = Session->GetStats().deathCount;
    bPendingDeathChronicle = false;

    Session->AddItem("mat_stick", 8);
    Session->AddItem("mat_stone", 6);
    Session->AddItem("mat_vine", 6);
    Session->AddItem("mat_log", 4);
    Session->AddItem("food_clean_water", 2);

    Session->SpawnWildlife("wild_deer", { 34.0f, -162.0f, 0.0f }, "deer_south_1");
    Session->SpawnWildlife("wild_rabbit", { -20.0f, -172.0f, 0.0f }, "rabbit_south_1");
    Session->SpawnWildlife("wild_wolf", { 65.0f, 210.0f, 0.0f }, "wolf_north_1");

    if (ValleyWorld)
    {
        ValleyWorld->UpdateFromSession(*Session);
    }
    SyncPawnIfEpochChanged();

    LastToast = bIronman
        ? TEXT("铁人模式苏醒：仅限庇护所单次自动覆盖存档。祝你好运，苏醒者！")
        : TEXT("破舱苏醒：南岸森林晨雾正浓，按 H 速制工具 / B 建造预览 / E 交互 / M 测绘");
}

void AReclaimedFrontierGameMode::ApplyInputModeForUiState()
{
    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (!PC) return;

    if (UiMode == ERFUiMode::MainMenu)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Mode);
        PC->bShowMouseCursor = true;
    }
    else if (UiMode == ERFUiMode::Paused)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Mode);
        PC->bShowMouseCursor = true;
    }
    else if (UiMode == ERFUiMode::ShowcaseCapture || UiMode == ERFUiMode::Benchmark2K)
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
    }
    else
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
    }
}

void AReclaimedFrontierGameMode::StartNewGame(bool bIronman)
{
    InitializeStandardSession(bIronman);
    UiMode = ERFUiMode::Playing;
    ApplyInputModeForUiState();
    if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
    {
        PC->SetControlRotation(FRotator(-3.0f, 75.0f, 0.0f));
    }
}

void AReclaimedFrontierGameMode::ContinueFromSave()
{
    if (LoadCheckpointFromDisk())
    {
        UiMode = ERFUiMode::Playing;
        ApplyInputModeForUiState();
    }
}

void AReclaimedFrontierGameMode::TogglePauseMenu()
{
    if (UiMode == ERFUiMode::Playing)
    {
        UiMode = ERFUiMode::Paused;
        ApplyInputModeForUiState();
    }
    else if (UiMode == ERFUiMode::Paused)
    {
        UiMode = ERFUiMode::Playing;
        ApplyInputModeForUiState();
    }
}

void AReclaimedFrontierGameMode::ReturnToMainMenu()
{
    UiMode = ERFUiMode::MainMenu;
    ApplyInputModeForUiState();
}

void AReclaimedFrontierGameMode::SetActiveSaveSlot(int32 SlotIdx)
{
    ActiveSaveSlot = FMath::Clamp(SlotIdx, 1, 3);
}

static FString GetSlotFilePath(int32 SlotIdx)
{
    return FPaths::ProjectSavedDir() / FString::Printf(TEXT("Checkpoints/slot_%d.json"), FMath::Clamp(SlotIdx, 1, 3));
}

bool AReclaimedFrontierGameMode::HasSlotSaveOnDisk(int32 SlotIdx) const
{
    return FPaths::FileExists(GetSlotFilePath(SlotIdx)) || (SlotIdx == 1 && FPaths::FileExists(FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json")));
}

FString AReclaimedFrontierGameMode::GetSaveSlotSummary(int32 SlotIdx) const
{
    const FString Path = FPaths::FileExists(GetSlotFilePath(SlotIdx))
        ? GetSlotFilePath(SlotIdx)
        : ((SlotIdx == 1) ? (FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json")) : FString());
    if (Path.IsEmpty() || !FPaths::FileExists(Path))
    {
        return FString::Printf(TEXT("槽位 %d · 空存档"), SlotIdx);
    }
    const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*Path);
    return FString::Printf(TEXT("槽位 %d · %02d-%02d %02d:%02d"),
        SlotIdx, Stamp.GetMonth(), Stamp.GetDay(), Stamp.GetHour(), Stamp.GetMinute());
}

bool AReclaimedFrontierGameMode::HasCheckpointOnDisk() const
{
    return HasSlotSaveOnDisk(ActiveSaveSlot) || FPaths::FileExists(FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json"));
}

void AReclaimedFrontierGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Session) return;

    if (UiMode == ERFUiMode::ShowcaseCapture)
    {
        TickShowcaseSequence();
        return;
    }

    if (UiMode == ERFUiMode::Benchmark2K)
    {
        TickBenchmark2K(DeltaSeconds);
        return;
    }

    if (UiMode == ERFUiMode::MainMenu)
    {
        MenuOrbitTime += DeltaSeconds;
        if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
        {
            const float AngleRad = MenuOrbitTime * 0.08f;
            const float VaultZ = ARiverValleyWorld::GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
            const FVector CamPos(1350.0f + FMath::Sin(AngleRad) * 420.0f, -18400.0f + FMath::Cos(AngleRad) * 320.0f, VaultZ + 440.0f);
            const FRotator LookRot = (FVector(-120.0f, -20650.0f, VaultZ + 110.0f) - CamPos).Rotation();
            if (APawn* P = PC->GetPawn())
            {
                P->SetActorLocation(CamPos, false, nullptr, ETeleportType::TeleportPhysics);
            }
            PC->SetControlRotation(LookRot);
        }
        return;
    }

    if (UiMode == ERFUiMode::Paused)
    {
        return;
    }

    SimAccumulator += DeltaSeconds;
    constexpr float FixedStepSec = 0.1f;
    if (SimAccumulator >= FixedStepSec)
    {
        const double StartSec = FPlatformTime::Seconds();
        while (SimAccumulator >= FixedStepSec)
        {
            Session->Tick(FixedStepSec);
            SimAccumulator -= FixedStepSec;
        }
        SyncPawnIfEpochChanged();
        if (ValleyWorld)
        {
            ValleyWorld->UpdateFromSession(*Session);
        }
        LatestTickMs = static_cast<float>((FPlatformTime::Seconds() - StartSec) * 1000.0);
    }
}

void AReclaimedFrontierGameMode::PopulateShowcaseValley()
{
    Session = MakeUnique<ReclaimedFrontier::SurvivalSession>(Registry);
    Session->WakeFromCryoVault(false);
    LastKnownEpoch = Session->GetStateEpoch();

    auto GroundPos = [](float Xm, float Ym) -> ReclaimedFrontier::WorldPosition {
        return { Xm, Ym, ARiverValleyWorld::GetValleyHeightMeters(Xm, Ym) };
    };
    auto MustPlace = [&](const std::string& Bp, ReclaimedFrontier::WorldPosition Pos, int GX, int GY, int GZ, const std::string& Id) {
        if (const auto* Def = Registry.FindStructure(Bp))
        {
            for (const auto& Cost : Def->costs)
            {
                const int Have = Session->GetItemCount(Cost.itemId);
                if (Have < Cost.count) Session->AddItem(Cost.itemId, Cost.count - Have);
            }
        }
        const auto R = Session->PlaceStructure(Bp, Pos, GX, GY, GZ, Id);
        if (!R.ok)
        {
            UE_LOG(LogTemp, Warning, TEXT("[RF_SHOWCASE] Place %s failed: %s"), UTF8_TO_TCHAR(Id.c_str()), UTF8_TO_TCHAR(R.reason.c_str()));
        }
    };

    Session->AddItem("mat_stone", 10);
    Session->AddItem("mat_stick", 10);
    Session->AddItem("mat_vine", 10);
    Session->AddItem("mat_raw_meat", 2);
    Session->AddItem("food_clean_water", 3);

    Session->CraftRecipe("rcp_rope");
    Session->CraftRecipe("rcp_fire_drill");
    Session->CraftRecipe("rcp_torch");
    Session->CraftRecipe("rcp_stone_axe");
    Session->CraftRecipe("rcp_cook_meat");
    Session->ConsumeItem("food_clean_water");
    Session->ConsumeItem("food_cooked_meat");

    // South Camp (near Cryo-Vault — shelter off to the flank so foreground campfire sightline stays clean)
    MustPlace("bp_campfire", GroundPos(2.0f, -194.0f), 1, -97, 0, "demo_south_fire");
    Session->RefuelFire("demo_south_fire", 300.0f);
    Session->AddItem("mat_raw_meat", 2);
    Session->PlaceRawMeatOnFire("demo_south_fire");
    MustPlace("bp_lean_to", GroundPos(-4.8f, -199.0f), -2, -99, 0, "demo_south_lean");

    // Climb Watchtower & Cross Collapsed Bridge + Relic Tarp
    Session->ClimbWatchtower();
    Session->CrossCollapsedBridge();
    Session->CollectRelic("relic_bridge_tarp");

    // North Bank Cabin (Mod foundation -> walls -> Relic Tarp roof)
    MustPlace("mod_foundation", GroundPos(24.0f, 182.0f), 12, 91, 0, "north_f1");
    MustPlace("mod_wall",       GroundPos(24.0f, 183.4f), 12, 91, 1, "north_w1");
    MustPlace("mod_window_wall",GroundPos(25.4f, 182.0f), 12, 91, 1, "north_ww");
    MustPlace("mod_doorway",    GroundPos(22.6f, 182.0f), 12, 91, 1, "north_door");
    MustPlace("mod_tarp_roof",  GroundPos(24.0f, 182.0f), 12, 91, 2, "north_tarp");

    // North 4C Crafting & Farming Stations
    Session->AddItem("seed_fiber", 4);
    MustPlace("bp_campfire",      GroundPos(18.0f, 179.0f),  9, 89, 0, "north_fire");
    Session->RefuelFire("north_fire", 300.0f);
    MustPlace("fac_workbench",    GroundPos(20.0f, 184.0f), 10, 92, 0, "north_bench");
    MustPlace("fac_forge",        GroundPos(29.0f, 184.0f), 14, 92, 0, "north_forge");
    MustPlace("fac_smelter",      GroundPos(32.0f, 181.0f), 16, 90, 0, "north_smelter");
    MustPlace("fac_clay_kiln",    GroundPos(29.0f, 177.0f), 14, 88, 0, "north_kiln");
    MustPlace("bp_rain_collector",GroundPos(16.0f, 184.0f),  8, 92, 0, "north_rain");
    MustPlace("bp_farm_plot",     GroundPos(17.0f, 174.0f),  8, 87, 0, "north_farm");
    Session->PlantCrop("north_farm", 0, "crop_fiber");
    Session->PlantCrop("north_farm", 1, "crop_fiber");
    Session->PlantCrop("north_farm", 2, "crop_fiber");

    // Wildlife positioned in scenic camera zones
    Session->SpawnWildlife("wild_deer",   { 10.0f, -184.0f, 0.0f }, "deer_south_hero");
    Session->SpawnWildlife("wild_deer",   { 16.0f, 22.0f, 0.0f },   "deer_creek_hero");
    Session->SpawnWildlife("wild_rabbit", { -4.0f, -191.0f, 0.0f }, "rabbit_south_hero");
    Session->SpawnWildlife("wild_wolf",   { 18.0f, 192.0f, 0.0f },  "wolf_north_hero");

    // Advance 1 full day + ~16% morning light so crops sprout AND raking sunbeams clear the tall canopy into campyards
    const float DayLenSec = FMath::Max(60.0f, Session->GetRegistry().tuning.dayLengthRealMinutes * 60.0f);
    Session->Tick(DayLenSec * 1.16f);
    // Keep showcase Awakener healthy and well-hydrated so scenic shots show clean lighting & UI
    for (int32 k = 0; k < 3; ++k)
    {
        Session->AddItem("food_cooked_meat", 1); Session->ConsumeItem("food_cooked_meat");
        Session->AddItem("food_clean_water", 1); Session->ConsumeItem("food_clean_water");
    }
    Session->SetPlayerPosition({ 4.0f, -193.0f, GroundPos(4.0f, -193.0f).z });
    Session->SpawnWildlife("wild_deer", { -1.2f, -192.5f, 0.0f }, "deer_camp_hero");

    if (ValleyWorld)
    {
        ValleyWorld->UpdateFromSession(*Session);
    }
    LastToast = TEXT("破舱苏醒 · 沿着南岸溪谷生火扎营，逐步向北岸进发");
}

void AReclaimedFrontierGameMode::InitShowcaseSequence()
{
    ShowcaseOutputDir = FPaths::DirectoryExists(TEXT("D:/ReclaimedFrontier"))
        ? TEXT("D:/ReclaimedFrontier/docs/screenshots")
        : (FPaths::ProjectSavedDir() / TEXT("Screenshots"));
    IFileManager::Get().MakeDirectory(*ShowcaseOutputDir, true);
    if (GEngine)
    {
        GEngine->bEnableOnScreenDebugMessages = false;
    }

    PopulateShowcaseValley();

    const float VaultZ = ARiverValleyWorld::GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    const float TowerZ = ARiverValleyWorld::GetValleyHeightMeters(-160.0f, -60.0f) * 100.0f;
    const float NorthZ = ARiverValleyWorld::GetValleyHeightMeters(24.0f, 180.0f) * 100.0f;

    ShowcaseShots = {
        // 0. Main Menu Live 3D Backdrop (Left shadow-drenched conifers for title typography, Cryo-Vault + firelight on right)
        { TEXT("00_main_menu.png"),
          FVector(1020.0f, -18720.0f, VaultZ + 320.0f), FRotator(-7.0f, -131.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 0.0f, true, false, false },

        // 1. Dawn Cryo-Vault Clearing FPS View + Hatchet + Stone Fire Pit + Car + Lush Forest + Minimalist HUD
        { TEXT("01_dawn_cryovault.png"),
          FVector(620.0f, -18950.0f, VaultZ + 148.0f), FRotator(-5.0f, -116.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 0.0f, false, true, false },

        // 2. Flowing Sunlit Creek Water + Mossy Boulders + Lush Shoreline Ferns/Shrubs + Viaduct Bridge
        { TEXT("02_creek_flowing_water.png"),
          FVector(-4100.0f, -1350.0f, 220.0f), FRotator(-11.0f, 24.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 0.0f, false, false, false },

        // 3. Firewatch Watchtower & Vertical Ladder overlooking forested canyon valley & mist
        { TEXT("03_watchtower_panorama.png"),
          FVector(-14350.0f, -7350.0f, TowerZ + 620.0f), FRotator(-2.0f, 142.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Fog, 0.0f, false, false, false },

        // 4. Rainstorm Bridge Plank Crossing & Wet Creek Reflection
        { TEXT("04_rainstorm_bridge_cross.png"),
          FVector(-1650.0f, -1050.0f, 840.0f), FRotator(-11.0f, 65.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Rain, 0.0f, false, false, false },

        // 5. Graphical 20x20 Parchment Cartography Map HUD over sunlit camp
        { TEXT("05_map_and_journal_hud.png"),
          FVector(620.0f, -18950.0f, VaultZ + 165.0f), FRotator(-6.0f, -116.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 0.0f, false, true, true },

        // 6. North Homestead Stone Forge / Bloomery / Clay Kiln / Cedar Rain Barrel / Log Cabin
        { TEXT("06_north_forge_farm.png"),
          FVector(1850.0f, 16900.0f, NorthZ + 245.0f), FRotator(-11.0f, 44.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 120.0f, false, false, false, false },

        // 7. Milestone 1 Visual [Tab] Inventory & Categorized Workbench Modal over South Camp
        { TEXT("07_inventory_crafting_ui.png"),
          FVector(620.0f, -18950.0f, VaultZ + 165.0f), FRotator(-6.0f, -116.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 0.0f, false, true, false, true },

        // 8. Milestone 1 Articulated Deer Grazing & South Campfire Roast Rack
        { TEXT("08_wildlife_roast_action.png"),
          FVector(430.0f, -19050.0f, VaultZ + 115.0f), FRotator(-6.0f, -162.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 2.0f, false, true, false, false },

        // 9. Milestone 2 Wilderness Micro-POI: Crashed Rescue Helicopter & Mossy Woodland Clearing
        { TEXT("09_wilderness_pois.png"),
          FVector(-8720.0f, 13480.0f, ARiverValleyWorld::GetValleyHeightMeters(-95.0f, 140.0f) * 100.0f + 245.0f),
          FRotator(-12.0f, 147.0f, 0.0f),
          ReclaimedFrontier::WeatherType::Clear, 0.0f, false, true, false, false }
    };

    ShowcaseIndex = 0;
    ShowcaseFramesAtShot = 0;
    bShowcaseShotRequested = false;
    bShowcaseSetupApplied = false;
}

void AReclaimedFrontierGameMode::TickShowcaseSequence()
{
    if (ShowcaseIndex >= ShowcaseShots.Num())
    {
        FPlatformMisc::RequestExit(false);
        return;
    }

    const FShowcaseShotSpec& Shot = ShowcaseShots[ShowcaseIndex];
    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    AReclaimedFrontierCharacter* Ch = PC ? Cast<AReclaimedFrontierCharacter>(PC->GetPawn()) : nullptr;
    AReclaimedFrontierHUD* Hud = PC ? Cast<AReclaimedFrontierHUD>(PC->GetHUD()) : nullptr;

    if (!bShowcaseSetupApplied)
    {
        bShowcaseSetupApplied = true;
        if (Shot.AdvanceSec > 0.0f)
        {
            Session->Tick(Shot.AdvanceSec);
        }
        Session->SetWeather(Shot.Weather);
        if (ValleyWorld) ValleyWorld->UpdateFromSession(*Session);

        if (Ch)
        {
            Ch->SetActorLocation(Shot.CamLocCm, false, nullptr, ETeleportType::TeleportPhysics);
            Ch->SetActorHiddenInGame(!Shot.bShowHUD);
            if (ValleyWorld)
            {
                ValleyWorld->UpdateRainAnchor(Shot.CamLocCm, Shot.Weather == ReclaimedFrontier::WeatherType::Rain);
            }
        }
        if (PC)
        {
            PC->SetControlRotation(Shot.CamRot);
        }
        if (Hud)
        {
            Hud->ForceShowcaseState(Shot.bShowMainMenu, Shot.bShowHUD, Shot.bShowMap, Shot.bShowInventory);
        }
    }

    // Re-assert camera lock during warmup frames
    if (PC)
    {
        if (Ch) Ch->SetActorLocation(Shot.CamLocCm, false, nullptr, ETeleportType::TeleportPhysics);
        PC->SetControlRotation(Shot.CamRot);
    }

    ++ShowcaseFramesAtShot;
    const int32 WarmupNeeded = (ShowcaseIndex == 0) ? 45 : 22;

    if (!bShowcaseShotRequested && ShowcaseFramesAtShot >= WarmupNeeded)
    {
        bShowcaseShotRequested = true;
        const FString OutPath = ShowcaseOutputDir / Shot.FileName;
        IFileManager::Get().Delete(*OutPath);
        FScreenshotRequest::RequestScreenshot(OutPath, Shot.bShowMainMenu || Shot.bShowHUD, false);
        UE_LOG(LogTemp, Display, TEXT("[RF_SHOWCASE] Requested screenshot %s"), *OutPath);
    }
    else if (bShowcaseShotRequested && ShowcaseFramesAtShot >= WarmupNeeded + 12)
    {
        ++ShowcaseIndex;
        ShowcaseFramesAtShot = 0;
        bShowcaseShotRequested = false;
        bShowcaseSetupApplied = false;
    }
}

void AReclaimedFrontierGameMode::InitBenchmark2K()
{
    if (GEngine)
    {
        GEngine->bEnableOnScreenDebugMessages = false;
        GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
        GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
    }
    PopulateShowcaseValley();

    const float VaultZ = ARiverValleyWorld::GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    const float TowerZ = ARiverValleyWorld::GetValleyHeightMeters(-160.0f, -60.0f) * 100.0f;
    const float NorthZ = ARiverValleyWorld::GetValleyHeightMeters(24.0f, 180.0f) * 100.0f;

    BenchWaypoints = {
        { FVector(  620.0f, -18950.0f, VaultZ + 175.0f), FRotator( -5.0f, -116.0f, 0.0f) },
        { FVector(-4100.0f,  -1350.0f, 240.0f),          FRotator(-10.0f,   24.0f, 0.0f) },
        { FVector(-14350.0f, -7350.0f, TowerZ + 620.0f), FRotator( -4.0f,  142.0f, 0.0f) },
        { FVector(-1650.0f,  -1050.0f, 840.0f),          FRotator(-11.0f,   65.0f, 0.0f) },
        { FVector( 1850.0f,  16900.0f, NorthZ + 250.0f), FRotator(-11.0f,   44.0f, 0.0f) }
    };

    BenchElapsedSec = 0.0f;
    bBenchCapturing = false;
    BenchFrameMs.Reset();
    BenchGameThreadMs.Reset();
    BenchRenderThreadMs.Reset();
    BenchGpuMs.Reset();
    ApplyInputModeForUiState();
    UE_LOG(LogTemp, Display, TEXT("[RF_BENCH2K] Initialized 3s warmup + 15s native 2K flythrough (Quality=%d)"), UserSettings.QualityLevel);
}

void AReclaimedFrontierGameMode::TickBenchmark2K(float DeltaSeconds)
{
    constexpr float WarmupSec = 3.0f;
    constexpr float RunSec = 15.0f;

    BenchElapsedSec += DeltaSeconds;
    const float FlyT = FMath::Clamp((BenchElapsedSec - WarmupSec) / RunSec, 0.0f, 1.0f);

    if (BenchWaypoints.Num() >= 2)
    {
        const float SegScaled = FlyT * static_cast<float>(BenchWaypoints.Num() - 1);
        const int32 IdxA = FMath::Clamp(FMath::FloorToInt(SegScaled), 0, BenchWaypoints.Num() - 2);
        const int32 IdxB = IdxA + 1;
        const float Alpha = FMath::SmoothStep(0.0f, 1.0f, SegScaled - static_cast<float>(IdxA));
        const FVector Loc = FMath::Lerp(BenchWaypoints[IdxA].LocCm, BenchWaypoints[IdxB].LocCm, Alpha);
        const FRotator Rot = FMath::Lerp(BenchWaypoints[IdxA].Rot, BenchWaypoints[IdxB].Rot, Alpha);

        if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
        {
            if (APawn* P = PC->GetPawn())
            {
                P->SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
            }
            PC->SetControlRotation(Rot);
            if (AReclaimedFrontierHUD* Hud = Cast<AReclaimedFrontierHUD>(PC->GetHUD()))
            {
                Hud->ForceShowcaseState(false, true, false, false, false);
            }
        }
    }

    // Exercise normal fixed-step simulation + dynamic valley updates during the benchmark
    SimAccumulator += DeltaSeconds;
    constexpr float FixedStepSec = 0.1f;
    if (SimAccumulator >= FixedStepSec)
    {
        while (SimAccumulator >= FixedStepSec)
        {
            Session->Tick(FixedStepSec);
            SimAccumulator -= FixedStepSec;
        }
        if (ValleyWorld)
        {
            ValleyWorld->UpdateFromSession(*Session);
        }
    }

    if (BenchElapsedSec >= WarmupSec && BenchElapsedSec < (WarmupSec + RunSec))
    {
        bBenchCapturing = true;
        const float FrameMs = FMath::Max(0.05f, DeltaSeconds * 1000.0f);
        BenchFrameMs.Add(FrameMs);
        BenchGameThreadMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
        BenchRenderThreadMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
        BenchGpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
        return;
    }

    if (BenchElapsedSec >= (WarmupSec + RunSec) && bBenchCapturing)
    {
        bBenchCapturing = false;
        const int32 N = BenchFrameMs.Num();
        if (N > 0)
        {
            double SumMs = 0.0, SumGT = 0.0, SumRT = 0.0, SumGpu = 0.0;
            for (int32 i = 0; i < N; ++i)
            {
                SumMs  += BenchFrameMs[i];
                SumGT  += BenchGameThreadMs[i];
                SumRT  += BenchRenderThreadMs[i];
                SumGpu += BenchGpuMs[i];
            }
            TArray<float> SortedMs = BenchFrameMs;
            SortedMs.Sort();

            const float AvgMs = static_cast<float>(SumMs / N);
            const float MedianMs = SortedMs[N / 2];
            const float P99Ms = SortedMs[FMath::Clamp(FMath::FloorToInt((N - 1) * 0.99f), 0, N - 1)];
            const float MaxMs = SortedMs.Last();
            const float AvgFps = static_cast<float>((N * 1000.0) / FMath::Max(1.0, SumMs));
            const float MedianFps = 1000.0f / FMath::Max(0.05f, MedianMs);
            const float Low1PctFps = 1000.0f / FMath::Max(0.05f, P99Ms);
            const float AvgGt = static_cast<float>(SumGT / N);
            const float AvgRt = static_cast<float>(SumRT / N);
            const float AvgGpu = static_cast<float>(SumGpu / N);

            int32 ResX = 2560, ResY = 1440;
            if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
            {
                const FIntPoint Sz = GEngine->GameViewport->Viewport->GetSizeXY();
                ResX = Sz.X;
                ResY = Sz.Y;
            }

            UE_LOG(LogTemp, Display,
                TEXT("[RF_BENCH2K] Res=%dx%d Frames=%d AvgFPS=%.2f MedianFPS=%.2f Low1%%FPS=%.2f AvgMs=%.2f MedianMs=%.2f P99Ms=%.2f MaxMs=%.2f GT=%.2fms RT=%.2fms GPU=%.2fms"),
                ResX, ResY, N, AvgFps, MedianFps, Low1PctFps, AvgMs, MedianMs, P99Ms, MaxMs, AvgGt, AvgRt, AvgGpu);

            const FString JsonBody = FString::Printf(
                TEXT("{\n  \"resolution\": \"%dx%d\",\n  \"quality_preset\": %d,\n  \"frames\": %d,\n  \"duration_sec\": %.2f,\n  \"avg_fps\": %.2f,\n  \"median_fps\": %.2f,\n  \"low_1pct_fps\": %.2f,\n  \"avg_frame_ms\": %.2f,\n  \"median_frame_ms\": %.2f,\n  \"p99_frame_ms\": %.2f,\n  \"max_frame_ms\": %.2f,\n  \"avg_game_thread_ms\": %.2f,\n  \"avg_render_thread_ms\": %.2f,\n  \"avg_gpu_ms\": %.2f\n}\n"),
                ResX, ResY, UserSettings.QualityLevel, N, SumMs / 1000.0, AvgFps, MedianFps, Low1PctFps, AvgMs, MedianMs, P99Ms, MaxMs, AvgGt, AvgRt, AvgGpu);

            const FString BenchDir = FPaths::DirectoryExists(TEXT("D:/ReclaimedFrontier"))
                ? TEXT("D:/ReclaimedFrontier/Saved/Benchmarks")
                : (FPaths::ProjectSavedDir() / TEXT("Benchmarks"));
            IFileManager::Get().MakeDirectory(*BenchDir, true);
            FFileHelper::SaveStringToFile(JsonBody, *(BenchDir / TEXT("benchmark_2k.json")));
        }
        if (GEngine && FParse::Param(FCommandLine::Get(), TEXT("ProfileGPU")))
        {
            GEngine->Exec(GetWorld(), TEXT("ProfileGPU"));
            return;
        }
        FPlatformMisc::RequestExit(false);
    }
    if (BenchElapsedSec >= (WarmupSec + RunSec + 0.15f))
    {
        FPlatformMisc::RequestExit(false);
    }
}

void AReclaimedFrontierGameMode::SyncPawnIfEpochChanged()
{
    if (!Session) return;
    if (Session->GetStats().deathCount > LastKnownDeathCount)
    {
        LastKnownDeathCount = Session->GetStats().deathCount;
        bPendingDeathChronicle = true;
        bPendingDeathPermadeath = Session->IsPermadeath();
        PendingDeathCause = Session->GetAwakener().afflictions.empty() ? TEXT("高处坠落 / 失血或力竭倒下") : TEXT("寒冷失温 / 伤重昏厥");
    }
    if (Session->GetStateEpoch() == LastKnownEpoch) return;

    LastKnownEpoch = Session->GetStateEpoch();
    if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
    {
        if (AReclaimedFrontierCharacter* Ch = Cast<AReclaimedFrontierCharacter>(PC->GetPawn()))
        {
            Ch->SyncVisualStateToSession();
        }
    }
}

void AReclaimedFrontierGameMode::SyncWorldImmediate()
{
    SyncPawnIfEpochChanged();
    if (Session && ValleyWorld)
    {
        ValleyWorld->UpdateFromSession(*Session);
    }
}

bool AReclaimedFrontierGameMode::SaveCheckpointToDisk()
{
    return SaveCheckpointToSlot(ActiveSaveSlot);
}

bool AReclaimedFrontierGameMode::LoadCheckpointFromDisk()
{
    return LoadCheckpointFromSlot(ActiveSaveSlot);
}

bool AReclaimedFrontierGameMode::SaveCheckpointToSlot(int32 SlotIdx)
{
    if (!Session) return false;
    ActiveSaveSlot = FMath::Clamp(SlotIdx, 1, 3);
    std::string OutJson;
    const ReclaimedFrontier::ActionResult Res = Session->RestAndSaveCheckpoint(&OutJson);
    if (!Res.ok)
    {
        LastToast = TEXT("需要在窝棚/密闭木屋等庇护所内才能休整存档");
        return false;
    }

    const FString SaveStr = UTF8_TO_TCHAR(OutJson.c_str());
    const FString SlotPath = GetSlotFilePath(ActiveSaveSlot);
    const FString LatestPath = FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(SlotPath), true);
    if (!FFileHelper::SaveStringToFile(SaveStr, *SlotPath))
    {
        LastToast = TEXT("写入本地存档槽位失败");
        return false;
    }
    FFileHelper::SaveStringToFile(SaveStr, *LatestPath);
    LastToast = FString::Printf(TEXT("休整完成，已保存至存档槽位 %d"), ActiveSaveSlot);
    return true;
}

bool AReclaimedFrontierGameMode::LoadCheckpointFromSlot(int32 SlotIdx)
{
    if (!Session) return false;
    ActiveSaveSlot = FMath::Clamp(SlotIdx, 1, 3);
    FString SavePath = GetSlotFilePath(ActiveSaveSlot);
    if (!FPaths::FileExists(SavePath) && ActiveSaveSlot == 1)
    {
        SavePath = FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json");
    }
    FString JsonContent;
    if (!FFileHelper::LoadFileToString(JsonContent, *SavePath))
    {
        LastToast = FString::Printf(TEXT("槽位 %d 暂无本地存档"), ActiveSaveSlot);
        return false;
    }

    std::string Err;
    ReclaimedFrontier::SurvivalSession Loaded(Registry);
    if (!ReclaimedFrontier::CheckpointCodec::DeserializeCheckpoint(TCHAR_TO_UTF8(*JsonContent), Registry, Loaded, &Err))
    {
        LastToast = FString::Printf(TEXT("读档校验失败：%s"), UTF8_TO_TCHAR(Err.c_str()));
        return false;
    }

    *Session = MoveTemp(Loaded);
    LastKnownEpoch = -1;
    LastKnownDeathCount = Session->GetStats().deathCount;
    bPendingDeathChronicle = false;
    SyncWorldImmediate();
    LastToast = FString::Printf(TEXT("已从槽位 %d 恢复庇护所检查点"), ActiveSaveSlot);
    return true;
}

bool AReclaimedFrontierGameMode::ConsumeDeathChronicleTrigger(bool& bOutPermadeath, FString& OutCause)
{
    if (!bPendingDeathChronicle) return false;
    bPendingDeathChronicle = false;
    bOutPermadeath = bPendingDeathPermadeath;
    OutCause = PendingDeathCause;
    return true;
}

void AReclaimedFrontierGameMode::SaveUserSettingsToDisk()
{
    const FString Path = FPaths::ProjectSavedDir() / TEXT("Config/rf_settings.cfg");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    const FString Body = FString::Printf(TEXT("%.1f %.2f %.2f %.2f %.2f %d %d %d"),
        UserSettings.FovDeg, UserSettings.MouseSensitivity, UserSettings.MasterVolume,
        UserSettings.SfxVolume, UserSettings.AmbientMusicVolume, UserSettings.QualityLevel,
        UserSettings.FpsCap, UserSettings.ResIndex);
    FFileHelper::SaveStringToFile(Body, *Path);
}

void AReclaimedFrontierGameMode::LoadUserSettingsFromDisk()
{
    const FString Path = FPaths::ProjectSavedDir() / TEXT("Config/rf_settings.cfg");
    FString Body;
    if (!FFileHelper::LoadFileToString(Body, *Path)) return;
    TArray<FString> Parts;
    Body.ParseIntoArrayWS(Parts);
    if (Parts.Num() >= 8)
    {
        UserSettings.FovDeg = FMath::Clamp(FCString::Atof(*Parts[0]), 75.0f, 105.0f);
        UserSettings.MouseSensitivity = FMath::Clamp(FCString::Atof(*Parts[1]), 0.4f, 2.0f);
        UserSettings.MasterVolume = FMath::Clamp(FCString::Atof(*Parts[2]), 0.0f, 1.0f);
        UserSettings.SfxVolume = FMath::Clamp(FCString::Atof(*Parts[3]), 0.0f, 1.0f);
        UserSettings.AmbientMusicVolume = FMath::Clamp(FCString::Atof(*Parts[4]), 0.0f, 1.0f);
        UserSettings.QualityLevel = FMath::Clamp(FCString::Atoi(*Parts[5]), 0, 3);
        UserSettings.FpsCap = FMath::Clamp(FCString::Atoi(*Parts[6]), 30, 120);
        UserSettings.ResIndex = FMath::Clamp(FCString::Atoi(*Parts[7]), 0, 1);
    }
}

void AReclaimedFrontierGameMode::CycleWeather()
{
    if (!Session) return;
    const int32 Next = (static_cast<int32>(Session->GetWeather()) + 1) % 4;
    Session->SetWeather(static_cast<ReclaimedFrontier::WeatherType>(Next));
    SyncWorldImmediate();

    const TCHAR* Names[4] = { TEXT("晴朗"), TEXT("阴雨 (露天1分钟浸湿)"), TEXT("河谷大雾"), TEXT("冷锋寒潮") };
    LastToast = FString::Printf(TEXT("天气切换：%s"), Names[Next]);
}

void AReclaimedFrontierGameMode::AdvanceHours(float Hours)
{
    if (!Session) return;
    Session->Tick(Hours * 120.0f);
    SyncWorldImmediate();
    LastToast = FString::Printf(TEXT("快进 %.1f 河谷时辰"), Hours);
}
