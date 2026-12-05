#include "ReclaimedFrontierCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "ReclaimedFrontierGameMode.h"
#include "ReclaimedFrontierHUD.h"
#include "RiverValleyWorld.h"
#include "Sound/SoundWaveProcedural.h"

AReclaimedFrontierCharacter::AReclaimedFrontierCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    GetCapsuleComponent()->InitCapsuleSize(38.0f, 88.0f);

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f));
    FirstPersonCamera->bUsePawnControlRotation = true;

    TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
    TorchLight->SetupAttachment(FirstPersonCamera);
    TorchLight->SetRelativeLocation(FVector(36.0f, 24.0f, -12.0f));
    TorchLight->SetLightColor(FLinearColor(1.0f, 0.56f, 0.18f));
    TorchLight->SetIntensity(3600.0f);
    TorchLight->SetAttenuationRadius(1200.0f);
    TorchLight->SetCastShadows(false);
    TorchLight->SetVisibility(false);

    AmbientAudioComp = CreateDefaultSubobject<UAudioComponent>(TEXT("AmbientAudioComp"));
    AmbientAudioComp->SetupAttachment(GetCapsuleComponent());
    AmbientAudioComp->bAutoActivate = false;
    AmbientAudioComp->bAllowSpatialization = false;
    AmbientAudioComp->SetVolumeMultiplier(0.18f);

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
        TEXT("bp_farm_plot"),
        TEXT("mod_foundation"),
        TEXT("mod_wall"),
        TEXT("mod_doorway"),
        TEXT("mod_roof"),
        TEXT("mod_tarp_roof"),
        TEXT("fac_stone_hearth"),
        TEXT("fac_hide_bed"),
        TEXT("fac_storage_rack")
    };

    QuickCraftOrder = {
        TEXT("rcp_rope"),
        TEXT("rcp_fire_drill"),
        TEXT("rcp_torch"),
        TEXT("rcp_stone_axe"),
        TEXT("rcp_bandage"),
        TEXT("rcp_grass_pack"),
        TEXT("rcp_wood_spear")
    };
}

void AReclaimedFrontierCharacter::BeginPlay()
{
    Super::BeginPlay();

    const float GroundZ = ARiverValleyWorld::GetValleyHeightMeters(0.0f, -200.0f) * 100.0f;
    SetActorLocation(FVector(0.0f, -20000.0f, GroundZ + 110.0f));

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
    }

    InitAmbientAudio();
}

void AReclaimedFrontierCharacter::InitAmbientAudio()
{
    if (IsRunningCommandlet() || FApp::IsUnattended() || !GEngine || !GEngine->UseSound())
    {
        return;
    }

    AmbientWave = NewObject<USoundWaveProcedural>(this);
    if (!AmbientWave) return;

    constexpr int32 SampleRate = 16000;
    constexpr int32 NumSamples = SampleRate / 2; // 0.5 sec gentle wind noise loop
    AmbientWave->SetSampleRate(SampleRate);
    AmbientWave->NumChannels = 1;
    AmbientWave->Duration = INDEFINITELY_LOOPING_DURATION;
    AmbientWave->SoundGroup = SOUNDGROUP_Default;
    AmbientWave->bLooping = true;

    AmbientPcmLoop.SetNumUninitialized(NumSamples * sizeof(int16));
    int16* Out = reinterpret_cast<int16*>(AmbientPcmLoop.GetData());
    float Smooth = 0.0f;
    FRandomStream Rng(4242);
    for (int32 i = 0; i < NumSamples; ++i)
    {
        const float White = Rng.FRandRange(-1.0f, 1.0f);
        Smooth = 0.94f * Smooth + 0.06f * White;
        const float Sample = FMath::Clamp(Smooth * 0.25f, -0.5f, 0.5f);
        Out[i] = static_cast<int16>(Sample * 16000.0f);
    }

    AmbientWave->QueueAudio(AmbientPcmLoop.GetData(), AmbientPcmLoop.Num());
    AmbientAudioComp->SetSound(AmbientWave);
    AmbientAudioComp->SetLowPassFilterEnabled(true);
    AmbientAudioComp->SetLowPassFilterFrequency(18000.0f);
    AmbientAudioComp->Play();
}

void AReclaimedFrontierCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // Track peak falling height for fracture / fall injury checks
    if (GetCharacterMovement() && GetCharacterMovement()->IsFalling())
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

    PromptAccum += DeltaSeconds;
    if (PromptAccum >= 0.1f)
    {
        PromptAccum = 0.0f;
        UpdateAmbientAudioAndContext(0.1f);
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
                if (FallMeters >= 4.0f)
                {
                    GM->SetLastToast(TEXT("高处跌落骨折！按 5 使用木夹板固定"));
                }
            }
        }
    }
}

void AReclaimedFrontierCharacter::UpdateAmbientAudioAndContext(float)
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;

    ReclaimedFrontier::SurvivalSession* Session = GM->GetSession();
    const FVector Loc = GetActorLocation();
    Session->SetPlayerPosition(ARiverValleyWorld::UEToMeters(Loc));
    Session->SetElevationMeters(Loc.Z / 100.0f + 58.0f);

    // Smooth indoor vs outdoor acoustic low-pass filter (P0 sensory polish)
    if (AmbientWave && AmbientAudioComp && AmbientAudioComp->IsPlaying())
    {
        if (AmbientWave->GetAvailableAudioByteCount() < AmbientPcmLoop.Num())
        {
            AmbientWave->QueueAudio(AmbientPcmLoop.GetData(), AmbientPcmLoop.Num());
        }
        const bool bSheltered = Session->IsPlayerInShelter();
        AmbientAudioComp->SetLowPassFilterFrequency(bSheltered ? 650.0f : 18000.0f);
    }

    // Update contextual [E] prompt
    ContextPrompt.Reset();
    ARiverValleyWorld* WorldRef = GM->GetValleyWorld();
    if (!Session->HasClimbedWatchtower() && FVector::Dist2D(Loc, ARiverValleyWorld::GetWatchtowerTopPosCm()) < 550.0f && Loc.Z > ARiverValleyWorld::GetWatchtowerTopPosCm().Z - 250.0f)
    {
        ContextPrompt = TEXT("[E] 登顶瞭望塔眺望测绘（解锁北岸路线 & 结束新手引导 M06）");
        return;
    }
    if (!Session->HasCrossedBridge() && FVector::Dist2D(Loc, ARiverValleyWorld::GetBridgeGapPosCm()) < 900.0f)
    {
        ContextPrompt = TEXT("[E] 搭建木跳板跨越坍塌公路桥");
        return;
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
            ContextPrompt = TEXT("[E] 拾取旧世防水篷布残件 (relic_waterproof_tarp)");
            return;
        }
    }

    if (WorldRef)
    {
        for (const FArchiveBeaconVisual& Arc : WorldRef->GetArchiveBeacons())
        {
            if (FVector::Dist(Loc, Arc.WorldPosCm) < 550.0f)
            {
                ContextPrompt = FString::Printf(TEXT("[E] 查看遗留线索：%s"), *Arc.LocationLabel);
                return;
            }
        }
    }

    for (const auto& Node : Session->GetResourceNodes())
    {
        if (!Node.harvested && FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Node.position)) < 500.0f)
        {
            ContextPrompt = FString::Printf(TEXT("[E] 采集资源：%s (+%d)"), UTF8_TO_TCHAR(Node.itemId.c_str()), Node.yieldCount);
            return;
        }
    }

    for (const auto& Wild : Session->GetWildlife())
    {
        const float MaxRangeCm = Session->GetItemCount("wpn_simple_bow") > 0 ? 4500.0f : 500.0f;
        if (Wild.alive && FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Wild.position)) < MaxRangeCm)
        {
            ContextPrompt = FString::Printf(TEXT("[E] 狩猎：%s (按 C 可蹲伏潜行)"), UTF8_TO_TCHAR(Wild.speciesId.c_str()));
            return;
        }
    }

    if (FMath::Abs(Loc.Y) < 1800.0f && Loc.Z < 100.0f)
    {
        ContextPrompt = TEXT("[E] 饮用浅溪水（警告：生水可能引起感染）");
    }
}

void AReclaimedFrontierCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (!PlayerInputComponent) return;

    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AReclaimedFrontierCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AReclaimedFrontierCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &APawn::AddControllerYawInput);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &APawn::AddControllerPitchInput);

    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &AReclaimedFrontierCharacter::StartJumpAction);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &AReclaimedFrontierCharacter::StartSprint);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &AReclaimedFrontierCharacter::StopSprint);
    PlayerInputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleCrouchAction);
    PlayerInputComponent->BindAction(TEXT("ToggleTorch"), IE_Pressed, this, &AReclaimedFrontierCharacter::ToggleTorchAction);
    PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &AReclaimedFrontierCharacter::InteractAction);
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
    if (Value != 0.0f) AddMovementInput(GetActorForwardVector(), Value);
}

void AReclaimedFrontierCharacter::MoveRight(float Value)
{
    if (Value != 0.0f) AddMovementInput(GetActorRightVector(), Value);
}

void AReclaimedFrontierCharacter::StartJumpAction()
{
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
    if (bIsCrouched) UnCrouch(); else Crouch();
    if (AReclaimedFrontierGameMode* GM = GetRFGameMode(); GM && GM->GetSession())
    {
        GM->GetSession()->SetCrouching(bIsCrouched);
        GM->SetLastToast(bIsCrouched ? TEXT("潜行蹲伏：可安静靠近梅花鹿而不被惊走") : TEXT("恢复站立姿态"));
    }
}

void AReclaimedFrontierCharacter::ToggleTorchAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;
    auto* Session = GM->GetSession();

    const bool bNextLit = !Session->GetAwakener().holdingLitTorch;
    if (bNextLit && Session->GetItemCount("tool_torch") <= 0)
    {
        GM->SetLastToast(TEXT("背包暂无火把，请先按 H 制作火把"));
        return;
    }

    Session->SetHoldingLitTorch(bNextLit);
    TorchLight->SetVisibility(bNextLit);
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

