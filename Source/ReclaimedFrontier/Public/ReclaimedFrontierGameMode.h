#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ReclaimedFrontier/DataRegistry.h"
#include "ReclaimedFrontier/SurvivalSession.h"
#include "ReclaimedFrontierGameMode.generated.h"

class ARiverValleyWorld;

UENUM(BlueprintType)
enum class ERFUiMode : uint8
{
    MainMenu,
    Playing,
    Paused,
    ShowcaseCapture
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

    bool SaveCheckpointToDisk();
    bool LoadCheckpointFromDisk();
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
};
