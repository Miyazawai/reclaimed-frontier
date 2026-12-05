#include "ReclaimedFrontierHUD.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "ReclaimedFrontierCharacter.h"
#include "ReclaimedFrontierGameMode.h"
#include "RiverValleyWorld.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

namespace {

FSlateFontInfo MakeUiFont(float Size)
{
    static const FString MsyhPath = TEXT("C:/Windows/Fonts/msyh.ttc");
    if (FPaths::FileExists(MsyhPath))
    {
        static TSharedPtr<const FCompositeFont> CnFont = MakeShared<FStandaloneCompositeFont>(
            FName(TEXT("Msyh")), MsyhPath, EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
        return FSlateFontInfo(CnFont, Size);
    }
    return FCoreStyle::GetDefaultFontStyle("Regular", Size);
}

} // namespace

class SReclaimedFrontierOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SReclaimedFrontierOverlay) {}
        SLATE_ARGUMENT(const AReclaimedFrontierHUD*, OwnerHud)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        OwnerHud = InArgs._OwnerHud;
        const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

        ChildSlot
        [
            SNew(SOverlay)

            + SOverlay::Slot()
            .HAlign(HAlign_Left)
            .VAlign(VAlign_Top)
            .Padding(18.0f)
            [
                SNew(SBorder)
                .BorderImage(WhiteBrush)
                .BorderBackgroundColor(FLinearColor(0.05f, 0.07f, 0.08f, 0.72f))
                .Padding(FMargin(14.0f, 10.0f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(15.0f))
                        .ColorAndOpacity(FLinearColor(0.95f, 0.85f, 0.48f))
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ObjectiveText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.0f))
                        .ColorAndOpacity(FLinearColor(0.84f, 0.90f, 0.92f))
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().StatusLine : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.0f))
                        .ColorAndOpacity(FLinearColor(0.55f, 0.90f, 0.72f))
                        .WrapTextAt(460.0f)
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ToastText : FText::GetEmpty(); })
                    ]
                ]
            ]

            + SOverlay::Slot()
            .HAlign(HAlign_Left)
            .VAlign(VAlign_Bottom)
            .Padding(18.0f)
            [
                SNew(SBorder)
                .BorderImage(WhiteBrush)
                .BorderBackgroundColor(FLinearColor(0.05f, 0.07f, 0.08f, 0.72f))
                .Padding(FMargin(14.0f, 10.0f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(13.0f))
                        .ColorAndOpacity(FLinearColor(0.94f, 0.95f, 0.96f))
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().VitalsText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.0f))
                        .ColorAndOpacity(FLinearColor(0.98f, 0.56f, 0.42f))
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().AfflictionText : FText::GetEmpty(); })
                    ]
                ]
            ]

            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Font(MakeUiFont(18.0f))
                .ColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.75f))
                .Text(FText::FromString(TEXT("+")))
            ]
            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Bottom)
            .Padding(FMargin(0.0f, 0.0f, 0.0f, 42.0f))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                [
                    SNew(STextBlock)
                    .Font(MakeUiFont(14.0f))
                    .ColorAndOpacity(FLinearColor(1.0f, 0.92f, 0.55f))
                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ContextPrompt : FText::GetEmpty(); })
                ]
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 6.0f, 0.0f, 0.0f)
                [
                    SNew(STextBlock)
                    .Font(MakeUiFont(11.0f))
                    .ColorAndOpacity(FLinearColor(0.75f, 0.85f, 0.90f))
                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().BuildBarText : FText::GetEmpty(); })
                ]
            ]

            + SOverlay::Slot()
            .HAlign(HAlign_Right)
            .VAlign(VAlign_Bottom)
            .Padding(18.0f)
            [
                SNew(SBorder)
                .BorderImage(WhiteBrush)
                .BorderBackgroundColor(FLinearColor(0.05f, 0.07f, 0.08f, 0.72f))
                .Padding(FMargin(14.0f, 10.0f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.0f))
                        .ColorAndOpacity(FLinearColor(0.55f, 0.92f, 0.65f))
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PerfAndSlotsText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(11.0f))
                        .ColorAndOpacity(FLinearColor(0.86f, 0.88f, 0.90f))
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().InventoryLineText : FText::GetEmpty(); })
                    ]
                ]
            ]

            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SBorder)
                .BorderImage(WhiteBrush)
                .BorderBackgroundColor(FLinearColor(0.08f, 0.09f, 0.07f, 0.90f))
                .Padding(20.0f)
                .Visibility_Lambda([this]() { return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowMap) ? EVisibility::Visible : EVisibility::Collapsed; })
                [
                    SNew(STextBlock)
                    .Font(MakeUiFont(13.0f))
                    .ColorAndOpacity(FLinearColor(0.92f, 0.88f, 0.72f))
                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().MapGridText : FText::GetEmpty(); })
                ]
            ]

            + SOverlay::Slot()
            .HAlign(HAlign_Right)
            .VAlign(VAlign_Top)
            .Padding(18.0f)
            [
                SNew(SBorder)
                .BorderImage(WhiteBrush)
                .BorderBackgroundColor(FLinearColor(0.06f, 0.07f, 0.09f, 0.88f))
                .Padding(16.0f)
                .Visibility_Lambda([this]() { return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowJournal) ? EVisibility::Visible : EVisibility::Collapsed; })
                [
                    SNew(STextBlock)
                    .Font(MakeUiFont(12.0f))
                    .ColorAndOpacity(FLinearColor(0.90f, 0.92f, 0.94f))
                    .WrapTextAt(440.0f)
                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().JournalAndArchivesText : FText::GetEmpty(); })
                ]
            ]
        ];
    }