void AReclaimedFrontierCharacter::InteractAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;
    auto* Session = GM->GetSession();
    const FVector Loc = GetActorLocation();

    if (!Session->HasClimbedWatchtower() && FVector::Dist2D(Loc, ARiverValleyWorld::GetWatchtowerTopPosCm()) < 550.0f && Loc.Z > ARiverValleyWorld::GetWatchtowerTopPosCm().Z - 250.0f)
    {
        Session->ClimbWatchtower();
        GM->SyncWorldImmediate();
        GM->SetLastToast(TEXT("登顶林地瞭望塔！整片河谷地图已绘入草图，新手指引圆满完成，去跨过断桥探索北岸吧！"));
        return;
    }
    if (!Session->HasCrossedBridge() && FVector::Dist2D(Loc, ARiverValleyWorld::GetBridgeGapPosCm()) < 900.0f)
    {
        Session->CrossCollapsedBridge();
        GM->SyncWorldImmediate();
        GM->SetLastToast(TEXT("木跳板已架设！坍塌公路桥通道打通，北端尽头有旧世防水篷布！"));
        return;
    }
    if (Session->HasCrossedBridge() && FVector::Dist2D(Loc, ARiverValleyWorld::GetBridgeRelicPosCm()) < 600.0f)
    {
        if (Session->CollectRelic("relic_bridge_tarp").ok)
        {
            GM->SyncWorldImmediate();
            GM->SetLastToast(TEXT("获得旧世残骸：防水篷布残件！现可切换到 [mod_tarp_roof] 建造永久免维修防水屋顶"));
            return;
        }
    }

    if (ARiverValleyWorld* WorldRef = GM->GetValleyWorld())
    {
        for (const FArchiveBeaconVisual& Arc : WorldRef->GetArchiveBeacons())
        {
            if (FVector::Dist(Loc, Arc.WorldPosCm) < 550.0f)
            {
                const std::string ArcIdStr = TCHAR_TO_UTF8(*Arc.Id);
                Session->DiscoverArchive(ArcIdStr);
                FString ArcText = TEXT("档案内容已记录到手记 [J]");
                for (const auto& Def : Session->GetRegistry().archives)
                {
                    if (Def.id == ArcIdStr)
                    {
                        ArcText = UTF8_TO_TCHAR(Def.text.c_str());
                        break;
                    }
                }
                GM->SetLastToast(FString::Printf(TEXT("【%s】%s"), *Arc.LocationLabel, *ArcText));
                return;
            }
        }
    }

    for (const auto& Node : Session->GetResourceNodes())
    {
        if (!Node.harvested && FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Node.position)) < 500.0f)
        {
            const auto Res = Session->GatherWorldNode(Node.id);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? FString::Printf(TEXT("已采集 +%d %s"), Node.yieldCount, UTF8_TO_TCHAR(Node.itemId.c_str())) : UTF8_TO_TCHAR(Res.reason.c_str()));
            return;
        }
    }

    for (const auto& Wild : Session->GetWildlife())
    {
        const float DistM = FVector::Dist2D(Loc, ARiverValleyWorld::MetersToUE(Wild.position)) / 100.0f;
        const std::string Weapon = Session->GetItemCount("wpn_simple_bow") > 0 ? "wpn_simple_bow"
            : (Session->GetItemCount("wpn_wood_spear") > 0 ? "wpn_wood_spear" : "");
        if (Wild.alive && DistM <= 45.0f)
        {
            const auto Res = Session->AttackWildlife(Wild.entityId, Weapon, DistM);
            GM->SyncWorldImmediate();
            GM->SetLastToast(Res.ok ? FString::Printf(TEXT("狩猎命中 %s：%s"), UTF8_TO_TCHAR(Wild.speciesId.c_str()), UTF8_TO_TCHAR(Res.reason.c_str()))
                : FString::Printf(TEXT("狩猎提示：%s"), UTF8_TO_TCHAR(Res.reason.c_str())));
            return;
        }
    }

    if (FMath::Abs(Loc.Y) < 1800.0f && Loc.Z < 100.0f)
    {
        Session->DrinkRawWater();
        GM->SetLastToast(TEXT("饮用了溪水（解渴 +25，但引发轻度感染：按 4 用草药绷带或 6 喝草药热茶清除）"));
        return;
    }

    // Fallback quick forage around South/North forest so player never gets stuck for sticks/stones/vines
    Session->GatherResource("mat_stick", 2, false);
    Session->GatherResource("mat_stone", 2, false);
    Session->GatherResource("mat_vine", 2, false);
    GM->SetLastToast(TEXT("在林地灌木与碎石堆拾取：树枝+2 石块+2 藤蔓+2"));
}

void AReclaimedFrontierCharacter::CycleBlueprintAction()
{
    if (BuildBlueprints.Num() == 0) return;
    BuildIndex = (BuildIndex + 1) % BuildBlueprints.Num();
    if (AReclaimedFrontierGameMode* GM = GetRFGameMode())
    {
        GM->SetLastToast(FString::Printf(TEXT("切换建造蓝图：%s（按 G 放置 / X 原价拆解）"), *BuildBlueprints[BuildIndex]));
    }
}

void AReclaimedFrontierCharacter::PlaceStructureAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;

    const FString& BpId = GetActiveBlueprintId();
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    const FVector PlaceLocCm = GetActorLocation() + Forward * 260.0f;
    const ReclaimedFrontier::WorldPosition PosM = {
        PlaceLocCm.X / 100.0f,
        PlaceLocCm.Y / 100.0f,
        ARiverValleyWorld::GetValleyHeightMeters(PlaceLocCm.X / 100.0f, PlaceLocCm.Y / 100.0f)
    };
    const int GridX = FMath::RoundToInt(PosM.x / 2.0f);
    const int GridY = FMath::RoundToInt(PosM.y / 2.0f);
    const int GridZ = (BpId == TEXT("mod_wall") || BpId == TEXT("mod_doorway")) ? 1 : (BpId == TEXT("mod_roof") || BpId == TEXT("mod_tarp_roof") ? 2 : 0);

    const auto Res = GM->GetSession()->PlaceStructure(TCHAR_TO_UTF8(*BpId), PosM, GridX, GridY, GridZ);
    GM->SyncWorldImmediate();
    GM->SetLastToast(Res.ok
        ? FString::Printf(TEXT("已建造：%s"), *BpId)
        : FString::Printf(TEXT("无法建造 %s：%s"), *BpId, UTF8_TO_TCHAR(Res.reason.c_str())));
}

