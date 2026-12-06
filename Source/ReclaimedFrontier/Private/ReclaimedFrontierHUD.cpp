#include "ReclaimedFrontierHUD.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ReclaimedFrontierCharacter.h"
#include "ReclaimedFrontierGameMode.h"
#include "Rendering/SlateRenderTransform.h"
#include "RiverValleyWorld.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace {

const FLinearColor BoneWhite(0.94f, 0.91f, 0.84f, 1.0f);
const FLinearColor MutedSage(0.76f, 0.79f, 0.76f, 0.94f);
const FLinearColor WarmAmber(0.91f, 0.67f, 0.33f, 1.0f);
const FLinearColor MintHighlight(0.62f, 0.88f, 0.70f, 1.0f);
const FLinearColor SoftShadowColor(0.0f, 0.0f, 0.0f, 0.72f);

FSlateFontInfo MakeUiFont(float Size)
{
    static const FString SansPath = TEXT("C:/Windows/Fonts/NotoSansSC-VF.ttf");
    static const FString MsyhPath = TEXT("C:/Windows/Fonts/msyh.ttc");
    if (FPaths::FileExists(SansPath))
    {
        static TSharedPtr<const FCompositeFont> SansFont = MakeShared<FStandaloneCompositeFont>(
            FName(TEXT("NotoSansSC")), SansPath, EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
        return FSlateFontInfo(SansFont, Size);
    }
    if (FPaths::FileExists(MsyhPath))
    {
        static TSharedPtr<const FCompositeFont> CnFont = MakeShared<FStandaloneCompositeFont>(
            FName(TEXT("Msyh")), MsyhPath, EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
        return FSlateFontInfo(CnFont, Size);
    }
    return FCoreStyle::GetDefaultFontStyle("Regular", Size);
}

FSlateFontInfo MakeSerifFont(float Size)
{
    static const FString SerifPath = TEXT("C:/Windows/Fonts/NotoSerifSC-VF.ttf");
    if (FPaths::FileExists(SerifPath))
    {
        static TSharedPtr<const FCompositeFont> SerifFont = MakeShared<FStandaloneCompositeFont>(
            FName(TEXT("NotoSerifSC")), SerifPath, EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
        return FSlateFontInfo(SerifFont, Size);
    }
    return MakeUiFont(Size);
}

FSlateBrush MakeTextureBrush(UObject* Resource, const FVector2D& Size)
{
    if (!Resource)
    {
        return FSlateNoResource();
    }
    FSlateBrush Brush;
    Brush.SetResourceObject(Resource);
    Brush.ImageSize = Size;
    Brush.DrawAs = ESlateBrushDrawType::Image;
    Brush.Tiling = ESlateBrushTileType::NoTile;
    return Brush;
}

TSharedRef<SWidget> MakeCoreRingWidget(
    const FSlateBrush* BackBrush,
    const FSlateBrush* RingBrush,
    const FSlateBrush* IconBrush,
    TAttribute<FSlateColor> IconTintAttr,
    TAttribute<FText> CaptionAttr)
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
        [
            SNew(SBox).WidthOverride(52.0f).HeightOverride(52.0f)
            [
                SNew(SOverlay)
                + SOverlay::Slot()
                [
                    SNew(SImage).Image(BackBrush)
                ]
                + SOverlay::Slot()
                [
                    SNew(SImage).Image(RingBrush)
                ]
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBox).WidthOverride(22.0f).HeightOverride(22.0f)
                    [
                        SNew(SImage)
                        .Image(IconBrush)
                        .ColorAndOpacity(IconTintAttr)
                    ]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f, 0.0f, 0.0f)
        [
            SNew(STextBlock)
            .Font(MakeUiFont(9.5f))
            .ColorAndOpacity(MutedSage)
            .ShadowOffset(FVector2D(1.0f, 1.0f))
            .ShadowColorAndOpacity(SoftShadowColor)
            .Text(CaptionAttr)
        ];
}

TSharedRef<SWidget> MakeMenuButton(
    const FText& Label,
    FOnClicked ClickedDelegate,
    TAttribute<bool> EnabledAttr = true,
    bool bPrimaryAccent = false,
    bool bDangerAccent = false)
{
    static FButtonStyle SleekButtonStyle = []() {
        FButtonStyle Style = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
        Style.SetNormal(FSlateColorBrush(FLinearColor(0.06f, 0.08f, 0.07f, 0.42f)));
        Style.SetHovered(FSlateColorBrush(FLinearColor(0.16f, 0.14f, 0.10f, 0.72f)));
        Style.SetPressed(FSlateColorBrush(FLinearColor(0.24f, 0.19f, 0.11f, 0.85f)));
        return Style;
    }();

    const FLinearColor StripeColor = bPrimaryAccent
        ? WarmAmber
        : (bDangerAccent ? FLinearColor(0.84f, 0.34f, 0.26f, 0.95f) : FLinearColor(0.88f, 0.84f, 0.74f, 0.32f));

    return SNew(SBox).MinDesiredWidth(288.0f).HeightOverride(40.0f)
        [
            SNew(SButton)
            .ButtonStyle(&SleekButtonStyle)
            .IsEnabled(EnabledAttr)
            .OnClicked(ClickedDelegate)
            .ContentPadding(FMargin(0.0f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SBox).WidthOverride(bPrimaryAccent ? 4.0f : 2.5f)
                    [
                        SNew(SBorder)
                        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                        .BorderBackgroundColor(StripeColor)
                    ]
                ]
                + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(16.0f, 6.0f)
                [
                    SNew(STextBlock)
                    .Font(MakeUiFont(14.5f))
                    .ColorAndOpacity(bPrimaryAccent ? WarmAmber : BoneWhite)
                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                    .ShadowColorAndOpacity(SoftShadowColor)
                    .Text(Label)
                ]
            ]
        ];
}

FString GetBlueprintDisplayName(const FString& BpId)
{
    static const TMap<FString, FString> Names = {
        { TEXT("bp_campfire"),          TEXT("石圈篝火") },
        { TEXT("bp_lean_to"),           TEXT("树枝窝棚") },
        { TEXT("bp_drying_rack"),       TEXT("木制晾肉架") },
        { TEXT("bp_fish_trap"),         TEXT("编织鱼笼") },
        { TEXT("bp_farm_plot"),         TEXT("露天农田") },
        { TEXT("bp_rain_collector"),    TEXT("蓄水雨桶") },
        { TEXT("mod_foundation"),       TEXT("木质地基") },
        { TEXT("mod_stone_foundation"), TEXT("石质地基") },
        { TEXT("mod_wall"),             TEXT("木板墙体") },
        { TEXT("mod_window_wall"),      TEXT("开窗木墙") },
        { TEXT("mod_doorway"),          TEXT("木门框") },
        { TEXT("mod_roof"),             TEXT("斜坡木顶") },
        { TEXT("mod_gable_roof"),       TEXT("山墙屋顶") },
        { TEXT("mod_tarp_roof"),        TEXT("防水篷布顶") },
        { TEXT("mod_spike_fence"),      TEXT("尖木拒马栅栏") },
        { TEXT("fac_workbench"),        TEXT("木工工作台") },
        { TEXT("fac_charcoal_kiln"),    TEXT("木炭烧窑") },
        { TEXT("fac_clay_kiln"),        TEXT("制陶窑炉") },
        { TEXT("fac_smelter"),          TEXT("铁矿土高炉") },
        { TEXT("fac_forge"),            TEXT("石砌锻造台") },
        { TEXT("fac_stone_hearth"),     TEXT("温暖石壁炉") },
        { TEXT("fac_hide_bed"),         TEXT("兽皮木床") },
        { TEXT("fac_storage_rack"),     TEXT("军用储物箱") }
    };
    if (const FString* Found = Names.Find(BpId))
    {
        return *Found;
    }
    return TEXT("生存设施");
}

} // namespace

class SReclaimedFrontierOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SReclaimedFrontierOverlay) {}
        SLATE_ARGUMENT(AReclaimedFrontierHUD*, OwnerHud)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        OwnerHud = InArgs._OwnerHud;
        AReclaimedFrontierHUD* Hud = OwnerHud.Get();
        const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

        auto LoadBrush = [Hud](const TCHAR* Path, const FVector2D& Size) {
            return MakeTextureBrush(Hud ? Hud->LoadUiTexture(Path) : nullptr, Size);
        };

        MenuVignetteBrush    = LoadBrush(TEXT("/Game/Assets/UI/T_UI_MenuVignette.T_UI_MenuVignette"), FVector2D(1920, 1080));
        EdgeVignetteBrush    = LoadBrush(TEXT("/Game/Assets/UI/T_UI_EdgeVignette.T_UI_EdgeVignette"), FVector2D(1024, 1024));
        CompassBarBrush      = LoadBrush(TEXT("/Game/Assets/UI/T_UI_CompassBar.T_UI_CompassBar"), FVector2D(1024, 56));
        BarTrackBrush        = LoadBrush(TEXT("/Game/Assets/UI/T_UI_BarTrack.T_UI_BarTrack"), FVector2D(256, 16));
        BarFillBrush         = LoadBrush(TEXT("/Game/Assets/UI/T_UI_BarFill.T_UI_BarFill"), FVector2D(256, 16));
        SlotFrameBrush       = LoadBrush(TEXT("/Game/Assets/UI/T_UI_SlotFrame.T_UI_SlotFrame"), FVector2D(128, 128));
        SlotSelectedBrush    = LoadBrush(TEXT("/Game/Assets/UI/T_UI_SlotSelected.T_UI_SlotSelected"), FVector2D(128, 128));
        PanelGradientBrush   = LoadBrush(TEXT("/Game/Assets/UI/T_UI_PanelGradient.T_UI_PanelGradient"), FVector2D(512, 128));
        PromptGradientBrush  = LoadBrush(TEXT("/Game/Assets/UI/T_UI_PromptGradient.T_UI_PromptGradient"), FVector2D(512, 128));
        DividerBrush         = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Divider.T_UI_Divider"), FVector2D(1024, 16));
        ValleyMapBrush       = LoadBrush(TEXT("/Game/Assets/UI/T_UI_ValleyMap_HandDrawn.T_UI_ValleyMap_HandDrawn"), FVector2D(2048, 2048));
        FogOfWarBrush        = MakeTextureBrush(Hud ? Hud->GetFogOfWarTexture() : nullptr, FVector2D(256, 256));
        PlayerArrowBrush     = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Player.T_UI_Icon_Player"), FVector2D(128, 128));
        MapPinBrush          = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_MapPin.T_UI_Icon_MapPin"), FVector2D(128, 128));
        CoreBackBrush        = LoadBrush(TEXT("/Game/Assets/UI/T_UI_CoreBack.T_UI_CoreBack"), FVector2D(256, 256));
        ReticleBrush         = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Reticle.T_UI_Reticle"), FVector2D(64, 64));
        ReticleInteractBrush = LoadBrush(TEXT("/Game/Assets/UI/T_UI_ReticleInteract.T_UI_ReticleInteract"), FVector2D(64, 64));
        HealthIconBrush      = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Health.T_UI_Icon_Health"), FVector2D(128, 128));
        StaminaIconBrush     = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Stamina.T_UI_Icon_Stamina"), FVector2D(128, 128));
        HungerIconBrush      = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Hunger.T_UI_Icon_Hunger"), FVector2D(128, 128));
        ThirstIconBrush      = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Thirst.T_UI_Icon_Thirst"), FVector2D(128, 128));
        TempIconBrush        = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Temp.T_UI_Icon_Temp"), FVector2D(128, 128));
        BagIconBrush         = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Icon_Bag.T_UI_Icon_Bag"), FVector2D(128, 128));

        HotbarItemBrushes[0] = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Item_CookedMeat.T_UI_Item_CookedMeat"), FVector2D(256, 256));
        HotbarItemBrushes[1] = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Item_Berry.T_UI_Item_Berry"), FVector2D(256, 256));
        HotbarItemBrushes[2] = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Item_Water.T_UI_Item_Water"), FVector2D(256, 256));
        HotbarItemBrushes[3] = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Item_Bandage.T_UI_Item_Bandage"), FVector2D(256, 256));
        HotbarItemBrushes[4] = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Item_Splint.T_UI_Item_Splint"), FVector2D(256, 256));
        HotbarItemBrushes[5] = LoadBrush(TEXT("/Game/Assets/UI/T_UI_Item_Stew.T_UI_Item_Stew"), FVector2D(256, 256));

        for (int32 r = 0; r < 5; ++r)
        {
            UMaterialInstanceDynamic* Mid = Hud ? Hud->GetCoreRingMid(r) : nullptr;
            CoreRingBrushes[r] = Mid ? MakeTextureBrush(Mid, FVector2D(54, 54)) : CoreBackBrush;
        }

        // 6 Frosted-Glass Hotbar Slots with Custom 256x256 Illustrated Item Icons
        TSharedRef<SHorizontalBox> HotbarRow = SNew(SHorizontalBox);
        for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
        {
            HotbarRow->AddSlot().AutoWidth().Padding(4.0f, 0.0f)
            [
                SNew(SBox).WidthOverride(64.0f).HeightOverride(64.0f)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()
                    [
                        SNew(SImage)
                        .Image_Lambda([this, SlotIdx]() -> const FSlateBrush* {
                            const bool bSel = OwnerHud.IsValid() && OwnerHud->GetSnapshot().ActiveHotbarSlot == SlotIdx;
                            return bSel ? &SlotSelectedBrush : &SlotFrameBrush;
                        })
                    ]
                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 0.0f, 4.0f)
                    [
                        SNew(SBox).WidthOverride(40.0f).HeightOverride(40.0f)
                        [
                            SNew(SImage)
                            .Image(&HotbarItemBrushes[SlotIdx])
                            .ColorAndOpacity_Lambda([this, SlotIdx]() {
                                const int32 Cnt = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HotbarCounts[SlotIdx] : 0;
                                return Cnt > 0 ? FSlateColor(FLinearColor::White) : FSlateColor(FLinearColor(0.55f, 0.55f, 0.55f, 0.42f));
                            })
                        ]
                    ]
                    + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(6.0f, 4.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(9.5f))
                        .ColorAndOpacity_Lambda([this, SlotIdx]() {
                            const bool bSel = OwnerHud.IsValid() && OwnerHud->GetSnapshot().ActiveHotbarSlot == SlotIdx;
                            return bSel ? FSlateColor(WarmAmber) : FSlateColor(FLinearColor(0.75f, 0.76f, 0.74f, 0.85f));
                        })
                        .Text(FText::AsNumber(SlotIdx + 1))
                    ]
                    + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 6.0f, 4.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(10.0f))
                        .ColorAndOpacity_Lambda([this, SlotIdx]() {
                            const int32 Cnt = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HotbarCounts[SlotIdx] : 0;
                            return Cnt > 0 ? FSlateColor(WarmAmber) : FSlateColor(FLinearColor(0.55f, 0.56f, 0.55f, 0.55f));
                        })
                        .ShadowOffset(FVector2D(1.0f, 1.0f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .Text_Lambda([this, SlotIdx]() {
                            const int32 Cnt = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HotbarCounts[SlotIdx] : 0;
                            return FText::FromString(FString::Printf(TEXT("×%d"), Cnt));
                        })
                    ]
                ]
            ];
        }

        TSharedRef<SWidget> HotbarBox = SNew(SBackgroundBlur)
            .BlurStrength(6.0f)
            .BlurRadius(10)
            .CornerRadius(FVector4(6, 6, 6, 6))
            .Padding(FMargin(6.0f, 4.0f))
            [
                HotbarRow
            ];

        ChildSlot
        [
            SNew(SOverlay)

            // ==================== LAYER 1: IN-GAME MINIMALIST HUD ====================
            + SOverlay::Slot()
            [
                SNew(SOverlay)
                .Visibility_Lambda([this]() {
                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowHud) ? EVisibility::Visible : EVisibility::Collapsed;
                })

                // Diegetic Cold/Injury/Wet Screen-Edge Vignette (non-blocking)
                + SOverlay::Slot()
                [
                    SNew(SImage)
                    .Visibility(EVisibility::HitTestInvisible)
                    .Image(&EdgeVignetteBrush)
                    .ColorAndOpacity_Lambda([this]() {
                        return OwnerHud.IsValid() ? OwnerHud->GetEdgeVignetteTint() : FSlateColor(FLinearColor(0, 0, 0, 0));
                    })
                ]

                // Top-Center Sleek Compass Bar
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 14.0f, 0.0f, 0.0f)
                [
                    SNew(SBox).WidthOverride(640.0f).HeightOverride(34.0f)
                    [
                        SNew(SOverlay)
                        + SOverlay::Slot()
                        [
                            SNew(SImage).Image(&CompassBarBrush)
                        ]
                        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 4.0f, 0.0f, 0.0f)
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(11.5f))
                            .ColorAndOpacity(BoneWhite)
                            .ShadowOffset(FVector2D(1.0f, 1.0f))
                            .ShadowColorAndOpacity(SoftShadowColor)
                            .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().CompassText : FText::GetEmpty(); })
                        ]
                    ]
                ]

                // Top-Left Frameless Objective & Day/Weather Stripe (No grey opaque box)
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(26.0f, 54.0f, 0.0f, 0.0f)
                [
                    SNew(SBox).MaxDesiredWidth(430.0f)
                    [
                        SNew(SBorder)
                        .BorderImage(&PanelGradientBrush)
                        .Padding(FMargin(0.0f, 6.0f, 22.0f, 6.0f))
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 12.0f, 2.0f)
                            [
                                SNew(SBox).WidthOverride(3.0f)
                                [
                                    SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(WarmAmber)
                                ]
                            ]
                            + SHorizontalBox::Slot().FillWidth(1.0f)
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight()
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(14.5f))
                                    .ColorAndOpacity(WarmAmber)
                                    .ShadowOffset(FVector2D(1.0f, 1.5f))
                                    .ShadowColorAndOpacity(SoftShadowColor)
                                    .WrapTextAt(395.0f)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ObjectiveText : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(11.5f))
                                    .ColorAndOpacity(BoneWhite)
                                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                                    .ShadowColorAndOpacity(SoftShadowColor)
                                    .WrapTextAt(395.0f)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().StatusLine : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(11.5f))
                                    .ColorAndOpacity(MintHighlight)
                                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                                    .ShadowColorAndOpacity(SoftShadowColor)
                                    .WrapTextAt(395.0f)
                                    .Visibility_Lambda([this]() {
                                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().ToastText.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed;
                                    })
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ToastText : FText::GetEmpty(); })
                                ]
                            ]
                        ]
                    ]
                ]

                // Top-Right Compact Bag Summary with subtle dark scrim
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.0f, 54.0f, 28.0f, 0.0f)
                [
                    SNew(SBorder)
                    .BorderImage(&PromptGradientBrush)
                    .Padding(FMargin(16.0f, 6.0f, 12.0f, 6.0f))
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 7.0f, 0.0f)
                            [
                                SNew(SBox).WidthOverride(16.0f).HeightOverride(16.0f)
                                [
                                    SNew(SImage).Image(&BagIconBrush).ColorAndOpacity(WarmAmber)
                                ]
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(12.0f))
                                .ColorAndOpacity(BoneWhite)
                                .ShadowOffset(FVector2D(1.0f, 1.0f))
                                .ShadowColorAndOpacity(SoftShadowColor)
                                .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PerfAndSlotsText : FText::GetEmpty(); })
                            ]
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, 4.0f, 0.0f, 0.0f)
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(11.0f))
                            .ColorAndOpacity(MutedSage)
                            .ShadowOffset(FVector2D(1.0f, 1.0f))
                            .ShadowColorAndOpacity(SoftShadowColor)
                            .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().InventoryLineText : FText::GetEmpty(); })
                        ]
                    ]
                ]

                // Bottom-Left RDR2-Style 5 Circular Core Status Rings
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28.0f, 0.0f, 0.0f, 24.0f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
                        [
                            MakeCoreRingWidget(&CoreBackBrush, &CoreRingBrushes[0], &HealthIconBrush,
                                TAttribute<FSlateColor>::CreateLambda([this]() {
                                    const float F = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HealthFrac : 1.0f;
                                    return F < 0.28f ? FSlateColor(FLinearColor(0.95f, 0.25f, 0.22f)) : FSlateColor(FLinearColor(0.92f, 0.34f, 0.28f));
                                }),
                                TAttribute<FText>::CreateLambda([this]() {
                                    const float F = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HealthFrac : 1.0f;
                                    return FText::FromString(FString::Printf(TEXT("%.0f"), F * 100.0f));
                                }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
                        [
                            MakeCoreRingWidget(&CoreBackBrush, &CoreRingBrushes[1], &StaminaIconBrush,
                                FSlateColor(FLinearColor(0.36f, 0.84f, 0.56f)),
                                TAttribute<FText>::CreateLambda([this]() {
                                    const float F = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().StaminaFrac : 1.0f;
                                    return FText::FromString(FString::Printf(TEXT("%.0f"), F * 100.0f));
                                }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
                        [
                            MakeCoreRingWidget(&CoreBackBrush, &CoreRingBrushes[2], &HungerIconBrush,
                                FSlateColor(FLinearColor(0.92f, 0.68f, 0.28f)),
                                TAttribute<FText>::CreateLambda([this]() {
                                    const float F = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HungerFrac : 1.0f;
                                    return FText::FromString(FString::Printf(TEXT("%.0f%%"), F * 100.0f));
                                }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
                        [
                            MakeCoreRingWidget(&CoreBackBrush, &CoreRingBrushes[3], &ThirstIconBrush,
                                FSlateColor(FLinearColor(0.34f, 0.74f, 0.94f)),
                                TAttribute<FText>::CreateLambda([this]() {
                                    const float F = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ThirstFrac : 1.0f;
                                    return FText::FromString(FString::Printf(TEXT("%.0f%%"), F * 100.0f));
                                }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            MakeCoreRingWidget(&CoreBackBrush, &CoreRingBrushes[4], &TempIconBrush,
                                FSlateColor(FLinearColor(0.94f, 0.52f, 0.28f)),
                                TAttribute<FText>::CreateLambda([this]() {
                                    return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().BodyTempText : FText::GetEmpty();
                                }))
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(4.0f, 5.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(10.5f))
                        .ColorAndOpacity(FLinearColor(0.98f, 0.48f, 0.36f))
                        .ShadowOffset(FVector2D(1.0f, 1.0f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .Visibility_Lambda([this]() {
                            return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().AfflictionText.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().AfflictionText : FText::GetEmpty(); })
                    ]
                ]

                // Bottom-Center 6 Glass Hotbar Slots (+ Contextual Build Hint ONLY when building)
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 20.0f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 6.0f)
                    [
                        SNew(SBorder)
                        .BorderImage(&PromptGradientBrush)
                        .Padding(FMargin(24.0f, 4.0f))
                        .Visibility_Lambda([this]() {
                            return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bBuildPreviewActive) ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(11.5f))
                            .ColorAndOpacity(WarmAmber)
                            .ShadowOffset(FVector2D(1.0f, 1.0f))
                            .ShadowColorAndOpacity(SoftShadowColor)
                            .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().BuildBarText : FText::GetEmpty(); })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [
                        HotbarBox
                    ]
                ]

                // Center Crisp Reticle & Contextual Interact Pill
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [
                        SNew(SBox).WidthOverride(22.0f).HeightOverride(22.0f)
                        [
                            SNew(SImage)
                            .Image_Lambda([this]() -> const FSlateBrush* {
                                const bool bHasPrompt = OwnerHud.IsValid() && !OwnerHud->GetSnapshot().ContextPrompt.IsEmpty();
                                return bHasPrompt ? &ReticleInteractBrush : &ReticleBrush;
                            })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 20.0f, 0.0f, 0.0f)
                    [
                        SNew(SBorder)
                        .BorderImage(&PromptGradientBrush)
                        .Padding(FMargin(28.0f, 6.0f))
                        .Visibility_Lambda([this]() {
                            return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().ContextPrompt.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(13.5f))
                            .ColorAndOpacity(WarmAmber)
                            .ShadowOffset(FVector2D(1.0f, 1.0f))
                            .ShadowColorAndOpacity(SoftShadowColor)
                            .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ContextPrompt : FText::GetEmpty(); })
                        ]
                    ]
                ]

                // Hand-Drawn 2K Topographical Parchment Map ([M]) + Smooth Bilinear Cloud Fog + Rotated Player Arrow
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(&SlotFrameBrush)
                    .Padding(FMargin(14.0f, 12.0f))
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowMap) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                        [
                            SNew(SBox).WidthOverride(600.0f).HeightOverride(600.0f)
                            [
                                SNew(SOverlay)
                                + SOverlay::Slot()
                                [
                                    SNew(SImage).Image(&ValleyMapBrush)
                                ]
                                + SOverlay::Slot()
                                [
                                    SNew(SImage).Image(&FogOfWarBrush)
                                ]
                                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                                .Padding(TAttribute<FMargin>::CreateLambda([this]() {
                                    const FVector2D P = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PlayerMapNormPos : FVector2D(0.5f, 0.7f);
                                    return FMargin(P.X * 600.0f - 13.0f, P.Y * 600.0f - 13.0f, 0.0f, 0.0f);
                                }))
                                [
                                    SNew(SBox).WidthOverride(26.0f).HeightOverride(26.0f)
                                    .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                                    .RenderTransform_Lambda([this]() {
                                        const float Deg = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PlayerMapArrowDeg : 0.0f;
                                        return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Deg))));
                                    })
                                    [
                                        SNew(SImage)
                                        .Image(&PlayerArrowBrush)
                                        .ColorAndOpacity(WarmAmber)
                                    ]
                                ]
                            ]
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 8.0f, 0.0f, 2.0f)
                        [
                            SNew(SBorder)
                            .BorderImage(&PromptGradientBrush)
                            .Padding(FMargin(24.0f, 5.0f))
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(11.0f))
                                .ColorAndOpacity(BoneWhite)
                                .ShadowOffset(FVector2D(1.0f, 1.0f))
                                .ShadowColorAndOpacity(SoftShadowColor)
                                .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().MapLegendText : FText::GetEmpty(); })
                            ]
                        ]
                    ]
                ]

                // Field Journal & Archives Overlay ([J])
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(28.0f)
                [
                    SNew(SBorder)
                    .BorderImage(&SlotFrameBrush)
                    .Padding(FMargin(24.0f, 20.0f))
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowJournal) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.5f))
                        .ColorAndOpacity(BoneWhite)
                        .ShadowOffset(FVector2D(1.0f, 1.0f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .WrapTextAt(430.0f)
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().JournalAndArchivesText : FText::GetEmpty(); })
                    ]
                ]
            ]

            // ==================== LAYER 2: LIVE-3D CINEMATIC MAIN MENU ====================
            + SOverlay::Slot()
            [
                SNew(SOverlay)
                .Visibility_Lambda([this]() {
                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowMainMenu) ? EVisibility::Visible : EVisibility::Collapsed;
                })
                + SOverlay::Slot()
                [
                    SNew(SImage).Image(&MenuVignetteBrush)
                ]
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(92.0f, 0.0f, 0.0f, 0.0f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.0f))
                        .ColorAndOpacity(WarmAmber)
                        .ShadowOffset(FVector2D(1.0f, 1.0f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .Text(FText::FromString(TEXT("RECLAIMED FRONTIER   ·   河谷垂直切片")))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 8.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeSerifFont(52.0f))
                        .ColorAndOpacity(BoneWhite)
                        .ShadowOffset(FVector2D(2.0f, 3.0f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .Text(FText::FromString(TEXT("重 生 荒 野")))
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 0.0f, 0.0f, 24.0f)
                    [
                        SNew(SBox).WidthOverride(340.0f).HeightOverride(4.0f)
                        [
                            SNew(SImage).Image(&DividerBrush).ColorAndOpacity(WarmAmber)
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("开始新旅程（标准生存）")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickStartStandard(); return FReply::Handled(); }),
                            true, true, false)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("铁人模式（硬核单档）")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickStartIronman(); return FReply::Handled(); }),
                            true, false, true)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("继续庇护所存档")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickContinue(); return FReply::Handled(); }),
                            TAttribute<bool>::CreateLambda([this]() { return OwnerHud.IsValid() && OwnerHud->GetSnapshot().bHasCheckpoint; }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("画质与帧率设置")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickToggleSettings(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("退出桌面")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickQuitGame(); return FReply::Handled(); }))
                    ]
                ]
            ]

            // ==================== LAYER 3: PAUSE OVERLAY (ESC) ====================
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                SNew(SBorder)
                .BorderImage(&SlotFrameBrush)
                .Padding(FMargin(36.0f, 30.0f))
                .Visibility_Lambda([this]() {
                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowPauseMenu) ? EVisibility::Visible : EVisibility::Collapsed;
                })
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(24.0f))
                        .ColorAndOpacity(BoneWhite)
                        .ShadowOffset(FVector2D(1.0f, 1.5f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .Text(FText::FromString(TEXT("休 整 暂 停")))
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 16.0f)
                    [
                        SNew(SBox).WidthOverride(240.0f).HeightOverride(3.0f)
                        [
                            SNew(SImage).Image(&DividerBrush).ColorAndOpacity(WarmAmber)
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("继续求生 (Esc)")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickResume(); return FReply::Handled(); }),
                            true, true, false)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("保存庇护所检查点")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickSaveGame(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("画质与帧率设置")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickToggleSettings(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("返回主菜单")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickReturnMainMenu(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("退出游戏")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickQuitGame(); return FReply::Handled(); }))
                    ]
                ]
            ]

            // ==================== LAYER 4: GRAPHICS SETTINGS CARD ====================
            + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 88.0f, 0.0f)
            [
                SNew(SBorder)
                .BorderImage(&SlotFrameBrush)
                .Padding(FMargin(30.0f, 24.0f))
                .Visibility_Lambda([this]() {
                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowSettings) ? EVisibility::Visible : EVisibility::Collapsed;
                })
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(18.0f))
                        .ColorAndOpacity(WarmAmber)
                        .Text(FText::FromString(TEXT("图形与性能设置")))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(12.5f))
                        .ColorAndOpacity(BoneWhite)
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().GraphicsSummaryText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("切换画质预设（低 / 中 / 高 / 影视）")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickCycleQuality(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("切换帧率上限（30 / 60 / 120 FPS）")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickCycleFps(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("切换屏幕分辨率（1080P / 2K 2560×1440）")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickCycleResolution(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("关闭设置面板")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickToggleSettings(); return FReply::Handled(); }))
                    ]
                ]
            ]
        ];
    }

