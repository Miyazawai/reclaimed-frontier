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

UENUM(BlueprintType)
enum class EEquippedWeapon : uint8
{
    Hatchet = 0,
    Spear,
    Bow,
    Torch
};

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
    void EquipWeaponMode(EEquippedWeapon NewMode);
    void TriggerFirstPersonAction(const FString& ActionTag);
    void ToggleBuildModeForWheel();
    void UseConsumableFromHud(const char* ItemId, const TCHAR* Label, int32 SlotIdx);

    const FString& GetContextPrompt() const { return ContextPrompt; }
    const FString& GetActiveBlueprintId() const { return BuildBlueprints[BuildIndex]; }
    bool IsBuildPreviewActive() const { return bBuildPreviewActive; }
    bool IsGhostBuildMode() const { return bGhostConstructionMode; }
    float GetBuildYawDeg() const { return BuildYawDeg; }
    bool IsClimbingLadder() const { return bIsClimbingLadder; }
    bool IsAimingBow() const { return bIsAimingBow; }
    bool IsBlockingMelee() const { return bIsBlockingMelee; }
    float GetBowDrawFrac() const { return BowDrawFrac; }
    EEquippedWeapon GetEquippedWeapon() const { return EquippedWeapon; }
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
        WatchtowerRadio,
        GhostStructure,
        CampfireCook,
        FarmPlot,
        PassiveStation,
        Doorway,
        StuckArrow,
        ResourceNode,
        WildlifeCarcass,
        Wildlife,
        CreekWater,
        ForageFallback
    };

    enum class EFirstPersonAnim : uint8
    {
        None = 0,
        Eat,
        DrinkCanteen,
        WrapBandage,
        RubFire,
        MeleeHeavy
    };

    struct FInteractCandidate
    {
        EInteractKind Kind = EInteractKind::None;
        FString TargetId;
        FString ExtraLabel;
        FString PromptText;
        float DistM = 0.0f;
        int32 ExtraIndex = INDEX_NONE;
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
    TObjectPtr<UStaticMeshComponent> HeldArrowMesh;

    UPROPERTY(VisibleAnywhere, Category="Visuals")
    TObjectPtr<UStaticMeshComponent> BreathVaporMesh;

    UPROPERTY(VisibleAnywhere, Category="Visuals")
    TObjectPtr<UStaticMeshComponent> BuildGhostMesh;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> WindAudioComp;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> RainAudioComp;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> DayAmbienceComp;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> NightAmbienceComp;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<UAudioComponent> MusicAudioComp;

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
    UPROPERTY() TObjectPtr<USoundBase> SfxFootWood;
    UPROPERTY() TObjectPtr<USoundBase> SfxFootRock;
    UPROPERTY() TObjectPtr<USoundBase> SfxChop;
    UPROPERTY() TObjectPtr<USoundBase> SfxBuildSnap;
    UPROPERTY() TObjectPtr<USoundBase> SfxPaperRustle;
    UPROPERTY() TObjectPtr<USoundBase> SfxBowShoot;
    UPROPERTY() TObjectPtr<USoundBase> SfxWolfHowl;
    UPROPERTY() TObjectPtr<USoundBase> SfxDayBirds;
    UPROPERTY() TObjectPtr<USoundBase> SfxNightCrickets;
    UPROPERTY() TObjectPtr<USoundBase> SfxRadioStatic;
    UPROPERTY() TObjectPtr<USoundBase> MusMainMenu;
    UPROPERTY() TObjectPtr<USoundBase> MusWatchtower;
    UPROPERTY() TObjectPtr<USoundBase> MusStormNight;
    UPROPERTY() TObjectPtr<USoundBase> MusDuskCamp;
    TObjectPtr<USoundBase> ActiveMusicCue = nullptr;
    bool bWasRaidActive = false;
    float WolfAttackCooldownSec = 0.0f;

    TArray<FString> BuildBlueprints;
    int32 BuildIndex = 0;
    bool bBuildPreviewActive = false;
    bool bGhostConstructionMode = false;
    float BuildYawDeg = 0.0f;

    TArray<FString> QuickCraftOrder;
    int32 CraftIndex = 0;
    int32 ActiveHotbarSlot = 0;
    EEquippedWeapon EquippedWeapon = EEquippedWeapon::Hatchet;

    bool bWasFalling = false;
    float PeakAirZ = 0.0f;
    float PromptAccum = 0.0f;
    float StrideAccum = 0.0f;
    float SplashAccum = 0.0f;
    float SwingTimer = 0.0f;
    float WalkBobPhase = 0.0f;
    float BreathTime = 0.0f;
    float ColdBreathCycle = 0.0f;
    float SwayYaw = 0.0f;
    float SwayPitch = 0.0f;
    float CrouchEyeOffset = 0.0f;
    float CameraKickRoll = 0.0f;
    float CameraKickPitch = 0.0f;
    float HitStopRemainingRealSec = 0.0f;
    float CurrentFov = 90.0f;

    // 1B First-person action animations
    EFirstPersonAnim ActiveFpAnim = EFirstPersonAnim::None;
    float FpAnimTimer = 0.0f;
    float FpAnimDuration = 0.8f;

    // 1C Continuous vertical ladder climb
    bool bIsClimbingLadder = false;
    float LadderRungAccumCm = 0.0f;
    float LadderMinZ = 0.0f;
    float LadderMaxZ = 0.0f;

    // 2A Bow aim & melee block/heavy
    bool bIsAimingBow = false;
    bool bIsBlockingMelee = false;
    bool bPrimaryHeld = false;
    float PrimaryHoldSec = 0.0f;
    float BowDrawFrac = 0.0f;

    bool bWasNight = false;
    FVector PrevTickLoc = FVector::ZeroVector;
    FString ContextPrompt;

    AReclaimedFrontierGameMode* GetRFGameMode() const;
    AReclaimedFrontierHUD* GetRFHUD() const;
    FInteractCandidate FindNearestInteractable() const;
    bool IsBlueprintAffordable(const FString& BpId) const;
    FVector ComputeBuildSnappedPosCm(const FString& BpId, int32& OutGridX, int32& OutGridY, int32& OutGridZ, float& OutYawDeg) const;
    void UpdateBuildGhost();
    void UpdateHeldGearVisual(float DeltaSeconds);
    void UpdateAmbientAudioAndContext(float DeltaSeconds);
    void LoadAudioAndGearAssets();
    void PlayFoley2D(USoundBase* Sound, float Volume = 0.7f);
    void ApplyHitStop(float RealSec = 0.045f);
    void ExitLadderClimb(bool bAtTop);
    void FireBowArrow();
    void PerformMeleeStrike(bool bHeavy);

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
    void PrimaryActionPressed();
    void PrimaryActionReleased();
    void SecondaryActionPressed();
    void SecondaryActionReleased();
    void TogglePauseAction();
    void ToggleInventoryAction();
    void QuickWheelPressed();
    void QuickWheelReleased();
    void RotateBuildLeftAction();
    void RotateBuildRightAction();
    void ToggleGhostBuildAction();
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