void AReclaimedFrontierCharacter::DismantleNearestAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;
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
    GM->SyncWorldImmediate();
    GM->SetLastToast(Res.ok ? TEXT("已拆解构筑：100% 材料已无损退还") : UTF8_TO_TCHAR(Res.reason.c_str()));
}

void AReclaimedFrontierCharacter::QuickCraftAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession() || QuickCraftOrder.Num() == 0) return;

    const FString& RecipeId = QuickCraftOrder[CraftIndex];
    const auto Res = GM->GetSession()->CraftRecipe(TCHAR_TO_UTF8(*RecipeId));
    CraftIndex = (CraftIndex + 1) % QuickCraftOrder.Num();

    GM->SetLastToast(Res.ok
        ? FString::Printf(TEXT("随身制作完成：%s（下个循环项：%s）"), *RecipeId, *QuickCraftOrder[CraftIndex])
        : FString::Printf(TEXT("尝试制作 %s：%s（再按 H 切换下一配方或 E 采集）"), *RecipeId, UTF8_TO_TCHAR(Res.reason.c_str())));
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
        Hud->ToggleMapOverlay();
    }
}

void AReclaimedFrontierCharacter::ToggleJournalAction()
{
    if (AReclaimedFrontierHUD* Hud = GetRFHUD())
    {
        Hud->ToggleJournalOverlay();
    }
}

void AReclaimedFrontierCharacter::DropMarkerAction()
{
    AReclaimedFrontierGameMode* GM = GetRFGameMode();
    if (!GM || !GM->GetSession()) return;
    const auto PosM = ARiverValleyWorld::UEToMeters(GetActorLocation());
    GM->GetSession()->AddMapMarker("路标", PosM);
    GM->SetLastToast(FString::Printf(TEXT("已在测绘地图标记坐标 (%.0f, %.0f)"), PosM.x, PosM.y));
}

void AReclaimedFrontierCharacter::QuickConsumeItem(const char* ItemId, const TCHAR* Label)
{
    if (AReclaimedFrontierGameMode* GM = GetRFGameMode(); GM && GM->GetSession())
    {
        const auto Res = GM->GetSession()->ConsumeItem(ItemId);
        GM->SetLastToast(Res.ok ? FString::Printf(TEXT("已使用：%s"), Label) : FString::Printf(TEXT("背包中暂无 %s"), Label));
    }
}

void AReclaimedFrontierCharacter::QuickEatMeat() { QuickConsumeItem("food_cooked_meat", TEXT("烤肉")); }
void AReclaimedFrontierCharacter::QuickEatBerry() { QuickConsumeItem("mat_berry", TEXT("浆果")); }
void AReclaimedFrontierCharacter::QuickDrinkWater() { QuickConsumeItem("food_clean_water", TEXT("洁净饮水")); }
void AReclaimedFrontierCharacter::QuickBandage() { QuickConsumeItem("med_bandage", TEXT("草药绷带")); }
void AReclaimedFrontierCharacter::QuickSplint() { QuickConsumeItem("med_splint", TEXT("木夹板")); }
void AReclaimedFrontierCharacter::QuickStew() { QuickConsumeItem("stew_ginger_meat", TEXT("热姜肉汤")); }

void AReclaimedFrontierCharacter::SaveAction() { RestAndSaveAction(); }
void AReclaimedFrontierCharacter::LoadAction() { if (auto* GM = GetRFGameMode()) GM->LoadCheckpointFromDisk(); }
void AReclaimedFrontierCharacter::WeatherAction() { if (auto* GM = GetRFGameMode()) GM->CycleWeather(); }
void AReclaimedFrontierCharacter::SkipTimeAction() { if (auto* GM = GetRFGameMode()) GM->AdvanceHours(4.0f); }