private:
    TWeakObjectPtr<AReclaimedFrontierHUD> OwnerHud;

    FSlateBrush MenuVignetteBrush;
    FSlateBrush EdgeVignetteBrush;
    FSlateBrush CompassBarBrush;
    FSlateBrush BarTrackBrush;
    FSlateBrush BarFillBrush;
    FSlateBrush SlotFrameBrush;
    FSlateBrush SlotSelectedBrush;
    FSlateBrush PanelGradientBrush;
    FSlateBrush PromptGradientBrush;
    FSlateBrush DividerBrush;
    FSlateBrush ValleyMapBrush;
    FSlateBrush FogOfWarBrush;
    FSlateBrush PlayerArrowBrush;
    FSlateBrush MapPinBrush;
    FSlateBrush CoreBackBrush;
    FSlateBrush CoreRingBrushes[5];
    FSlateBrush HotbarItemBrushes[6];
    FSlateBrush ReticleBrush;
    FSlateBrush ReticleInteractBrush;
    FSlateBrush HealthIconBrush;
    FSlateBrush StaminaIconBrush;
    FSlateBrush HungerIconBrush;
    FSlateBrush ThirstIconBrush;
    FSlateBrush TempIconBrush;
    FSlateBrush BagIconBrush;
};

AReclaimedFrontierHUD::AReclaimedFrontierHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    MapCellColors.Init(FLinearColor(0.24f, 0.20f, 0.14f, 0.35f), 400);
    MapCellGlyphs.Init(FText::GetEmpty(), 400);
}

