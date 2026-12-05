#include "ReclaimedFrontierGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReclaimedFrontier/CheckpointCodec.h"
#include "ReclaimedFrontierCharacter.h"
#include "ReclaimedFrontierHUD.h"
#include "RiverValleyWorld.h"

AReclaimedFrontierGameMode::AReclaimedFrontierGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = AReclaimedFrontierCharacter::StaticClass();
    HUDClass = AReclaimedFrontierHUD::StaticClass();
}

void AReclaimedFrontierGameMode::BeginPlay()
{
    Super::BeginPlay();

    const FString DataDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Data"));
    std::string LoadErr;
    if (!ReclaimedFrontier::CheckpointCodec::LoadDataFromDirectory(TCHAR_TO_UTF8(*DataDir), Registry, &LoadErr))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed loading Data dir %s: %s"), *DataDir, UTF8_TO_TCHAR(LoadErr.c_str()));
        LastToast = TEXT("数据加载失败");
        return;
    }

    Session = MakeUnique<ReclaimedFrontier::SurvivalSession>(Registry);
    Session->WakeFromCryoVault(false);
    LastKnownEpoch = Session->GetStateEpoch();

    Session->AddItem("mat_stick", 6);
    Session->AddItem("mat_stone", 4);
    Session->AddItem("mat_vine", 4);
    Session->AddItem("food_clean_water", 1);

    Session->SpawnWildlife("wild_deer", { 42.0f, -155.0f, 0.0f }, "deer_south_1");
    Session->SpawnWildlife("wild_rabbit", { -22.0f, -175.0f, 0.0f }, "rabbit_south_1");
    Session->SpawnWildlife("wild_wolf", { 65.0f, 210.0f, 0.0f }, "wolf_north_1");

    ValleyWorld = GetWorld()->SpawnActor<ARiverValleyWorld>(ARiverValleyWorld::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
    if (ValleyWorld)
    {
        ValleyWorld->UpdateFromSession(*Session);
    }

    LastToast = TEXT("破舱苏醒：南岸森林晨雾正浓，按 H 速制工具 / E 交互 / M 测绘");
}

void AReclaimedFrontierGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Session) return;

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

void AReclaimedFrontierGameMode::SyncPawnIfEpochChanged()
{
    if (!Session) return;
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
    if (!Session) return false;
    std::string OutJson;
    const ReclaimedFrontier::ActionResult Res = Session->RestAndSaveCheckpoint(&OutJson);
    if (!Res.ok)
    {
        LastToast = TEXT("需要在窝棚/密闭木屋等庇护所内才能休整存档");
        return false;
    }

    const FString SavePath = FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(SavePath), true);
    if (!FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(OutJson.c_str()), *SavePath))
    {
        LastToast = TEXT("写入本地存档文件失败，请检查磁盘权限");
        return false;
    }
    LastToast = TEXT("休整完成，已保存至庇护所检查点 (latest.json)");
    return true;
}

bool AReclaimedFrontierGameMode::LoadCheckpointFromDisk()
{
    if (!Session) return false;
    const FString SavePath = FPaths::ProjectSavedDir() / TEXT("Checkpoints/latest.json");
    FString JsonContent;
    if (!FFileHelper::LoadFileToString(JsonContent, *SavePath))
    {
        LastToast = TEXT("未找到本地庇护所存档");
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
    LastKnownEpoch = -1; // Force SyncWorldImmediate -> SyncPawnIfEpochChanged
    SyncWorldImmediate();
    LastToast = TEXT("已恢复至上次庇护所休整存档");
    return true;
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
