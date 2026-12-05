#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ReclaimedFrontierCharacter.generated.h"

class UCameraComponent;
class UPointLightComponent;
class UAudioComponent;
class USoundWaveProcedural;
class AReclaimedFrontierGameMode;
class AReclaimedFrontierHUD;

UCLASS()
class RECLAIMEDFRONTIER_API AReclaimedFrontierCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AReclaimedFrontierCharacter();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void Landed(const FHitResult& Hit) override;

    void SyncVisualStateToSession();

    const FString& GetContextPrompt() const { return ContextPrompt; }
    const FString& GetActiveBlueprintId() const { return BuildBlueprints.IsValidIndex(BuildIndex) ? BuildBlueprints[BuildIndex] : FallbackBp; }
    int32 GetActiveBlueprintIndex() const { return BuildIndex; }

private:
    enum class EInteractKind : uint8
    {
        None = 0,
        Watchtower,
        BridgeGap,
        BridgeRelic,
        Archive,
        FarmPlot,
        PassiveStation,
        Doorway,
        ResourceNode,
        Wildlife,
        CreekWater,
        ForageFallback
    };

    struct FInteractCandidate
    {
        EInteractKind Kind = EInteractKind::None;
        FString TargetId;
        FString PromptText;
        FString ExtraLabel;
        float DistM = 0.0f;
    };

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPointLightComponent> TorchLight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UAudioComponent> AmbientAudioComp;

    UPROPERTY()
    TObjectPtr<USoundWaveProcedural> AmbientWave;

    TArray<uint8> AmbientPcmLoop;
    float PromptAccum = 0.0f;
    bool bWasFalling = false;
    float PeakAirZ = 0.0f;

    TArray<FString> BuildBlueprints;
    TArray<FString> QuickCraftOrder;
    int32 BuildIndex = 0;
    int32 CraftIndex = 0;
    FString FallbackBp = TEXT("bp_lean_to");
    FString ContextPrompt;

    AReclaimedFrontierGameMode* GetRFGameMode() const;
    AReclaimedFrontierHUD* GetRFHUD() const;

    void InitAmbientAudio();
    void UpdateAmbientAudioAndContext(float DeltaSeconds);
    FInteractCandidate FindNearestInteractable() const;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void StartJumpAction();
    void StartSprint();
    void StopSprint();
    void ToggleCrouchAction();
    void ToggleTorchAction();
    void InteractAction();
    void CycleBlueprintAction();
    void PlaceStructureAction();
    void DismantleNearestAction();
    void QuickCraftAction();
    void RestAndSaveAction();
    void ToggleMapAction();
    void ToggleJournalAction();
    void DropMarkerAction();

    void QuickConsumeItem(const char* ItemId, const TCHAR* Label);
    void QuickEatMeat();
    void QuickEatBerry();
    void QuickDrinkWater();
    void QuickBandage();
    void QuickSplint();
    void QuickStew();

    void SaveAction();
    void LoadAction();
    void WeatherAction();
    void SkipTimeAction();
};