UTexture2D* AReclaimedFrontierHUD::LoadUiTexture(const TCHAR* AssetPath)
{
    FString ObjStr(AssetPath);
    FString PkgName = ObjStr;
    int32 DotIdx = INDEX_NONE;
    if (PkgName.FindChar(TEXT('.'), DotIdx))
    {
        PkgName.LeftInline(DotIdx);
    }
    if (!FPackageName::DoesPackageExist(PkgName))
    {
        return nullptr;
    }
    if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, AssetPath))
    {
        LoadedUiTextures.AddUnique(Tex);
        return Tex;
    }
    return nullptr;
}

void AReclaimedFrontierHUD::BeginPlay()
{
    Super::BeginPlay();
    if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
    {
        QualityLevel = FMath::Clamp(GUS->GetOverallScalabilityLevel(), 0, 3);
        const float Limit = GUS->GetFrameRateLimit();
        FpsCap = (Limit >= 100.0f) ? 120 : ((Limit >= 45.0f || Limit <= 0.0f) ? 60 : 30);
        ResIndex = (GUS->GetScreenResolution().X <= 1920) ? 0 : 1;
    }

    // Dynamic 256x256 bilinear cloud fog-of-war texture over hand-drawn map
    FogOfWarTexture = UTexture2D::CreateTransient(256, 256, PF_B8G8R8A8);
    if (FogOfWarTexture)
    {
        FogOfWarTexture->SRGB = true;
        FogOfWarTexture->Filter = TF_Bilinear;
        FogOfWarTexture->LODGroup = TEXTUREGROUP_UI;
        TArray<FColor> InitPixels;
        InitPixels.Init(FColor(44, 36, 25, 200), 256 * 256);
        if (FTexturePlatformData* PlatformData = FogOfWarTexture->GetPlatformData(); PlatformData && PlatformData->Mips.Num() > 0)
        {
            if (void* Dest = PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE))
            {
                FMemory::Memcpy(Dest, InitPixels.GetData(), InitPixels.Num() * sizeof(FColor));
            }
            PlatformData->Mips[0].BulkData.Unlock();
            FogOfWarTexture->UpdateResource();
        }
    }

    // 5 Dynamic Radial Ring Material Instances (Health, Stamina, Hunger, Thirst, BodyTemp)
    CoreRingMids.Reset();
    if (UMaterialInterface* RingMaster = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Assets/Materials/M_UI_RadialRing.M_UI_RadialRing")))
    {
        for (int32 r = 0; r < 5; ++r)
        {
            UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(RingMaster, this);
            if (Mid)
            {
                Mid->SetScalarParameterValue(TEXT("Progress"), 1.0f);
            }
            CoreRingMids.Add(Mid);
        }
    }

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

void AReclaimedFrontierHUD::ForceShowcaseState(bool bInMainMenu, bool bInHud, bool bInMap)
{
    bShowcaseOverride = true;
    bShowcaseMainMenu = bInMainMenu;
    bShowcaseHud = bInHud;
    bShowMap = bInMap;
    bShowJournal = false;
    bShowSettings = false;
    RefreshSnapshot();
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

void AReclaimedFrontierHUD::ToggleDebugOverlay()
{
    bShowDebug = !bShowDebug;
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickStartStandard()
{
    bShowSettings = false;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
        GM->StartNewGame(false);
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickStartIronman()
{
    bShowSettings = false;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
        GM->StartNewGame(true);
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickContinue()
{
    bShowSettings = false;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
        GM->ContinueFromSave();
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickResume()
{
    bShowSettings = false;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
        GM->TogglePauseMenu();
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickSaveGame()
{
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
        GM->SaveCheckpointToDisk();
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickReturnMainMenu()
{
    bShowSettings = false;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
        GM->ReturnToMainMenu();
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickToggleSettings()
{
    bShowSettings = !bShowSettings;
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickCycleQuality()
{
    QualityLevel = (QualityLevel + 1) % 4;
    if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
    {
        GUS->SetOverallScalabilityLevel(QualityLevel);
        GUS->ApplySettings(false);
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickCycleFps()
{
    FpsCap = (FpsCap == 30) ? 60 : ((FpsCap == 60) ? 120 : 30);
    if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
    {
        GUS->SetFrameRateLimit(static_cast<float>(FpsCap));
        GUS->ApplySettings(false);
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickCycleResolution()
{
    ResIndex = (ResIndex + 1) % 2;
    const FIntPoint NewRes = (ResIndex == 0) ? FIntPoint(1920, 1080) : FIntPoint(2560, 1440);
    if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
    {
        GUS->SetScreenResolution(NewRes);
        GUS->ApplyResolutionSettings(false);
    }
    RefreshSnapshot();
}

UMaterialInstanceDynamic* AReclaimedFrontierHUD::GetCoreRingMid(int32 Index) const
{
    return CoreRingMids.IsValidIndex(Index) ? CoreRingMids[Index].Get() : nullptr;
}

void AReclaimedFrontierHUD::OnClickQuitGame()
{
    FPlatformMisc::RequestExit(false);
}

FSlateColor AReclaimedFrontierHUD::GetMapCellColor(int32 TileIndex) const
{
    if (TileIndex >= 0 && TileIndex < MapCellColors.Num())
    {
        return FSlateColor(MapCellColors[TileIndex]);
    }
    return FSlateColor(FLinearColor(0.24f, 0.20f, 0.14f, 0.35f));
}

FText AReclaimedFrontierHUD::GetMapCellGlyph(int32 TileIndex) const
{
    if (TileIndex >= 0 && TileIndex < MapCellGlyphs.Num())
    {
        return MapCellGlyphs[TileIndex];
    }
    return FText::GetEmpty();
}

FSlateColor AReclaimedFrontierHUD::GetEdgeVignetteTint() const
{
    if (Snapshot.DangerVignetteFrac > 0.05f)
    {
        return FSlateColor(FLinearColor(0.76f, 0.14f, 0.12f, 0.48f * Snapshot.DangerVignetteFrac));
    }
    if (Snapshot.ColdVignetteFrac > 0.05f)
    {
        return FSlateColor(FLinearColor(0.40f, 0.72f, 0.96f, 0.42f * Snapshot.ColdVignetteFrac));
    }
    if (Snapshot.WetVignetteFrac > 0.15f)
    {
        return FSlateColor(FLinearColor(0.45f, 0.56f, 0.64f, 0.24f * Snapshot.WetVignetteFrac));
    }
    return FSlateColor(FLinearColor(0.03f, 0.04f, 0.04f, 0.22f));
}

void AReclaimedFrontierHUD::RefreshSnapshot()
{
    AReclaimedFrontierGameMode* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
    if (!GM || !GM->GetSession()) return;

    const ERFUiMode Mode = GM->GetUiMode();
    Snapshot.bShowMainMenu = bShowcaseOverride ? bShowcaseMainMenu : (Mode == ERFUiMode::MainMenu);
    Snapshot.bShowPauseMenu = (!bShowcaseOverride) && (Mode == ERFUiMode::Paused);
    Snapshot.bShowHud = bShowcaseOverride ? bShowcaseHud : (Mode == ERFUiMode::Playing);
    Snapshot.bShowSettings = (!bShowcaseOverride) && bShowSettings && (Mode == ERFUiMode::MainMenu || Mode == ERFUiMode::Paused);
    Snapshot.bShowMap = Snapshot.bShowHud && bShowMap;
    Snapshot.bShowJournal = Snapshot.bShowHud && bShowJournal;
    Snapshot.bShowDebug = Snapshot.bShowHud && bShowDebug;
    Snapshot.bHasCheckpoint = GM->HasCheckpointOnDisk();

    const TCHAR* QualNames[4] = { TEXT("低"), TEXT("中"), TEXT("高 (推荐)"), TEXT("影视") };
    const TCHAR* ResNames[2] = { TEXT("1920×1080 (1080P)"), TEXT("2560×1440 (原生 2K)") };
    Snapshot.GraphicsSummaryText = FText::FromString(FString::Printf(
        TEXT("预设：%s | 上限：%d FPS\n分辨率：%s\nLumen GI · 虚拟阴影 · Nanite · TSR"),
        QualNames[FMath::Clamp(QualityLevel, 0, 3)], FpsCap, ResNames[FMath::Clamp(ResIndex, 0, 1)]));

    const auto* Session = GM->GetSession();
    const auto& Aw = Session->GetAwakener();
    const auto& Vt = Aw.vitals;

    FString CompassStr = TEXT("W  ·  NW  ·  N  ·  NE  ·  E");
    if (APlayerController* PC = GetOwningPlayerController())
    {
        const float Yaw = FMath::Fmod(PC->GetControlRotation().Yaw + 360.0f, 360.0f);
        const TCHAR* DirLabel = TEXT("东 E");
        if (Yaw >= 337.5f || Yaw < 22.5f) DirLabel = TEXT("东 E");
        else if (Yaw < 67.5f) DirLabel = TEXT("东南 SE");
        else if (Yaw < 112.5f) DirLabel = TEXT("南 S · 南岸密林");
        else if (Yaw < 157.5f) DirLabel = TEXT("西南 SW");
        else if (Yaw < 202.5f) DirLabel = TEXT("西 W · 林地瞭望塔");
        else if (Yaw < 247.5f) DirLabel = TEXT("西北 NW");
        else if (Yaw < 292.5f) DirLabel = TEXT("北 N · 断桥与北岸");
        else DirLabel = TEXT("东北 NE");
        CompassStr = FString::Printf(TEXT("%s (%.0f°)   ·   C 休眠舱 · W 瞭望塔 · B 断桥"), DirLabel, Yaw);
    }
    Snapshot.CompassText = FText::FromString(CompassStr);

    FString ObjStr = TEXT("探索河谷南岸 · 寻找生火与庇护所");
    for (const auto& M : Session->GetRegistry().milestones)
    {
        if (!Session->HasMilestone(M.id))
        {
            ObjStr = FString::Printf(TEXT("%s — %s"), UTF8_TO_TCHAR(M.title.c_str()), UTF8_TO_TCHAR(M.note.c_str()));
            break;
        }
    }
    if (Session->HasMilestone("M06_WATCHTOWER"))
    {
        ObjStr = Session->HasCrossedBridge()
            ? TEXT("自由沙盒：跨越坍塌公路桥，营建北岸锻造工坊")
            : TEXT("指引达标：前往正北坍塌公路桥搭设木跳板跨岸");
    }
    Snapshot.ObjectiveText = FText::FromString(ObjStr);

    const float DayLen = FMath::Max(60.0f, Session->GetRegistry().tuning.dayLengthRealMinutes * 60.0f);
    const int32 DayNum = static_cast<int32>(Session->GetGameTimeSeconds() / DayLen) + 1;
    const TCHAR* WName = Session->GetWeather() == ReclaimedFrontier::WeatherType::Rain ? TEXT("阴雨")
        : (Session->GetWeather() == ReclaimedFrontier::WeatherType::Fog ? TEXT("谷雾")
        : (Session->GetWeather() == ReclaimedFrontier::WeatherType::ColdSnap ? TEXT("寒潮") : TEXT("晴朗")));
    Snapshot.StatusLine = FText::FromString(FString::Printf(
        TEXT("第 %d 日 · %s  |  %s  ·  %.1f°C  |  舒适度 Lv.%d"),
        DayNum, Session->IsNight() ? TEXT("夜") : TEXT("昼"), WName,
        Session->GetAmbientTempC(), Session->GetCurrentShelterComfort()));
    Snapshot.ToastText = FText::FromString(GM->GetLastToast());

    Snapshot.HealthFrac   = FMath::Clamp(Vt.health / FMath::Max(1.0f, Vt.maxHealth), 0.0f, 1.0f);
    Snapshot.StaminaFrac  = FMath::Clamp(Vt.stamina / FMath::Max(1.0f, Vt.maxStamina), 0.0f, 1.0f);
    Snapshot.HungerFrac   = FMath::Clamp(Vt.hunger / 100.0f, 0.0f, 1.0f);
    Snapshot.ThirstFrac   = FMath::Clamp(Vt.thirst / 100.0f, 0.0f, 1.0f);
    Snapshot.BodyTempFrac = FMath::Clamp((Vt.bodyTempC - 33.0f) / 6.0f, 0.0f, 1.0f);
    Snapshot.BodyTempText = FText::FromString(FString::Printf(TEXT("%.1f°"), Vt.bodyTempC));

    if (CoreRingMids.Num() == 5)
    {
        const float RingVals[5] = { Snapshot.HealthFrac, Snapshot.StaminaFrac, Snapshot.HungerFrac, Snapshot.ThirstFrac, Snapshot.BodyTempFrac };
        const FLinearColor RingColors[5] = {
            Snapshot.HealthFrac < 0.28f ? FLinearColor(0.95f, 0.20f, 0.18f) : FLinearColor(0.90f, 0.30f, 0.26f),
            FLinearColor(0.32f, 0.80f, 0.52f),
            Snapshot.HungerFrac < 0.25f ? FLinearColor(0.95f, 0.35f, 0.20f) : FLinearColor(0.90f, 0.64f, 0.24f),
            Snapshot.ThirstFrac < 0.25f ? FLinearColor(0.95f, 0.35f, 0.20f) : FLinearColor(0.30f, 0.70f, 0.92f),
            FLinearColor(0.92f, 0.48f, 0.26f)
        };
        for (int32 r = 0; r < 5; ++r)
        {
            if (CoreRingMids[r])
            {
                CoreRingMids[r]->SetScalarParameterValue(TEXT("Progress"), RingVals[r]);
                CoreRingMids[r]->SetVectorParameterValue(TEXT("RingColor"), RingColors[r]);
            }
        }
    }

    bool bHasCold = false;
    bool bHasBleed = false;
    bool bHasWet = false;
    FString AffStr;
    for (auto Aff : Aw.afflictions)
    {
        if (Aff == ReclaimedFrontier::AfflictionType::Wet) { AffStr += TEXT("潮湿 · 烤火晾干  "); bHasWet = true; }
        else if (Aff == ReclaimedFrontier::AfflictionType::Hypothermia) { AffStr += TEXT("失温 · 饮姜汤与烤火  "); bHasCold = true; }
        else if (Aff == ReclaimedFrontier::AfflictionType::Bleeding) { AffStr += TEXT("流血 · 按 4 绷带  "); bHasBleed = true; }
        else if (Aff == ReclaimedFrontier::AfflictionType::Fracture) { AffStr += TEXT("骨折 · 按 5 夹板  "); }
        else if (Aff == ReclaimedFrontier::AfflictionType::Infection) { AffStr += TEXT("感染 · 按 4 绷带或 6 热茶  "); }
    }
    Snapshot.AfflictionText = FText::FromString(AffStr);
    Snapshot.ColdVignetteFrac = bHasCold ? 1.0f : FMath::Clamp((35.5f - Vt.bodyTempC) / 2.5f, 0.0f, 1.0f);
    Snapshot.DangerVignetteFrac = bHasBleed ? 1.0f : FMath::Clamp((38.0f - Vt.health) / 38.0f, 0.0f, 1.0f);
    Snapshot.WetVignetteFrac = bHasWet ? 1.0f : FMath::Clamp(Vt.wetProgressSec / 45.0f, 0.0f, 1.0f);

    FString WellStr;
    if (Vt.wellFedActive) WellStr += TEXT(" · 饱腹振奋");
    if (Vt.wellRestedRemainingSec > 0.0f) WellStr += FString::Printf(TEXT(" · 安睡 Lv.%d"), Vt.wellRestedComfortLevel);
    Snapshot.VitalsText = FText::FromString(FString::Printf(
        TEXT("%.1f°C · 生命 %.0f%s"), Vt.bodyTempC, Vt.health, *WellStr));

    AReclaimedFrontierCharacter* Ch = Cast<AReclaimedFrontierCharacter>(GetOwningPawn());
    Snapshot.ContextPrompt = FText::FromString(Ch ? Ch->GetContextPrompt() : TEXT(""));
    Snapshot.ActiveHotbarSlot = Ch ? Ch->GetActiveHotbarSlot() : 0;
    Snapshot.bBuildPreviewActive = Ch && Ch->IsBuildPreviewActive();
    const FString BpDisplay = Ch ? GetBlueprintDisplayName(Ch->GetActiveBlueprintId()) : TEXT("石圈篝火");
    Snapshot.BuildBarText = FText::FromString(FString::Printf(
        TEXT("建造预览：%s   [左键/G] 放置  ·  [B] 切换蓝图  ·  [右键] 收起  ·  [X] 原价拆解"),
        *BpDisplay));

    static const char* HotbarIds[6] = {
        "food_cooked_meat", "mat_berry", "food_clean_water", "med_bandage", "med_splint", "stew_ginger_meat"
    };
    static const TCHAR* HotbarLabels[6] = {
        TEXT("烤肉"), TEXT("浆果"), TEXT("饮水"), TEXT("绷带"), TEXT("夹板"), TEXT("姜汤")
    };
    for (int32 i = 0; i < 6; ++i)
    {
        Snapshot.HotbarItemNames[i] = FText::FromString(HotbarLabels[i]);
        Snapshot.HotbarCounts[i] = Session->GetItemCount(HotbarIds[i]);
    }

    int32 UsedSlots = 0;
    for (const auto& S : Aw.slots) if (S.occupied) ++UsedSlots;
    if (Snapshot.bShowDebug)
    {
        Snapshot.PerfAndSlotsText = FText::FromString(FString::Printf(
            TEXT("%.0f FPS (%.1f ms) · 模拟 %.2f ms · 坐标 (%.0f, %.0f) · 负重 %d/%d"),
            SmoothedFps, 1000.0f / FMath::Max(1.0f, SmoothedFps), GM->GetLatestTickMs(), Aw.position.x, Aw.position.y, UsedSlots, Aw.slotCount));
    }
    else
    {
        Snapshot.PerfAndSlotsText = FText::FromString(FString::Printf(
            TEXT("行囊 %d / %d 格"), UsedSlots, Aw.slotCount));
    }
    Snapshot.InventoryLineText = FText::FromString(FString::Printf(
        TEXT("木 %d · 枝 %d · 石 %d · 铁 %d · 革 %d · 肉 %d · 篷 %d"),
        Session->GetItemCount("mat_log"),
        Session->GetItemCount("mat_stick"),
        Session->GetItemCount("mat_stone"),
        Session->GetItemCount("proc_iron_ingot"),
        Session->GetItemCount("proc_leather"),
        Session->GetItemCount("mat_raw_meat"),
        Session->GetItemCount("relic_waterproof_tarp")));

    if (Snapshot.bShowMap)
    {
        const auto& Cart = Session->GetCartography();
        const int32 GridW = FMath::Max(1, Cart.gridWidth);
        const int32 GridH = FMath::Max(1, Cart.gridHeight);
        const float Extent = FMath::Max(1.0f, Cart.worldExtentMeters);
        const float Half = Extent * 0.5f;

        // World (Xm, Ym) -> Hand-drawn UV (U left->right East, V top->bottom North->South)
        Snapshot.PlayerMapNormPos = FVector2D(
            FMath::Clamp((Aw.position.x + Half) / Extent, 0.02f, 0.98f),
            FMath::Clamp((Half - Aw.position.y) / Extent, 0.02f, 0.98f));
        if (APlayerController* PC = GetOwningPlayerController())
        {
            Snapshot.PlayerMapArrowDeg = 90.0f - PC->GetControlRotation().Yaw;
        }

        Snapshot.MarkerMapNormPositions.Reset();
        for (const auto& M : Cart.markers)
        {
            Snapshot.MarkerMapNormPositions.Add(FVector2D(
                FMath::Clamp((M.position.x + Half) / Extent, 0.02f, 0.98f),
                FMath::Clamp((Half - M.position.y) / Extent, 0.02f, 0.98f)));
        }

        // Hash revealed tiles to update smooth 256x256 cloud fog-of-war only when changed
        uint64 Hash = 14695981039346656037ULL;
        int32 RevealedCount = 0;
        for (size_t i = 0; i < Cart.revealedTiles.size(); ++i)
        {
            const uint8 b = Cart.revealedTiles[i] ? 1 : 0;
            RevealedCount += b;
            Hash ^= b;
            Hash *= 1099511628211ULL;
        }
        if (FogOfWarTexture && Hash != LastRevealedHash)
        {
            LastRevealedHash = Hash;
            auto SampleRevealed = [&](int32 Tx, int32 Ty) -> float {
                const int32 CX = FMath::Clamp(Tx, 0, GridW - 1);
                const int32 CY = FMath::Clamp(Ty, 0, GridH - 1);
                const int32 Idx = CY * GridW + CX;
                return (Idx >= 0 && Idx < static_cast<int32>(Cart.revealedTiles.size()) && Cart.revealedTiles[static_cast<size_t>(Idx)]) ? 1.0f : 0.0f;
            };

            constexpr int32 FogW = 256;
            TArray<FColor> Pixels;
            Pixels.SetNumUninitialized(FogW * FogW);
            for (int32 py = 0; py < FogW; ++py)
            {
                const float V = (static_cast<float>(py) + 0.5f) / FogW;
                const float TyF = (1.0f - V) * GridH - 0.5f;
                const int32 Ty0 = FMath::FloorToInt(TyF);
                const float Fy = TyF - Ty0;
                for (int32 px = 0; px < FogW; ++px)
                {
                    const float U = (static_cast<float>(px) + 0.5f) / FogW;
                    const float TxF = U * GridW - 0.5f;
                    const int32 Tx0 = FMath::FloorToInt(TxF);
                    const float Fx = TxF - Tx0;

                    const float R00 = SampleRevealed(Tx0, Ty0);
                    const float R10 = SampleRevealed(Tx0 + 1, Ty0);
                    const float R01 = SampleRevealed(Tx0, Ty0 + 1);
                    const float R11 = SampleRevealed(Tx0 + 1, Ty0 + 1);
                    const float Bilinear = FMath::Lerp(FMath::Lerp(R00, R10, Fx), FMath::Lerp(R01, R11, Fx), Fy);

                    const float CloudWisp = 0.08f * FMath::Sin(U * 19.0f + FMath::Cos(V * 13.0f))
                                          + 0.05f * FMath::Cos(V * 27.0f - FMath::Sin(U * 17.0f));
                    const float ClearFactor = FMath::SmoothStep(0.24f, 0.78f, Bilinear + CloudWisp);
                    const uint8 FogAlpha = static_cast<uint8>(FMath::Clamp((1.0f - ClearFactor) * 162.0f, 0.0f, 255.0f));
                    Pixels[py * FogW + px] = FColor(62, 52, 40, FogAlpha);
                }
            }
            if (FTexturePlatformData* PlatformData = FogOfWarTexture->GetPlatformData(); PlatformData && PlatformData->Mips.Num() > 0)
            {
                if (void* Dest = PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE))
                {
                    FMemory::Memcpy(Dest, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
                }
                PlatformData->Mips[0].BulkData.Unlock();
                FogOfWarTexture->UpdateResource();
            }
        }

        const int32 TotalTiles = FMath::Max(1, GridW * GridH);
        Snapshot.MapLegendText = FText::FromString(FString::Printf(
            TEXT("已测绘 %.0f%% 河谷 · 琥珀箭头为当前位置与朝向 · 路标 %d 个   [M] 收起手图   [K] 打点标记"),
            100.0f * RevealedCount / TotalTiles, static_cast<int32>(Cart.markers.size())));
    }

    if (Snapshot.bShowJournal)
    {
        FString JStr = TEXT("求生手记\n");
        for (const auto& M : Session->GetRegistry().milestones)
        {
            const bool bDone = Session->HasMilestone(M.id);
            JStr += FString::Printf(TEXT("[%c] %s · %s\n"), bDone ? TEXT('✓') : TEXT(' '), UTF8_TO_TCHAR(M.title.c_str()), UTF8_TO_TCHAR(M.note.c_str()));
        }
        JStr += FString::Printf(TEXT("\n旧世档案 (%d / 8)\n"), static_cast<int32>(Session->GetDiscoveredArchives().size()));
        for (const auto& AId : Session->GetDiscoveredArchives())
        {
            for (const auto& ADef : Session->GetRegistry().archives)
            {
                if (ADef.id == AId)
                {
                    JStr += FString::Printf(TEXT("· [%s] %s\n"), UTF8_TO_TCHAR(ADef.location.c_str()), UTF8_TO_TCHAR(ADef.text.c_str()));
                }
            }
        }
        Snapshot.JournalAndArchivesText = FText::FromString(JStr);
    }
}
