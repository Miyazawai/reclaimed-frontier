#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ReclaimedFrontierCharacter.generated.h"

class AReclaimedFrontierGameMode;
class AReclaimedFrontierHUD;
class UAudioComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class RECLAIMEDFRONTIER_API AReclaimedFrontierCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AReclaimedFrontierCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void Landed(const FHitResult& Hit) override;

    void SyncVisualStateToSession();

    const FString& GetContextPrompt() const { return ContextPrompt; }
    const FString& GetActiveBlueprintId() const { return BuildBlueprints[BuildIndex]; }
    bool IsBuildPreviewActive() const { return bBuildPreviewActive; }
    int32 GetActiveHotbarSlot() const { return ActiveHotbarSlot; }
    UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

protected:
    virtual void BeginPlay() override;

private:
    enum class EInteractKind : uint8
    {
        None,
        Watchtower,
        WatchtowerLadder,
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
        FString ExtraLabel;
        FString PromptText;
        float DistM = 0.0f;
    };

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, Category="Visuals")
    TObjectPtr<UPointLightComponent> TorchLight;

    UPROPERTY(VisibleAnywhere, Category="Visuals")
    TObjectPtr<UStaticMeshComponent> HeldGearMesh;

    UPROPERTY(VisibleAnywhere, Category="Visuals")
    TObjectPtr<UStaticMeshComponent> HeldFlameMesh;

    UPROPERTY(VisibleAnywhere, Category="Visuals")
    TObjectPtr<UStaticMeshComponent> BuildGhostMesh;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> WindAudioComp;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> RainAudioComp;

    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BuildGhostMID;

    UPROPERTY() TObjectPtr<UStaticMesh> HandsawAsset;
    UPROPERTY() TObjectPtr<UStaticMesh> HammerAsset;
    UPROPERTY() TObjectPtr<UStaticMesh> HatchetAsset;
    UPROPERTY() TObjectPtr<UStaticMesh> CrowbarAsset;
    UPROPERTY() TObjectPtr<UStaticMesh> LanternAsset;
    UPROPERTY() TObjectPtr<UStaticMesh> CubeAsset;
    UPROPERTY() TObjectPtr<UStaticMesh> PlaneAsset;

    UPROPERTY() TObjectPtr<USoundBase> SfxWind;
    UPROPERTY() TObjectPtr<USoundBase> SfxRain;
    UPROPERTY() TObjectPtr<USoundBase> SfxFootDirt;
    UPROPERTY() TObjectPtr<USoundBase> SfxFootWater;
    UPROPERTY() TObjectPtr<USoundBase> SfxChop;
    UPROPERTY() TObjectPtr<USoundBase> SfxBuildSnap;
    UPROPERTY() TObjectPtr<USoundBase> SfxPaperRustle;
    UPROPERTY() TObjectPtr<USoundBase> SfxBowShoot;
    UPROPERTY() TObjectPtr<USoundBase> SfxWolfHowl;

    TArray<FString> BuildBlueprints;
    int32 BuildIndex = 0;
    bool bBuildPreviewActive = false;

    TArray<FString> QuickCraftOrder;
    int32 CraftIndex = 0;
    int32 ActiveHotbarSlot = 0;

    bool bWasFalling = false;
    float PeakAirZ = 0.0f;
    float PromptAccum = 0.0f;
    float StrideAccum = 0.0f;
    float SwingTimer = 0.0f;
    float WalkBobPhase = 0.0f;
    float BreathTime = 0.0f;
    float SwayYaw = 0.0f;
    float SwayPitch = 0.0f;
    float CrouchEyeOffset = 0.0f;
    float CameraKickRoll = 0.0f;
    float CameraKickPitch = 0.0f;
    bool bWasNight = false;
    FVector PrevTickLoc = FVector::ZeroVector;
    FString ContextPrompt;

    AReclaimedFrontierGameMode* GetRFGameMode() const;
    AReclaimedFrontierHUD* GetRFHUD() const;
    FInteractCandidate FindNearestInteractable() const;
    bool IsBlueprintAffordable(const FString& BpId) const;
    void UpdateBuildGhost();
    void UpdateHeldGearVisual(float DeltaSeconds);
    void UpdateAmbientAudioAndContext(float DeltaSeconds);
    void LoadAudioAndGearAssets();
    void PlayFoley2D(USoundBase* Sound, float Volume = 0.7f);

    void MoveForward(float Value);
    void MoveRight(float Value);
    void TurnInput(float Value);
    void LookUpInput(float Value);
    void StartJumpAction();
    void StartSprint();
    void StopSprint();
    void ToggleCrouchAction();
    void ToggleTorchAction();
    void InteractAction();
    void PrimaryAction();
    void CancelBuildAction();
    void TogglePauseAction();
    void CycleBlueprintAction();
    void PlaceStructureAction();
    void DismantleNearestAction();
    void QuickCraftAction();
    void RestAndSaveAction();
    void ToggleMapAction();
    void ToggleJournalAction();
    void DropMarkerAction();
    void QuickConsumeItem(const char* ItemId, const TCHAR* Label, int32 SlotIdx);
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
    void ToggleDebugHudAction();
};
