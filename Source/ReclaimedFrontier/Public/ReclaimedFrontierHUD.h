#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ReclaimedFrontierHUD.generated.h"

class SReclaimedFrontierOverlay;
class UMaterialInstanceDynamic;
class UTexture2D;

USTRUCT()
struct FRFInvSlotDisplay
{
    GENERATED_BODY()
    bool bOccupied = false;
    FString ItemId;
    int32 Count = 0;
    int32 Durability = 0;
    int32 MaxDurability = 0;
    bool bDamaged = false;
    FText ItemNameText;
    FText TitleText;
    FText SubText;
    FText CategoryText;
    FText ActionLabelText;
    bool bHighlight = false;
};

USTRUCT()
struct FRFRecipeDisplay
{
    GENERATED_BODY()
    bool bValid = false;
    FString RecipeId;
    FString OutputItemId;
    FText TitleText;
    FText IngredientsText;
    FText StationText;
    bool bCraftable = false;
};

USTRUCT()
struct FRFHudSnapshot
{
    GENERATED_BODY()

    FText ObjectiveText;
    FText ObjectiveTitleText;
    FText ObjectiveHintText;
    FText StatusLine;
    FText ToastText;
    FText VitalsText;
    FText BodyTempText;
    FText AfflictionText;
    FText ContextPrompt;
    FText BuildBarText;
    FText PerfAndSlotsText;
    FText BagCapacityText;
    FText InventoryLineText;
    FText CompassText;
    FText CompassTargetText;
    float CompassYawDeg = 0.0f;
    FText MapLegendText;
    FText JournalAndArchivesText;
    FText GraphicsSummaryText;
    FText SaveSlotText;
    FText ArchiveModalTitle;
    FText ArchiveModalBody;
    FText DeathChronicleTitle;
    FText DeathChronicleBody;

    float HealthFrac = 1.0f;
    float StaminaFrac = 1.0f;
    float HungerFrac = 1.0f;
    float ThirstFrac = 1.0f;
    float BodyTempFrac = 0.7f;
    float ColdVignetteFrac = 0.0f;
    float DangerVignetteFrac = 0.0f;
    float WetVignetteFrac = 0.0f;
    float FrostVignetteFrac = 0.0f;
    float BowDrawFrac = 0.0f;
    float AmbientTempC = 18.0f;
    int32 ComfortLevel = 0;

    int32 ActiveHotbarSlot = 0;
    int32 CraftCategoryIdx = 0;
    int32 SelectedInvSlotIdx = 0;
    bool bBuildPreviewActive = false;
    bool bGhostBuildMode = false;
    bool bAimingBow = false;
    bool bShowHud = false;
    bool bShowMainMenu = false;
    bool bShowPauseMenu = false;
    bool bShowSettings = false;
    bool bShowMap = false;
    bool bShowJournal = false;
    bool bShowInventory = false;
    bool bShowQuickWheel = false;
    bool bShowArchiveModal = false;
    bool bShowDeathSummary = false;
    bool bNightRaidActive = false;
    bool bShowDebug = false;
    bool bHasCheckpoint = false;

    TArray<FRFInvSlotDisplay> InvSlots;
    TArray<FRFRecipeDisplay> VisibleRecipes;

    FText HotbarItemNames[6];
    int32 HotbarCounts[6] = { 0, 0, 0, 0, 0, 0 };

    FVector2D PlayerMapNormPos = FVector2D(0.5f, 0.7f);
    float PlayerMapArrowDeg = 0.0f;
    TArray<FVector2D> MarkerMapNormPositions;
};

UCLASS()
class RECLAIMEDFRONTIER_API AReclaimedFrontierHUD : public AHUD
{
    GENERATED_BODY()

public:
    AReclaimedFrontierHUD();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    void ToggleMapOverlay();
    void ToggleJournalOverlay();
    void ToggleInventoryOverlay();
    void SetQuickWheelOpen(bool bOpen);
    void ToggleDebugOverlay();
    void OpenArchiveInspectModal(const FString& Title, const FString& Body);
    void CloseArchiveInspectModal();
    void CloseDeathSummaryModal(bool bStartNew);
    bool ShouldBlockLookInput() const;
    void ForceShowcaseState(bool bInMainMenu, bool bInHud, bool bInMap, bool bInInventory = false, bool bInArchiveModal = false);

    // Button handlers called from Slate
    void OnClickInventorySlot(int32 SlotIdx);
    void OnClickUseSelectedInvSlot();
    void OnClickCraftCategory(int32 CatIdx);
    void OnClickCraftRecipeIdx(int32 RowIdx);
    void OnClickQuickWheelOption(int32 WheelIdx);
    void OnClickStartStandard();
    void OnClickStartIronman();
    void OnClickContinue();
    void OnClickCycleSaveSlot();
    void OnClickResume();
    void OnClickSaveGame();
    void OnClickReturnMainMenu();
    void OnClickToggleSettings();
    void OnClickCycleQuality();
    void OnClickCycleFps();
    void OnClickCycleResolution();
    void OnClickAdjustFov(float Delta);
    void OnClickAdjustSensitivity(float Delta);
    void OnClickAdjustVolume(int32 Channel, float Delta);
    void OnClickQuitGame();
    void ApplyQualityPreset(int32 Level);

    const FRFHudSnapshot& GetSnapshot() const { return Snapshot; }
    FSlateColor GetMapCellColor(int32 TileIndex) const;
    FText GetMapCellGlyph(int32 TileIndex) const;
    FSlateColor GetEdgeVignetteTint() const;
    UTexture2D* LoadUiTexture(const TCHAR* AssetPath);
    UTexture2D* GetFogOfWarTexture() const { return FogOfWarTexture; }
    UMaterialInstanceDynamic* GetCoreRingMid(int32 Index) const;

protected:
    void RefreshSnapshot();

private:
    UPROPERTY()
    TArray<TObjectPtr<UTexture2D>> LoadedUiTextures;

    UPROPERTY()
    TObjectPtr<UTexture2D> FogOfWarTexture;

    UPROPERTY()
    TArray<TObjectPtr<UMaterialInstanceDynamic>> CoreRingMids;

    uint64 LastRevealedHash = 0;

    TSharedPtr<SReclaimedFrontierOverlay> OverlayWidget;
    FRFHudSnapshot Snapshot;
    TArray<FLinearColor> MapCellColors;
    TArray<FText> MapCellGlyphs;

    bool bShowMap = false;
    bool bShowJournal = false;
    bool bShowInventory = false;
    bool bShowQuickWheel = false;
    bool bShowArchiveModal = false;
    bool bShowDeathSummary = false;
    bool bShowSettings = false;
    bool bShowDebug = false;
    bool bShowcaseOverride = false;
    bool bShowcaseMainMenu = false;
    bool bShowcaseHud = false;
    int32 CraftCategoryIdx = 0;
    int32 SelectedInvSlotIdx = 0;
    FString ArchiveTitleStr;
    FString ArchiveBodyStr;
    FString DeathTitleStr;
    FString DeathBodyStr;

    int32 QualityLevel = 2; // 2: 高画质默认 (Quality-First)
    int32 FpsCap = 120;
    int32 ResIndex = 1; // 0: 1920x1080, 1: 2560x1440 (2K default)

    float SmoothedFps = 60.0f;
    float RefreshAccum = 0.0f;
};