private:
    TWeakObjectPtr<const AReclaimedFrontierHUD> OwnerHud;
};

void AReclaimedFrontierHUD::BeginPlay()
{
    Super::BeginPlay();
    RefreshSnapshot();

    if (GEngine && GEngine->GameViewport && !IsRunningCommandlet())
    {
        OverlayWidget = SNew(SReclaimedFrontierOverlay).OwnerHud(this);
        GEngine->GameViewport->AddViewportWidgetContent(OverlayWidget.ToSharedRef(), 10);
    }
}

void AReclaimedFrontierHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (OverlayWidget.IsValid() && GEngine && GEngine->GameViewport)
    {
        GEngine->GameViewport->RemoveViewportWidgetContent(OverlayWidget.ToSharedRef());
        OverlayWidget.Reset();
    }
    Super::EndPlay(EndPlayReason);
}

void AReclaimedFrontierHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (DeltaSeconds > 0.0001f)
    {
        SmoothedFps = FMath::Lerp(SmoothedFps, 1.0f / DeltaSeconds, 0.1f);
    }

    RefreshAccum += DeltaSeconds;
    if (RefreshAccum >= 0.1f)
    {
        RefreshAccum = 0.0f;
        RefreshSnapshot();
    }
}

void AReclaimedFrontierHUD::ToggleMapOverlay()
{
    bShowMap = !bShowMap;
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::ToggleJournalOverlay()
{
    bShowJournal = !bShowJournal;
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::RefreshSnapshot()
{
    Snapshot.bShowMap = bShowMap;
    Snapshot.bShowJournal = bShowJournal;

    AReclaimedFrontierGameMode* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
    if (!GM || !GM->GetSession()) return;

    const auto* Session = GM->GetSession();
    const auto& Aw = Session->GetAwakener();
    const auto& Vt = Aw.vitals;

    FString ObjStr = TEXT("求生手记：南岸自由探索与北岸进发");
    for (const auto& M : Session->GetRegistry().milestones)
    {
        if (!Session->HasMilestone(M.id))
        {
            ObjStr = FString::Printf(TEXT("求生手记 [%s] %s — %s"), UTF8_TO_TCHAR(M.id.c_str()), UTF8_TO_TCHAR(M.title.c_str()), UTF8_TO_TCHAR(M.note.c_str()));
            break;
        }
    }
    if (Session->HasMilestone("M06_WATCHTOWER"))
    {
        ObjStr = Session->HasCrossedBridge()
            ? TEXT("自由沙盒阶段：坍塌桥已打通！探索北岸林区与锻造工坊 [M地图/J手记]")
            : TEXT("指引已完结 (M06)：前往正北河谷坍塌公路桥 (X=0, Y=+30m) 搭跳板跨桥探索");
    }
    Snapshot.ObjectiveText = FText::FromString(ObjStr);

    const float DayLen = FMath::Max(60.0f, Session->GetRegistry().tuning.dayLengthRealMinutes * 60.0f);
    const int32 DayNum = static_cast<int32>(Session->GetGameTimeSeconds() / DayLen) + 1;
    const TCHAR* WName = Session->GetWeather() == ReclaimedFrontier::WeatherType::Rain ? TEXT("暴雨")
        : (Session->GetWeather() == ReclaimedFrontier::WeatherType::Fog ? TEXT("大雾")
        : (Session->GetWeather() == ReclaimedFrontier::WeatherType::ColdSnap ? TEXT("寒潮") : TEXT("晴朗")));
    Snapshot.StatusLine = FText::FromString(FString::Printf(
        TEXT("第 %d 天 (%s) | %s | 环境 %.1f°C | 舒适度 Lv.%d | 坐标 (%.0f, %.0f)"),
        DayNum,
        Session->IsNight() ? TEXT("夜") : TEXT("昼"),
        WName,
        Session->GetAmbientTempC(),
        Session->GetCurrentShelterComfort(),
        Aw.position.x,
        Aw.position.y));
    Snapshot.ToastText = FText::FromString(GM->GetLastToast());

    FString WellStr;
    if (Vt.wellFedActive) WellStr += TEXT(" [饱腹振奋 +20%体力]");
    if (Vt.wellRestedRemainingSec > 0.0f) WellStr += FString::Printf(TEXT(" [安睡 Lv%d]"), Vt.wellRestedComfortLevel);
    Snapshot.VitalsText = FText::FromString(FString::Printf(
        TEXT("生命 %.0f/%.0f | 体力 %.0f/%.0f | 饱食 %.0f%% | 水分 %.0f%%%s"),
        Vt.health, Vt.maxHealth, Vt.stamina, Vt.maxStamina, Vt.hunger, Vt.thirst, *WellStr));

    FString AffStr;
    for (auto Aff : Aw.afflictions)
    {
        if (Aff == ReclaimedFrontier::AfflictionType::Wet) AffStr += TEXT("[潮湿:烤火15秒晾干] ");
        else if (Aff == ReclaimedFrontier::AfflictionType::Hypothermia) AffStr += TEXT("[失温:饮姜汤+烤火] ");
        else if (Aff == ReclaimedFrontier::AfflictionType::Bleeding) AffStr += TEXT("[流血:按4绷带] ");
        else if (Aff == ReclaimedFrontier::AfflictionType::Fracture) AffStr += TEXT("[骨折:按5夹板] ");
        else if (Aff == ReclaimedFrontier::AfflictionType::Infection) AffStr += TEXT("[感染:按4绷带/6热茶] ");
    }
    Snapshot.AfflictionText = FText::FromString(AffStr);

    AReclaimedFrontierCharacter* Ch = Cast<AReclaimedFrontierCharacter>(GetOwningPawn());
    Snapshot.ContextPrompt = FText::FromString(Ch ? Ch->GetContextPrompt() : TEXT(""));
    Snapshot.BuildBarText = FText::FromString(FString::Printf(
        TEXT("建造蓝图 [B切换 / G放置 / X拆解]: %s  |  [H]速制  [F]火把  [C]潜行  [R/F5]休整存档  [F6]天气  [F7]快进4h  [M]地图  [J]档案"),
        Ch ? *Ch->GetActiveBlueprintId() : TEXT("")));

    int32 UsedSlots = 0;
    for (const auto& S : Aw.slots) if (S.occupied) ++UsedSlots;
    Snapshot.PerfAndSlotsText = FText::FromString(FString::Printf(
        TEXT("%.0f FPS (%.1f ms) | 10Hz模拟: %.2f ms | 背包格 %d/%d"),
        SmoothedFps, 1000.0f / FMath::Max(1.0f, SmoothedFps), GM->GetLatestTickMs(), UsedSlots, Aw.slotCount));
    Snapshot.InventoryLineText = FText::FromString(FString::Printf(
        TEXT("木头:%d 树枝:%d 石块:%d 藤蔓:%d 绳索:%d 肉:%d 饮水:%d 绷带:%d 防水篷布:%d"),
        Session->GetItemCount("mat_log"),
        Session->GetItemCount("mat_stick"),
        Session->GetItemCount("mat_stone"),
        Session->GetItemCount("mat_vine"),
        Session->GetItemCount("proc_rope"),
        Session->GetItemCount("mat_raw_meat") + Session->GetItemCount("food_cooked_meat"),
        Session->GetItemCount("food_clean_water"),
        Session->GetItemCount("med_bandage"),
        Session->GetItemCount("relic_waterproof_tarp")));

    if (bShowMap)
    {
        const auto& Cart = Session->GetCartography();
        const int32 GridW = FMath::Max(1, Cart.gridWidth);
        const int32 GridH = FMath::Max(1, Cart.gridHeight);
        const float Extent = FMath::Max(1.0f, Cart.worldExtentMeters);
        const float Half = Extent * 0.5f;
        const float CellW = Extent / GridW;
        const float CellH = Extent / GridH;
        const int32 Px = FMath::Clamp(static_cast<int32>((Aw.position.x + Half) / CellW), 0, GridW - 1);
        const int32 Py = FMath::Clamp(static_cast<int32>((Aw.position.y + Half) / CellH), 0, GridH - 1);

        TSet<int32> MarkerCells;
        for (const auto& M : Cart.markers)
        {
            const int32 Mx = FMath::Clamp(static_cast<int32>((M.position.x + Half) / CellW), 0, GridW - 1);
            const int32 My = FMath::Clamp(static_cast<int32>((M.position.y + Half) / CellH), 0, GridH - 1);
            MarkerCells.Add(My * GridW + Mx);
        }

        FString GridStr = TEXT("手绘河谷测绘全图 [20x20 网格，按 K 标记/移除，M 关闭]\n(@=苏醒者 *=路标 W=瞭望塔 B=断桥 +=已测绘 .=未探明区域)\n");
        for (int32 y = GridH - 1; y >= 0; --y)
        {
            for (int32 x = 0; x < GridW; ++x)
            {
                const int32 Idx = y * GridW + x;
                const bool bRev = (Idx >= 0 && Idx < static_cast<int32>(Cart.revealedTiles.size())) && Cart.revealedTiles[static_cast<size_t>(Idx)];
                if (x == Px && y == Py) GridStr += TEXT("@ ");
                else if (MarkerCells.Contains(Idx)) GridStr += TEXT("* ");
                else if (x == 6 && y == 8) GridStr += TEXT("W ");
                else if (x == 10 && y == 10) GridStr += TEXT("B ");
                else GridStr += bRev ? TEXT("+ ") : TEXT(". ");
            }
            GridStr += TEXT("\n");
        }
        GridStr += FString::Printf(TEXT("已标记路标数：%d | 跨桥：%s | 登塔：%s"),
            static_cast<int32>(Cart.markers.size()),
            Session->HasCrossedBridge() ? TEXT("是") : TEXT("否"),
            Session->HasClimbedWatchtower() ? TEXT("是") : TEXT("否"));
        Snapshot.MapGridText = FText::FromString(GridStr);
    }

    if (bShowJournal)
    {
        FString JStr = TEXT("=== 求生手记里程碑 ===\n");
        for (const auto& M : Session->GetRegistry().milestones)
        {
            const bool bDone = Session->HasMilestone(M.id);
            JStr += FString::Printf(TEXT("[%c] %s: %s\n"), bDone ? TEXT('v') : TEXT(' '), UTF8_TO_TCHAR(M.title.c_str()), UTF8_TO_TCHAR(M.note.c_str()));
        }
        JStr += FString::Printf(TEXT("\n=== 旧世众生相档案 (%d/8) ===\n"), static_cast<int32>(Session->GetDiscoveredArchives().size()));
        for (const auto& AId : Session->GetDiscoveredArchives())
        {
            for (const auto& ADef : Session->GetRegistry().archives)
            {
                if (ADef.id == AId)
                {
                    JStr += FString::Printf(TEXT("- [%s] %s\n"), UTF8_TO_TCHAR(ADef.location.c_str()), UTF8_TO_TCHAR(ADef.text.c_str()));
                }
            }
        }
        Snapshot.JournalAndArchivesText = FText::FromString(JStr);
    }
}
