#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ReclaimedFrontierHUD.generated.h"

class SReclaimedFrontierOverlay;

struct FHudSnapshot
{
    FText ObjectiveText;
    FText StatusLine;
    FText ToastText;
    FText VitalsText;
    FText AfflictionText;
    FText ContextPrompt;
    FText BuildBarText;
    FText PerfAndSlotsText;
    FText InventoryLineText;
    FText MapGridText;
    FText JournalAndArchivesText;
    bool bShowMap = false;
    bool bShowJournal = false;
};

UCLASS()
class RECLAIMEDFRONTIER_API AReclaimedFrontierHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    void ToggleMapOverlay();
    void ToggleJournalOverlay();
    const FHudSnapshot& GetSnapshot() const { return Snapshot; }

private:
    TSharedPtr<SReclaimedFrontierOverlay> OverlayWidget;
    FHudSnapshot Snapshot;
    float RefreshAccum = 0.0f;
    float SmoothedFps = 60.0f;
    bool bShowMap = false;
    bool bShowJournal = false;

    void RefreshSnapshot();
};
