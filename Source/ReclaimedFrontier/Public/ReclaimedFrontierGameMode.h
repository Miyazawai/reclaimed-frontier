#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ReclaimedFrontier/DataRegistry.h"
#include "ReclaimedFrontier/SurvivalSession.h"
#include "ReclaimedFrontierGameMode.generated.h"

class ARiverValleyWorld;

USTRUCT()
struct FRFUserSettings
{
    GENERATED_BODY()

    float FovDeg = 90.0f;
    float MouseSensitivity = 1.0f;
    float MasterVolume = 1.0f;
    float SfxVolume = 1.0f;
    float AmbientMusicVolume = 0.85f;
    int32 QualityLevel = 2; // 2: 高画质默认 (Quality-First; 1 为性能 2K60)
    int32 FpsCap = 120;
    int32 ResIndex = 1;
};

UENUM(BlueprintType)
enum class ERFUiMode : uint8
{
    MainMenu,
    Playing,
    Paused,
    ShowcaseCapture,
    Benchmark2K
};

UCLASS()
class RECLAIMEDFRONTIER_API AReclaimedFrontierGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AReclaimedFrontierGameMode();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    ReclaimedFrontier::SurvivalSession* GetSession() { return Session.Get(); }
    const ReclaimedFrontier::SurvivalSession* GetSession() const { return Session.Get(); }
    ARiverValleyWorld* GetValleyWorld() const { return ValleyWorld; }

    ERFUiMode GetUiMode() const { return UiMode; }
    bool IsPlayingMode() const { return UiMode == ERFUiMode::Playing; }

    void StartNewGame(bool bIronman);
    void ContinueFromSave();
    void TogglePauseMenu();
    void ReturnToMainMenu();
    bool HasCheckpointOnDisk() const;
    int32 GetActiveSaveSlot() const { return ActiveSaveSlot; }
    void SetActiveSaveSlot(int32 SlotIdx);
    bool HasSlotSaveOnDisk(int32 SlotIdx) const;
    FString GetSaveSlotSummary(int32 SlotIdx) const;

    bool SaveCheckpointToDisk();
    bool LoadCheckpointFromDisk();
    bool SaveCheckpointToSlot(int32 SlotIdx);
    bool LoadCheckpointFromSlot(int32 SlotIdx);

    FRFUserSettings& GetMutableUserSettings() { return UserSettings; }
    const FRFUserSettings& GetUserSettings() const { return UserSettings; }
    void SaveUserSettingsToDisk();
    void LoadUserSettingsFromDisk();

    bool ConsumeDeathChronicleTrigger(bool& bOutPermadeath, FString& OutCause);
    void CycleWeather();
    void AdvanceHours(float Hours);
    void SyncPawnIfEpochChanged();
    void SyncWorldImmediate();

    const FString& GetLastToast() const { return LastToast; }
    void SetLastToast(const FString& InToast) { LastToast = InToast; }
    float GetLatestTickMs() const { return LatestTickMs; }

private:
    struct FShowcaseShotSpec
    {
        FString FileName;
        FVector CamLocCm;
        FRotator CamRot;
        ReclaimedFrontier::WeatherType Weather;
        float AdvanceSec;
        bool bShowMainMenu;
        bool bShowHUD;
        bool bShowMap;
        bool bShowInventory = false;
    };

    ReclaimedFrontier::DataRegistry Registry;
    TUniquePtr<ReclaimedFrontier::SurvivalSession> Session;

    UPROPERTY()
    TObjectPtr<ARiverValleyWorld> ValleyWorld;

    ERFUiMode UiMode = ERFUiMode::MainMenu;
    float SimAccumulator = 0.0f;
    float LatestTickMs = 0.0f;
    float MenuOrbitTime = 0.0f;
    int LastKnownEpoch = -1;
    int32 ActiveSaveSlot = 1;
    int32 LastKnownDeathCount = 0;
    bool bPendingDeathChronicle = false;
    bool bPendingDeathPermadeath = false;
    FString PendingDeathCause;
    FRFUserSettings UserSettings;
    FString LastToast;

    TArray<FShowcaseShotSpec> ShowcaseShots;
    int32 ShowcaseIndex = 0;
    int32 ShowcaseFramesAtShot = 0;
    bool bShowcaseShotRequested = false;
    bool bShowcaseSetupApplied = false;
    FString ShowcaseOutputDir;

    void InitializeStandardSession(bool bIronman);
    void ApplyInputModeForUiState();
    void InitShowcaseSequence();
    void PopulateShowcaseValley();
    void TickShowcaseSequence();
    void InitBenchmark2K();
    void TickBenchmark2K(float DeltaSeconds);

    struct FBenchWaypoint
    {
        FVector LocCm;
        FRotator Rot;
    };
    TArray<FBenchWaypoint> BenchWaypoints;
    float BenchElapsedSec = 0.0f;
    bool bBenchCapturing = false;
    TArray<float> BenchFrameMs;
    TArray<float> BenchGameThreadMs;
    TArray<float> BenchRenderThreadMs;
    TArray<float> BenchGpuMs;
};
