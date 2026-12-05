#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ReclaimedFrontier/DataRegistry.h"
#include "ReclaimedFrontier/SurvivalSession.h"
#include "ReclaimedFrontierGameMode.generated.h"

class ARiverValleyWorld;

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

    bool SaveCheckpointToDisk();
    bool LoadCheckpointFromDisk();
    void CycleWeather();
    void AdvanceHours(float Hours);
    void SyncWorldImmediate();
    void SyncPawnIfEpochChanged();

    const FString& GetLastToast() const { return LastToast; }
    void SetLastToast(const FString& Msg) { LastToast = Msg; }
    float GetLatestTickMs() const { return LatestTickMs; }

private:
    ReclaimedFrontier::DataRegistry Registry;
    TUniquePtr<ReclaimedFrontier::SurvivalSession> Session;

    UPROPERTY()
    TObjectPtr<ARiverValleyWorld> ValleyWorld;

    float SimAccumulator = 0.0f;
    float LatestTickMs = 0.0f;
    int32 LastKnownEpoch = -1;
    FString LastToast;
};
