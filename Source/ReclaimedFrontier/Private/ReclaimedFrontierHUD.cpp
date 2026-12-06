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

FString GetItemCategoryDisplayName(ReclaimedFrontier::ItemCategory Cat)
{
    switch (Cat)
    {
        case ReclaimedFrontier::ItemCategory::RawMaterial: return TEXT("基础素材");
        case ReclaimedFrontier::ItemCategory::Processed:   return TEXT("精炼制品");
        case ReclaimedFrontier::ItemCategory::Food:        return TEXT("野外食物");
        case ReclaimedFrontier::ItemCategory::Drink:       return TEXT("洁净饮水");
        case ReclaimedFrontier::ItemCategory::Stew:        return TEXT("营火料理");
        case ReclaimedFrontier::ItemCategory::Medical:     return TEXT("战地医疗");
        case ReclaimedFrontier::ItemCategory::Tool:        return TEXT("求生工具");
        case ReclaimedFrontier::ItemCategory::Weapon:      return TEXT("狩猎武器");
        case ReclaimedFrontier::ItemCategory::Ammo:        return TEXT("远程弹药");
        case ReclaimedFrontier::ItemCategory::Gear:        return TEXT("穿戴装备");
        case ReclaimedFrontier::ItemCategory::Relic:       return TEXT("旧世遗物");
        default: return TEXT("物品");
    }
}

FString MapItemIdToIconKey(const FString& ItemId)
{
    if (ItemId == TEXT("mat_log")) return TEXT("Log");
    if (ItemId == TEXT("mat_stick")) return TEXT("Stick");
    if (ItemId == TEXT("mat_stone") || ItemId == TEXT("mat_clay")) return TEXT("Stone");
    if (ItemId == TEXT("mat_vine")) return TEXT("Vine");
    if (ItemId == TEXT("mat_herb") || ItemId == TEXT("mat_seed_pack") || ItemId == TEXT("mat_ginger")) return TEXT("Herb");
    if (ItemId == TEXT("mat_berry")) return TEXT("Berry");
    if (ItemId == TEXT("mat_raw_meat")) return TEXT("RawMeat");
    if (ItemId == TEXT("mat_hide") || ItemId == TEXT("proc_tanned_hide") || ItemId == TEXT("gear_fur_coat")) return TEXT("Leather");
    if (ItemId == TEXT("mat_bone")) return TEXT("Bone");
    if (ItemId == TEXT("mat_iron_ore") || ItemId == TEXT("proc_charcoal")) return TEXT("IronOre");
    if (ItemId == TEXT("proc_rope")) return TEXT("Rope");
    if (ItemId == TEXT("proc_iron_ingot")) return TEXT("IronIngot");
    if (ItemId == TEXT("food_cooked_meat") || ItemId == TEXT("food_jerky") || ItemId == TEXT("food_tuber_roast")) return TEXT("CookedMeat");
    if (ItemId == TEXT("food_clean_water") || ItemId == TEXT("gear_waterskin")) return TEXT("Water");
    if (ItemId == TEXT("stew_ginger_meat") || ItemId == TEXT("stew_herb_tea") || ItemId == TEXT("tool_clay_pot")) return TEXT("Stew");
    if (ItemId == TEXT("med_bandage")) return TEXT("Bandage");
    if (ItemId == TEXT("med_splint")) return TEXT("Splint");
    if (ItemId == TEXT("tool_stone_axe")) return TEXT("StoneAxe");
    if (ItemId == TEXT("tool_fire_drill")) return TEXT("FireDrill");
    if (ItemId == TEXT("tool_torch")) return TEXT("Torch");
    if (ItemId == TEXT("wpn_wood_spear")) return TEXT("Spear");
    if (ItemId == TEXT("wpn_simple_bow")) return TEXT("Bow");
    if (ItemId == TEXT("ammo_bone_arrow")) return TEXT("Arrow");
    if (ItemId == TEXT("gear_grass_pack") || ItemId == TEXT("gear_leather_pack")) return TEXT("Pack");
    if (ItemId == TEXT("tool_iron_crowbar") || ItemId == TEXT("tool_iron_axe") || ItemId == TEXT("tool_iron_pick") || ItemId == TEXT("tool_alloy_saw_axe")) return TEXT("IronAxe");
    if (ItemId == TEXT("relic_waterproof_tarp")) return TEXT("Tarp");
    return TEXT("Campfire");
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

FString GetStationDisplayName(ReclaimedFrontier::CraftingStation St)
{
    switch (St)
    {
        case ReclaimedFrontier::CraftingStation::Hand: return TEXT("随身手制");
        case ReclaimedFrontier::CraftingStation::Campfire: return TEXT("篝火");
        case ReclaimedFrontier::CraftingStation::Workbench: return TEXT("木工台");
        case ReclaimedFrontier::CraftingStation::Hearth: return TEXT("石壁炉");
        case ReclaimedFrontier::CraftingStation::TanningRack: return TEXT("晒皮架");
        case ReclaimedFrontier::CraftingStation::DryingRack: return TEXT("晾肉架");
        case ReclaimedFrontier::CraftingStation::CharcoalKiln: return TEXT("炭窑");
        case ReclaimedFrontier::CraftingStation::ClayKiln: return TEXT("陶窑");
        case ReclaimedFrontier::CraftingStation::Smelter: return TEXT("熔炉");
        case ReclaimedFrontier::CraftingStation::Forge: return TEXT("锻造台");
        default: return TEXT("工作台");
    }
}

FString GetRecipeFriendlyTitle(const FString& RecipeId, const FString& FallbackName)
{
    static const TMap<FString, FString> Map = {
        { TEXT("rcp_rope"),         TEXT("编织草绳") },
        { TEXT("rcp_stone_axe"),    TEXT("原始石斧") },
        { TEXT("rcp_fire_drill"),   TEXT("钻木取火具") },
        { TEXT("rcp_wood_spear"),   TEXT("削尖木矛") },
        { TEXT("rcp_torch"),        TEXT("松脂火把") },
        { TEXT("rcp_grass_pack"),   TEXT("草编行囊 (+8格)") },
        { TEXT("rcp_bandage"),      TEXT("草药绷带") },
        { TEXT("rcp_splint"),       TEXT("应急木夹板") },
        { TEXT("rcp_cook_meat"),    TEXT("篝火烤肉") },
        { TEXT("rcp_roast_tuber"),  TEXT("炭烤块茎") },
        { TEXT("rcp_simple_bow"),   TEXT("简易猎弓") },
        { TEXT("rcp_bone_arrow"),   TEXT("骨簇猎箭 (×5)") },
        { TEXT("rcp_leather_pack"), TEXT("鞣革行囊 (+18格)") },
        { TEXT("rcp_fur_coat"),     TEXT("鞣制防寒衣") },
        { TEXT("rcp_waterskin"),    TEXT("兽皮水袋") },
        { TEXT("rcp_iron_crowbar"), TEXT("锻铁撬棍") },
        { TEXT("rcp_iron_axe"),     TEXT("锻铁伐木斧") },
        { TEXT("rcp_iron_pick"),    TEXT("锻铁采矿镐") },
        { TEXT("rcp_stew_ginger"),  TEXT("热姜肉汤 (抗寒)") },
        { TEXT("rcp_stew_tea"),     TEXT("草药热茶 (清感染)") }
    };
    if (const FString* F = Map.Find(RecipeId)) return *F;
    return FallbackName;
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

        TacticalCardBrush = LoadBrush(TEXT("/Game/Assets/UI/T_UI_TacticalCard.T_UI_TacticalCard"), FVector2D(512, 512));
        MinimapFrameBrush = LoadBrush(TEXT("/Game/Assets/UI/T_UI_MinimapFrame.T_UI_MinimapFrame"), FVector2D(512, 512));
        TacticalCardBrush.DrawAs = ESlateBrushDrawType::Box;
        TacticalCardBrush.Margin = FMargin(0.06f);

        static const TCHAR* IconKeys[27] = {
            TEXT("Arrow"), TEXT("Bandage"), TEXT("Berry"), TEXT("Bone"), TEXT("Bow"),
            TEXT("Campfire"), TEXT("CookedMeat"), TEXT("FireDrill"), TEXT("Herb"), TEXT("IronAxe"),
            TEXT("IronIngot"), TEXT("IronOre"), TEXT("Leather"), TEXT("Log"), TEXT("Pack"),
            TEXT("RawMeat"), TEXT("Rope"), TEXT("Spear"), TEXT("Splint"), TEXT("Stew"),
            TEXT("Stick"), TEXT("Stone"), TEXT("StoneAxe"), TEXT("Tarp"), TEXT("Torch"),
            TEXT("Vine"), TEXT("Water")
        };
        for (const TCHAR* Key : IconKeys)
        {
            const FString AssetPath = FString::Printf(TEXT("/Game/Assets/UI/T_UI_Item_%s.T_UI_Item_%s"), Key, Key);
            ItemIconBrushes.Add(Key, LoadBrush(*AssetPath, FVector2D(256, 256)));
        }

        for (int32 r = 0; r < 5; ++r)
        {
            UMaterialInstanceDynamic* Mid = Hud ? Hud->GetCoreRingMid(r) : nullptr;
            CoreRingBrushes[r] = Mid ? MakeTextureBrush(Mid, FVector2D(54, 54)) : CoreBackBrush;
        }

        // 6 Frosted-Glass Hotbar Slots with 256x256 Photorealistic 3A Item Icons
        TSharedRef<SHorizontalBox> HotbarRow = SNew(SHorizontalBox);
        for (int32 SlotIdx = 0; SlotIdx < 6; ++SlotIdx)
        {
            HotbarRow->AddSlot().AutoWidth().Padding(4.0f, 0.0f)
            [
                SNew(SBox).WidthOverride(68.0f).HeightOverride(68.0f)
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
                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 0.0f, 2.0f)
                    [
                        SNew(SBox).WidthOverride(48.0f).HeightOverride(48.0f)
                        [
                            SNew(SImage)
                            .Image(&HotbarItemBrushes[SlotIdx])
                            .ColorAndOpacity_Lambda([this, SlotIdx]() {
                                const int32 Cnt = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().HotbarCounts[SlotIdx] : 0;
                                return Cnt > 0 ? FSlateColor(FLinearColor::White) : FSlateColor(FLinearColor(0.65f, 0.65f, 0.65f, 0.40f));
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
            .BlurStrength(7.0f)
            .BlurRadius(10)
            .CornerRadius(FVector4(8, 8, 8, 8))
            .Padding(FMargin(6.0f, 4.0f))
            [
                HotbarRow
            ];

        // 3B Categorized Craft Filter Bar (Concise Hardcore Tactical Tabs)
        static const TCHAR* CraftCatLabels[5] = { TEXT("全部"), TEXT("工具"), TEXT("武器"), TEXT("料理医疗"), TEXT("高级锻造") };
        TSharedRef<SHorizontalBox> CatTabRow = SNew(SHorizontalBox);
        for (int32 c = 0; c < 5; ++c)
        {
            CatTabRow->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
            [
                SNew(SButton)
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .OnClicked(FOnClicked::CreateLambda([this, c]() { if (OwnerHud.IsValid()) OwnerHud->OnClickCraftCategory(c); return FReply::Handled(); }))
                [
                    SNew(SBorder)
                    .BorderImage(WhiteBrush)
                    .BorderBackgroundColor_Lambda([this, c]() {
                        const bool bAct = OwnerHud.IsValid() && OwnerHud->GetSnapshot().CraftCategoryIdx == c;
                        return bAct ? FSlateColor(FLinearColor(0.30f, 0.22f, 0.10f, 0.96f)) : FSlateColor(FLinearColor(0.07f, 0.09f, 0.08f, 0.86f));
                    })
                    .Padding(FMargin(14.0f, 6.0f))
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(11.5f))
                        .ColorAndOpacity_Lambda([this, c]() {
                            const bool bAct = OwnerHud.IsValid() && OwnerHud->GetSnapshot().CraftCategoryIdx == c;
                            return bAct ? FSlateColor(WarmAmber) : FSlateColor(BoneWhite);
                        })
                        .Text(FText::FromString(CraftCatLabels[c]))
                    ]
                ]
            ];
        }

        // Left Column: 4x5 Visual 3A Icon Inventory Grid (20 cells, clean recess + durability bar)
        TSharedRef<SVerticalBox> InvGridBox = SNew(SVerticalBox);
        for (int32 row = 0; row < 5; ++row)
        {
            TSharedRef<SHorizontalBox> RowBox = SNew(SHorizontalBox);
            for (int32 col = 0; col < 4; ++col)
            {
                const int32 SlotIdx = row * 4 + col;
                RowBox->AddSlot().AutoWidth().Padding(3.0f)
                [
                    SNew(SBox).WidthOverride(82.0f).HeightOverride(82.0f)
                    [
                        SNew(SButton)
                        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                        .OnClicked(FOnClicked::CreateLambda([this, SlotIdx]() {
                            if (OwnerHud.IsValid()) OwnerHud->OnClickInventorySlot(SlotIdx);
                            return FReply::Handled();
                        }))
                        [
                            SNew(SOverlay)
                            + SOverlay::Slot()
                            [
                                SNew(SImage)
                                .Image_Lambda([this, SlotIdx]() -> const FSlateBrush* {
                                    const bool bSel = OwnerHud.IsValid() && OwnerHud->GetSnapshot().SelectedInvSlotIdx == SlotIdx;
                                    return bSel ? &SlotSelectedBrush : &SlotFrameBrush;
                                })
                            ]
                            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 0.0f, 4.0f)
                            [
                                SNew(SBox).WidthOverride(54.0f).HeightOverride(54.0f)
                                [
                                    SNew(SImage)
                                    .Visibility_Lambda([this, SlotIdx]() {
                                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().InvSlots.IsValidIndex(SlotIdx)
                                            && OwnerHud->GetSnapshot().InvSlots[SlotIdx].bOccupied)
                                            ? EVisibility::Visible : EVisibility::Collapsed;
                                    })
                                    .Image_Lambda([this, SlotIdx]() -> const FSlateBrush* {
                                        if (OwnerHud.IsValid() && OwnerHud->GetSnapshot().InvSlots.IsValidIndex(SlotIdx))
                                        {
                                            return ResolveItemIcon(OwnerHud->GetSnapshot().InvSlots[SlotIdx].ItemId);
                                        }
                                        return &SlotFrameBrush;
                                    })
                                ]
                            ]
                            + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 7.0f, 7.0f)
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(10.0f))
                                .ColorAndOpacity(BoneWhite)
                                .ShadowOffset(FVector2D(1.0f, 1.0f))
                                .ShadowColorAndOpacity(SoftShadowColor)
                                .Visibility_Lambda([this, SlotIdx]() {
                                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().InvSlots.IsValidIndex(SlotIdx)
                                        && OwnerHud->GetSnapshot().InvSlots[SlotIdx].bOccupied
                                        && OwnerHud->GetSnapshot().InvSlots[SlotIdx].Count > 1)
                                        ? EVisibility::Visible : EVisibility::Collapsed;
                                })
                                .Text_Lambda([this, SlotIdx]() {
                                    const int32 Cnt = (OwnerHud.IsValid() && OwnerHud->GetSnapshot().InvSlots.IsValidIndex(SlotIdx))
                                        ? OwnerHud->GetSnapshot().InvSlots[SlotIdx].Count : 0;
                                    return FText::FromString(FString::Printf(TEXT("×%d"), Cnt));
                                })
                            ]
                            + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(8.0f, 0.0f, 8.0f, 4.0f)
                            [
                                SNew(SBox).HeightOverride(3.0f)
                                .Visibility_Lambda([this, SlotIdx]() {
                                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().InvSlots.IsValidIndex(SlotIdx)
                                        && OwnerHud->GetSnapshot().InvSlots[SlotIdx].bOccupied
                                        && OwnerHud->GetSnapshot().InvSlots[SlotIdx].MaxDurability > 0)
                                        ? EVisibility::Visible : EVisibility::Collapsed;
                                })
                                [
                                    SNew(SBorder)
                                    .BorderImage(WhiteBrush)
                                    .BorderBackgroundColor_Lambda([this, SlotIdx]() {
                                        if (OwnerHud.IsValid() && OwnerHud->GetSnapshot().InvSlots.IsValidIndex(SlotIdx))
                                        {
                                            const auto& Sl = OwnerHud->GetSnapshot().InvSlots[SlotIdx];
                                            if (Sl.bDamaged) return FSlateColor(FLinearColor(0.90f, 0.25f, 0.20f, 1.0f));
                                            const float Frac = static_cast<float>(Sl.Durability) / FMath::Max(1, Sl.MaxDurability);
                                            return Frac < 0.30f ? FSlateColor(WarmAmber) : FSlateColor(MintHighlight);
                                        }
                                        return FSlateColor(MintHighlight);
                                    })
                                ]
                            ]
                        ]
                    ]
                ];
            }
            InvGridBox->AddSlot().AutoHeight()[ RowBox ];
        }

        // Right Column: Categorized AAA Crafting Recipe Cards with 44x44 3A Output Icons
        TSharedRef<SVerticalBox> RecipeListBox = SNew(SVerticalBox);
        for (int32 r = 0; r < 8; ++r)
        {
            RecipeListBox->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
            [
                SNew(SButton)
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .Visibility_Lambda([this, r]() {
                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r) &&
                            OwnerHud->GetSnapshot().VisibleRecipes[r].bValid)
                        ? EVisibility::Visible : EVisibility::Collapsed;
                })
                .OnClicked(FOnClicked::CreateLambda([this, r]() {
                    if (OwnerHud.IsValid()) OwnerHud->OnClickCraftRecipeIdx(r);
                    return FReply::Handled();
                }))
                [
                    SNew(SBorder)
                    .BorderImage(WhiteBrush)
                    .BorderBackgroundColor_Lambda([this, r]() {
                        const bool bOk = OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r)
                            && OwnerHud->GetSnapshot().VisibleRecipes[r].bCraftable;
                        return bOk ? FSlateColor(FLinearColor(0.11f, 0.18f, 0.12f, 0.94f)) : FSlateColor(FLinearColor(0.06f, 0.08f, 0.075f, 0.88f));
                    })
                    .Padding(FMargin(10.0f, 7.0f))
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
                        [
                            SNew(SBox).WidthOverride(44.0f).HeightOverride(44.0f)
                            [
                                SNew(SOverlay)
                                + SOverlay::Slot()
                                [
                                    SNew(SImage).Image(&SlotFrameBrush)
                                ]
                                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                                [
                                    SNew(SBox).WidthOverride(36.0f).HeightOverride(36.0f)
                                    [
                                        SNew(SImage)
                                        .Image_Lambda([this, r]() -> const FSlateBrush* {
                                            if (OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r))
                                            {
                                                return ResolveItemIcon(OwnerHud->GetSnapshot().VisibleRecipes[r].OutputItemId);
                                            }
                                            return &SlotFrameBrush;
                                        })
                                    ]
                                ]
                            ]
                        ]
                        + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(13.0f))
                                .ColorAndOpacity_Lambda([this, r]() {
                                    const bool bOk = OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r)
                                        && OwnerHud->GetSnapshot().VisibleRecipes[r].bCraftable;
                                    return bOk ? FSlateColor(MintHighlight) : FSlateColor(BoneWhite);
                                })
                                .Text_Lambda([this, r]() {
                                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r))
                                        ? OwnerHud->GetSnapshot().VisibleRecipes[r].TitleText : FText::GetEmpty();
                                })
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(10.0f))
                                .ColorAndOpacity(MutedSage)
                                .Text_Lambda([this, r]() {
                                    return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r))
                                        ? OwnerHud->GetSnapshot().VisibleRecipes[r].IngredientsText : FText::GetEmpty();
                                })
                            ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 8.0f, 0.0f)
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(10.0f))
                            .ColorAndOpacity(WarmAmber)
                            .Text_Lambda([this, r]() {
                                return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r))
                                    ? OwnerHud->GetSnapshot().VisibleRecipes[r].StationText : FText::GetEmpty();
                            })
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [
                            SNew(SBorder)
                            .BorderImage(WhiteBrush)
                            .BorderBackgroundColor_Lambda([this, r]() {
                                const bool bOk = OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r)
                                    && OwnerHud->GetSnapshot().VisibleRecipes[r].bCraftable;
                                return bOk ? FSlateColor(FLinearColor(0.24f, 0.44f, 0.26f, 0.96f)) : FSlateColor(FLinearColor(0.12f, 0.14f, 0.13f, 0.72f));
                            })
                            .Padding(FMargin(10.0f, 4.0f))
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(10.5f))
                                .ColorAndOpacity_Lambda([this, r]() {
                                    const bool bOk = OwnerHud.IsValid() && OwnerHud->GetSnapshot().VisibleRecipes.IsValidIndex(r)
                                        && OwnerHud->GetSnapshot().VisibleRecipes[r].bCraftable;
                                    return bOk ? FSlateColor(BoneWhite) : FSlateColor(FLinearColor(0.55f, 0.57f, 0.55f, 0.75f));
                                })
                                .Text(FText::FromString(TEXT("制作")))
                            ]
                        ]
                    ]
                ]
            ];
        }

        // 3B Radial Quick Wheel ([Q] Hold) — 8 radial sectors centered in 480x480 ring
        static const TCHAR* WheelLabels[8] = {
            TEXT("手斧 [砍/格]"), TEXT("长木矛 [刺]"), TEXT("猎弓 [抛射]"), TEXT("火把 [照明]"),
            TEXT("建造蓝图 [B]"), TEXT("饮净水 [3]"), TEXT("食烤肉 [1]"), TEXT("绷带 [4]")
        };
        TSharedRef<SOverlay> WheelOverlay = SNew(SOverlay);
        for (int32 w = 0; w < 8; ++w)
        {
            const float AngleRad = FMath::DegreesToRadians(-90.0f + w * 45.0f);
            const float Rx = FMath::Cos(AngleRad) * 165.0f;
            const float Ry = FMath::Sin(AngleRad) * 165.0f;
            WheelOverlay->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            .Padding(FMargin(Rx > 0 ? Rx : 0.0f, Ry > 0 ? Ry : 0.0f, Rx < 0 ? -Rx : 0.0f, Ry < 0 ? -Ry : 0.0f))
            [
                SNew(SBox).WidthOverride(132.0f).HeightOverride(40.0f)
                [
                    SNew(SButton)
                    .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                    .OnClicked(FOnClicked::CreateLambda([this, w]() {
                        if (OwnerHud.IsValid()) OwnerHud->OnClickQuickWheelOption(w);
                        return FReply::Handled();
                    }))
                    [
                        SNew(SBorder)
                        .BorderImage(WhiteBrush)
                        .BorderBackgroundColor(FLinearColor(0.06f, 0.08f, 0.07f, 0.88f))
                        .HAlign(HAlign_Center).VAlign(VAlign_Center)
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(11.5f))
                            .ColorAndOpacity(BoneWhite)
                            .Text(FText::FromString(WheelLabels[w]))
                        ]
                    ]
                ]
            ];
        }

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

                // 3A Ice Frost Rim Overlay (when ambient < 7C or Hypothermia)
                + SOverlay::Slot()
                [
                    SNew(SImage)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().FrostVignetteFrac > 0.05f)
                            ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                    })
                    .Image(&EdgeVignetteBrush)
                    .ColorAndOpacity_Lambda([this]() {
                        const float F = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().FrostVignetteFrac : 0.0f;
                        return FSlateColor(FLinearColor(0.68f, 0.88f, 1.0f, 0.38f * F));
                    })
                ]

                // 3A Rain-Droplet Refraction Screen Streaks (when outdoors in heavy rain)
                + SOverlay::Slot()
                [
                    SNew(SImage)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().WetVignetteFrac > 0.14f)
                            ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                    })
                    .Image(&EdgeVignetteBrush)
                    .ColorAndOpacity_Lambda([this]() {
                        const float W = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().WetVignetteFrac : 0.0f;
                        return FSlateColor(FLinearColor(0.54f, 0.72f, 0.86f, 0.24f * W));
                    })
                ]

                // Top-Center Pure English Sliding Tactical Compass + Transient Notification Pill + Night Raid Alert
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 14.0f, 0.0f, 0.0f)
                [
                    SNew(SVerticalBox)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().bShowMap && !OwnerHud->GetSnapshot().bShowInventory)
                            ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
                    })
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [
                        SNew(SBox).WidthOverride(480.0f).HeightOverride(40.0f).Clipping(EWidgetClipping::ClipToBounds)
                        [
                            SNew(SOverlay)
                            + SOverlay::Slot()
                            [
                                SNew(SImage).Image(&CompassBarBrush)
                            ]
                            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
                            [
                                BuildExactCompassTicks()
                            ]
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(10.0f))
                        .ColorAndOpacity(WarmAmber)
                        .ShadowOffset(FVector2D(1.0f, 1.0f))
                        .ShadowColorAndOpacity(SoftShadowColor)
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().CompassText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 10.0f, 0.0f, 0.0f)
                    [
                        SNew(SBorder)
                        .BorderImage(&PromptGradientBrush)
                        .Padding(FMargin(20.0f, 5.0f))
                        .Visibility_Lambda([this]() {
                            return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().ToastText.IsEmpty())
                                ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(11.0f))
                            .ColorAndOpacity(MintHighlight)
                            .ShadowOffset(FVector2D(1.0f, 1.0f))
                            .ShadowColorAndOpacity(SoftShadowColor)
                            .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ToastText : FText::GetEmpty(); })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 6.0f, 0.0f, 0.0f)
                    [
                        SNew(SBorder)
                        .BorderImage(WhiteBrush)
                        .BorderBackgroundColor(FLinearColor(0.55f, 0.12f, 0.10f, 0.88f))
                        .Padding(FMargin(18.0f, 4.0f))
                        .Visibility_Lambda([this]() {
                            return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bNightRaidActive) ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [
                            SNew(STextBlock)
                            .Font(MakeUiFont(12.0f))
                            .ColorAndOpacity(BoneWhite)
                            .Text(FText::FromString(TEXT("⚠ 狼群夜袭 · 举火把 [F] 或迎战")))
                        ]
                    ]
                ]

                // Top-Left Frosted Tactical Objective Card (Strictly 2 crisp lines, zero transparent clutter)
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.0f, 24.0f, 0.0f, 0.0f)
                [
                    SNew(SBackgroundBlur)
                    .BlurStrength(8.0f)
                    .BlurRadius(10)
                    .CornerRadius(FVector4(8, 8, 8, 8))
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().bShowMap && !OwnerHud->GetSnapshot().bShowInventory)
                            ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBox).MaxDesiredWidth(330.0f)
                        [
                            SNew(SBorder)
                            .BorderImage(&PanelGradientBrush)
                            .Padding(FMargin(18.0f, 10.0f, 18.0f, 10.0f))
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight()
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(14.0f))
                                    .ColorAndOpacity(WarmAmber)
                                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                                    .ShadowColorAndOpacity(SoftShadowColor)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ObjectiveTitleText : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(11.0f))
                                    .ColorAndOpacity(BoneWhite)
                                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                                    .ShadowColorAndOpacity(SoftShadowColor)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().StatusLine : FText::GetEmpty(); })
                                ]
                            ]
                        ]
                    ]
                ]

                // Top-Right Permanent Live Radar / Topographical Minimap (192x192 zoomed live tracking)
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.0f, 24.0f, 24.0f, 0.0f)
                [
                    SNew(SBackgroundBlur)
                    .BlurStrength(8.0f)
                    .BlurRadius(10)
                    .CornerRadius(FVector4(8, 8, 8, 8))
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().bShowMap && !OwnerHud->GetSnapshot().bShowInventory)
                            ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBorder)
                        .BorderImage(&TacticalCardBrush)
                        .Padding(FMargin(6.0f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(SBox).WidthOverride(192.0f).HeightOverride(192.0f).Clipping(EWidgetClipping::ClipToBounds)
                                [
                                    SNew(SOverlay)
                                    + SOverlay::Slot()
                                    [
                                        SNew(SImage)
                                        .Image(&ValleyMapBrush)
                                        .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                                        .RenderTransform_Lambda([this]() {
                                            const FVector2D P = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PlayerMapNormPos : FVector2D(0.5f, 0.7f);
                                            const FVector2D Shift((0.5f - P.X) * 576.0f, (0.5f - P.Y) * 576.0f);
                                            return TOptional<FSlateRenderTransform>(FSlateRenderTransform(3.0f, Shift));
                                        })
                                    ]
                                    + SOverlay::Slot()
                                    [
                                        SNew(SImage)
                                        .Image(&FogOfWarBrush)
                                        .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                                        .RenderTransform_Lambda([this]() {
                                            const FVector2D P = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PlayerMapNormPos : FVector2D(0.5f, 0.7f);
                                            const FVector2D Shift((0.5f - P.X) * 576.0f, (0.5f - P.Y) * 576.0f);
                                            return TOptional<FSlateRenderTransform>(FSlateRenderTransform(3.0f, Shift));
                                        })
                                    ]
                                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                                    [
                                        SNew(SBox).WidthOverride(22.0f).HeightOverride(22.0f)
                                        .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                                        .RenderTransform_Lambda([this]() {
                                            const float Deg = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PlayerMapArrowDeg : 0.0f;
                                            return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Deg))));
                                        })
                                        [
                                            SNew(SImage).Image(&PlayerArrowBrush).ColorAndOpacity(WarmAmber)
                                        ]
                                    ]
                                    + SOverlay::Slot()
                                    [
                                        SNew(SImage).Image(&MinimapFrameBrush)
                                    ]
                                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 3.0f, 0.0f, 0.0f)
                                    [
                                        SNew(STextBlock)
                                        .Font(MakeUiFont(9.5f))
                                        .ColorAndOpacity(WarmAmber)
                                        .ShadowOffset(FVector2D(1.0f, 1.0f))
                                        .ShadowColorAndOpacity(SoftShadowColor)
                                        .Text(FText::FromString(TEXT("N")))
                                    ]
                                ]
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 4.0f, 0.0f, 1.0f)
                            [
                                SNew(STextBlock)
                                .Font(MakeUiFont(9.5f))
                                .ColorAndOpacity(BoneWhite)
                                .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PerfAndSlotsText : FText::GetEmpty(); })
                            ]
                        ]
                    ]
                ]

                // Bottom-Left RDR2-Style 5 Circular Core Status Rings
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28.0f, 0.0f, 0.0f, 24.0f)
                [
                    SNew(SVerticalBox)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().bShowMap && !OwnerHud->GetSnapshot().bShowInventory)
                            ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
                    })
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
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().bShowMap && !OwnerHud->GetSnapshot().bShowInventory)
                            ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
                    })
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
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && !OwnerHud->GetSnapshot().bShowMap && !OwnerHud->GetSnapshot().bShowInventory)
                            ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
                    })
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

                // Full-Screen Hardcore Tactical Topographical Map Interface ([M])
                + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
                [
                    SNew(SBackgroundBlur)
                    .BlurStrength(12.0f)
                    .BlurRadius(16)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowMap) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBorder)
                        .BorderImage(WhiteBrush)
                        .BorderBackgroundColor(FLinearColor(0.025f, 0.032f, 0.030f, 0.90f))
                        [
                            SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 18.0f, 0.0f)
                                [
                                    SNew(SBorder)
                                    .BorderImage(&TacticalCardBrush)
                                    .Padding(FMargin(10.0f))
                                    [
                                        SNew(SBox).WidthOverride(920.0f).HeightOverride(920.0f)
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
                                                return FMargin(P.X * 920.0f - 15.0f, P.Y * 920.0f - 15.0f, 0.0f, 0.0f);
                                            }))
                                            [
                                                SNew(SBox).WidthOverride(30.0f).HeightOverride(30.0f)
                                                .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                                                .RenderTransform_Lambda([this]() {
                                                    const float Deg = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().PlayerMapArrowDeg : 0.0f;
                                                    return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Deg))));
                                                })
                                                [
                                                    SNew(SImage).Image(&PlayerArrowBrush).ColorAndOpacity(WarmAmber)
                                                ]
                                            ]
                                        ]
                                    ]
                                ]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                                [
                                    SNew(SBox).WidthOverride(330.0f).HeightOverride(940.0f)
                                    [
                                        SNew(SBorder)
                                        .BorderImage(&TacticalCardBrush)
                                        .Padding(FMargin(22.0f, 24.0f))
                                        [
                                            SNew(SVerticalBox)
                                            + SVerticalBox::Slot().AutoHeight()
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeUiFont(10.0f))
                                                .ColorAndOpacity(WarmAmber)
                                                .Text(FText::FromString(TEXT("FOGGY VALLEY · 1:5000 TOPO")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeSerifFont(22.0f))
                                                .ColorAndOpacity(BoneWhite)
                                                .Text(FText::FromString(TEXT("雾杉河谷地形图")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
                                            [
                                                SNew(SBox).HeightOverride(2.0f)
                                                [
                                                    SNew(SImage).Image(&DividerBrush).ColorAndOpacity(WarmAmber)
                                                ]
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 18.0f)
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeUiFont(12.0f))
                                                .ColorAndOpacity(MintHighlight)
                                                .WrapTextAt(285.0f)
                                                .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().MapLegendText : FText::GetEmpty(); })
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 8.0f)
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeUiFont(11.0f))
                                                .ColorAndOpacity(WarmAmber)
                                                .Text(FText::FromString(TEXT("主要地标")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f)
                                            [
                                                SNew(STextBlock).Font(MakeUiFont(11.5f)).ColorAndOpacity(BoneWhite)
                                                .Text(FText::FromString(TEXT("· 14号休眠舱   南岸起点 (0, -200m)")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f)
                                            [
                                                SNew(STextBlock).Font(MakeUiFont(11.5f)).ColorAndOpacity(BoneWhite)
                                                .Text(FText::FromString(TEXT("· 西岭瞭望塔   制高视野 (-160, -60m)")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f)
                                            [
                                                SNew(STextBlock).Font(MakeUiFont(11.5f)).ColorAndOpacity(BoneWhite)
                                                .Text(FText::FromString(TEXT("· 坍塌公路桥   涉水断口 (0, +30m)")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f)
                                            [
                                                SNew(STextBlock).Font(MakeUiFont(11.5f)).ColorAndOpacity(BoneWhite)
                                                .Text(FText::FromString(TEXT("· 北岸锻造营   工坊废墟 (+24, +180m)")))
                                            ]
                                            + SVerticalBox::Slot().FillHeight(1.0f)
                                            [
                                                SNew(SBox)
                                            ]
                                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeUiFont(10.5f))
                                                .ColorAndOpacity(MutedSage)
                                                .Text(FText::FromString(TEXT("[K] 添加路标   ·   [M] 收起地图")))
                                            ]
                                            + SVerticalBox::Slot().AutoHeight()
                                            [
                                                MakeMenuButton(FText::FromString(TEXT("关闭地图 [M]")),
                                                    FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->ToggleMapOverlay(); return FReply::Handled(); }),
                                                    false, true, false)
                                            ]
                                        ]
                                    ]
                                ]
                            ]
                        ]
                    ]
                ]

                // Field Journal & Archives Overlay ([J])
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(28.0f)
                [
                    SNew(SBorder)
                    .BorderImage(&TacticalCardBrush)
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

                // 3-Column AAA Tactical [Tab] Inventory, Item Inspector & Categorized Workbench
                + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
                [
                    SNew(SBackgroundBlur)
                    .BlurStrength(12.0f)
                    .BlurRadius(14)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowInventory) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBorder)
                        .BorderImage(WhiteBrush)
                        .BorderBackgroundColor(FLinearColor(0.025f, 0.032f, 0.030f, 0.86f))
                        [
                            SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
                            [
                                SNew(SBorder)
                                .BorderImage(&TacticalCardBrush)
                                .Padding(FMargin(24.0f, 20.0f))
                                [
                                    SNew(SVerticalBox)
                                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
                                    [
                                        SNew(SHorizontalBox)
                                        + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
                                        [
                                            SNew(SHorizontalBox)
                                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeSerifFont(20.0f))
                                                .ColorAndOpacity(BoneWhite)
                                                .Text(FText::FromString(TEXT("行囊与制作台")))
                                            ]
                                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                                            [
                                                SNew(STextBlock)
                                                .Font(MakeUiFont(12.0f))
                                                .ColorAndOpacity(WarmAmber)
                                                .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().BagCapacityText : FText::GetEmpty(); })
                                            ]
                                        ]
                                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                                        [
                                            SNew(SButton)
                                            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                                            .OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->ToggleInventoryOverlay(); return FReply::Handled(); }))
                                            [
                                                SNew(SBorder)
                                                .BorderImage(WhiteBrush)
                                                .BorderBackgroundColor(FLinearColor(0.10f, 0.12f, 0.11f, 0.90f))
                                                .Padding(FMargin(14.0f, 6.0f))
                                                [
                                                    SNew(STextBlock).Font(MakeUiFont(11.0f)).ColorAndOpacity(BoneWhite).Text(FText::FromString(TEXT("关闭 [Tab]")))
                                                ]
                                            ]
                                        ]
                                    ]
                                    + SVerticalBox::Slot().AutoHeight()
                                    [
                                        SNew(SHorizontalBox)
                                        // Column 1: 4x5 Visual Icon Inventory Grid
                                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 18.0f, 0.0f)
                                        [
                                            SNew(SBox).WidthOverride(358.0f)
                                            [
                                                InvGridBox
                                            ]
                                        ]
                                        // Column 2: Selected Item Pedestal Inspector
                                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 18.0f, 0.0f)
                                        [
                                            SNew(SBox).WidthOverride(290.0f).HeightOverride(440.0f)
                                            [
                                                SNew(SBorder)
                                                .BorderImage(&TacticalCardBrush)
                                                .Padding(FMargin(18.0f, 18.0f))
                                                [
                                                    SNew(SVerticalBox)
                                                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 6.0f, 0.0f, 14.0f)
                                                    [
                                                        SNew(SBox).WidthOverride(132.0f).HeightOverride(132.0f)
                                                        [
                                                            SNew(SOverlay)
                                                            + SOverlay::Slot()
                                                            [
                                                                SNew(SImage).Image(&SlotFrameBrush)
                                                            ]
                                                            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                                                            [
                                                                SNew(SBox).WidthOverride(104.0f).HeightOverride(104.0f)
                                                                [
                                                                    SNew(SImage)
                                                                    .Visibility_Lambda([this]() {
                                                                        if (!OwnerHud.IsValid()) return EVisibility::Collapsed;
                                                                        const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                                        return (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel) && OwnerHud->GetSnapshot().InvSlots[Sel].bOccupied)
                                                                            ? EVisibility::Visible : EVisibility::Collapsed;
                                                                    })
                                                                    .Image_Lambda([this]() -> const FSlateBrush* {
                                                                        if (OwnerHud.IsValid())
                                                                        {
                                                                            const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                                            if (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel))
                                                                            {
                                                                                return ResolveItemIcon(OwnerHud->GetSnapshot().InvSlots[Sel].ItemId);
                                                                            }
                                                                        }
                                                                        return &SlotFrameBrush;
                                                                    })
                                                                ]
                                                            ]
                                                        ]
                                                    ]
                                                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                                    [
                                                        SNew(STextBlock)
                                                        .Font(MakeUiFont(16.0f))
                                                        .ColorAndOpacity(BoneWhite)
                                                        .Text_Lambda([this]() {
                                                            if (OwnerHud.IsValid())
                                                            {
                                                                const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                                if (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel) && OwnerHud->GetSnapshot().InvSlots[Sel].bOccupied)
                                                                    return OwnerHud->GetSnapshot().InvSlots[Sel].ItemNameText;
                                                            }
                                                            return FText::FromString(TEXT("未选中物品"));
                                                        })
                                                    ]
                                                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 4.0f, 0.0f, 12.0f)
                                                    [
                                                        SNew(STextBlock)
                                                        .Font(MakeUiFont(10.5f))
                                                        .ColorAndOpacity(WarmAmber)
                                                        .Text_Lambda([this]() {
                                                            if (OwnerHud.IsValid())
                                                            {
                                                                const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                                if (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel) && OwnerHud->GetSnapshot().InvSlots[Sel].bOccupied)
                                                                    return OwnerHud->GetSnapshot().InvSlots[Sel].CategoryText;
                                                            }
                                                            return FText::GetEmpty();
                                                        })
                                                    ]
                                                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                                    [
                                                        SNew(STextBlock)
                                                        .Font(MakeUiFont(11.5f))
                                                        .ColorAndOpacity(MutedSage)
                                                        .Text_Lambda([this]() {
                                                            if (OwnerHud.IsValid())
                                                            {
                                                                const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                                if (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel) && OwnerHud->GetSnapshot().InvSlots[Sel].bOccupied)
                                                                    return OwnerHud->GetSnapshot().InvSlots[Sel].SubText;
                                                            }
                                                            return FText::FromString(TEXT("点击左侧物品栏查看"));
                                                        })
                                                    ]
                                                    + SVerticalBox::Slot().FillHeight(1.0f)
                                                    [
                                                        SNew(SBox)
                                                    ]
                                                    + SVerticalBox::Slot().AutoHeight()
                                                    [
                                                        SNew(SButton)
                                                        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                                                        .Visibility_Lambda([this]() {
                                                            if (!OwnerHud.IsValid()) return EVisibility::Collapsed;
                                                            const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                            return (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel) && OwnerHud->GetSnapshot().InvSlots[Sel].bOccupied)
                                                                ? EVisibility::Visible : EVisibility::Collapsed;
                                                        })
                                                        .OnClicked(FOnClicked::CreateLambda([this]() {
                                                            if (OwnerHud.IsValid()) OwnerHud->OnClickUseSelectedInvSlot();
                                                            return FReply::Handled();
                                                        }))
                                                        [
                                                            SNew(SBorder)
                                                            .BorderImage(WhiteBrush)
                                                            .BorderBackgroundColor(FLinearColor(0.32f, 0.23f, 0.10f, 0.96f))
                                                            .Padding(FMargin(14.0f, 8.0f))
                                                            .HAlign(HAlign_Center)
                                                            [
                                                                SNew(STextBlock)
                                                                .Font(MakeUiFont(12.5f))
                                                                .ColorAndOpacity(WarmAmber)
                                                                .Text_Lambda([this]() {
                                                                    if (OwnerHud.IsValid())
                                                                    {
                                                                        const int32 Sel = OwnerHud->GetSnapshot().SelectedInvSlotIdx;
                                                                        if (OwnerHud->GetSnapshot().InvSlots.IsValidIndex(Sel) && OwnerHud->GetSnapshot().InvSlots[Sel].bOccupied)
                                                                            return OwnerHud->GetSnapshot().InvSlots[Sel].ActionLabelText;
                                                                    }
                                                                    return FText::FromString(TEXT("使用 / 装备"));
                                                                })
                                                            ]
                                                        ]
                                                    ]
                                                ]
                                            ]
                                        ]
                                        // Column 3: Categorized Crafting Workbench
                                        + SHorizontalBox::Slot().AutoWidth()
                                        [
                                            SNew(SBox).WidthOverride(560.0f)
                                            [
                                                SNew(SVerticalBox)
                                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
                                                [
                                                    CatTabRow
                                                ]
                                                + SVerticalBox::Slot().AutoHeight()
                                                [
                                                    RecipeListBox
                                                ]
                                            ]
                                        ]
                                    ]
                                ]
                            ]
                        ]
                    ]
                ]

                // 3B [Q] Hold Radial Quick Wheel
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(&CoreBackBrush)
                    .Padding(FMargin(18.0f))
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowQuickWheel) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBox).WidthOverride(500.0f).HeightOverride(440.0f)
                        [
                            WheelOverlay
                        ]
                    ]
                ]

                // 4B Rich Parchment Archive / Radio Transmission Inspection Modal
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBackgroundBlur)
                    .BlurStrength(10.0f)
                    .BlurRadius(12)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowArchiveModal) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBorder)
                        .BorderImage(&SlotFrameBrush)
                        .Padding(FMargin(32.0f, 26.0f))
                        [
                            SNew(SBox).WidthOverride(580.0f)
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight()
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(10.5f))
                                    .ColorAndOpacity(WarmAmber)
                                    .Text(FText::FromString(TEXT("RECLAIMED ARCHIVE RECORD  ·  旧世密档检视")))
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeSerifFont(20.0f))
                                    .ColorAndOpacity(BoneWhite)
                                    .WrapTextAt(560.0f)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ArchiveModalTitle : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
                                [
                                    SNew(SBox).HeightOverride(2.0f)[ SNew(SImage).Image(&DividerBrush).ColorAndOpacity(WarmAmber) ]
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 18.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(13.5f))
                                    .ColorAndOpacity(BoneWhite)
                                    .WrapTextAt(560.0f)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().ArchiveModalBody : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
                                [
                                    MakeMenuButton(FText::FromString(TEXT("收起密档并返回探索")),
                                        FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->CloseArchiveInspectModal(); return FReply::Handled(); }),
                                        true, true, false)
                                ]
                            ]
                        ]
                    ]
                ]

                // 6B Death Chronicle / Summary Modal
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBackgroundBlur)
                    .BlurStrength(12.0f)
                    .BlurRadius(16)
                    .Visibility_Lambda([this]() {
                        return (OwnerHud.IsValid() && OwnerHud->GetSnapshot().bShowDeathSummary) ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    [
                        SNew(SBorder)
                        .BorderImage(&SlotFrameBrush)
                        .Padding(FMargin(36.0f, 28.0f))
                        [
                            SNew(SBox).WidthOverride(480.0f)
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 8.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeSerifFont(26.0f))
                                    .ColorAndOpacity(FLinearColor(0.92f, 0.32f, 0.28f))
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().DeathChronicleTitle : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
                                [
                                    SNew(STextBlock)
                                    .Font(MakeUiFont(13.5f))
                                    .ColorAndOpacity(BoneWhite)
                                    .WrapTextAt(460.0f)
                                    .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().DeathChronicleBody : FText::GetEmpty(); })
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                                [
                                    MakeMenuButton(FText::FromString(TEXT("继续求生（从休整检查点复苏）")),
                                        FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->CloseDeathSummaryModal(false); return FReply::Handled(); }),
                                        true, true, false)
                                ]
                                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                                [
                                    MakeMenuButton(FText::FromString(TEXT("开启新旅程")),
                                        FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->CloseDeathSummaryModal(true); return FReply::Handled(); }))
                                ]
                            ]
                        ]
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
                        MakeMenuButton(FText::FromString(TEXT("切换当前存档槽位 (1 / 2 / 3)")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickCycleSaveSlot(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f).HAlign(HAlign_Center)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(11.0f))
                        .ColorAndOpacity(WarmAmber)
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().SaveSlotText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("画质与操控设置")),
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
                        MakeMenuButton(FText::FromString(TEXT("切换当前存档槽位 (1 / 2 / 3)")),
                            FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickCycleSaveSlot(); return FReply::Handled(); }))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f).HAlign(HAlign_Center)
                    [
                        SNew(STextBlock)
                        .Font(MakeUiFont(11.0f))
                        .ColorAndOpacity(WarmAmber)
                        .Text_Lambda([this]() { return OwnerHud.IsValid() ? OwnerHud->GetSnapshot().SaveSlotText : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        MakeMenuButton(FText::FromString(TEXT("画质与操控设置")),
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
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 2.0f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustFov(-5.0f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(11.0f)).Text(FText::FromString(TEXT("FOV -5°"))) ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 12.0f, 0.0f)
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustFov(5.0f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(11.0f)).Text(FText::FromString(TEXT("FOV +5°"))) ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustSensitivity(-0.2f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(11.0f)).Text(FText::FromString(TEXT("灵敏度 -"))) ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustSensitivity(0.2f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(11.0f)).Text(FText::FromString(TEXT("灵敏度 +"))) ]
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustVolume(0, -0.15f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(10.5f)).Text(FText::FromString(TEXT("主音量 -"))) ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustVolume(0, 0.15f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(10.5f)).Text(FText::FromString(TEXT("主音量 +"))) ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustVolume(1, 0.15f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(10.5f)).Text(FText::FromString(TEXT("音效 +"))) ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(SButton).OnClicked(FOnClicked::CreateLambda([this]() { if (OwnerHud.IsValid()) OwnerHud->OnClickAdjustVolume(2, 0.15f); return FReply::Handled(); }))
                            [ SNew(STextBlock).Font(MakeUiFont(10.5f)).Text(FText::FromString(TEXT("音乐环境 +"))) ]
                        ]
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
    TSharedRef<SWidget> BuildExactCompassTicks() const
    {
        struct FCompassTick { float Deg; const TCHAR* Label; bool bMajor; };
        static const FCompassTick Ticks[] = {
            {0.0f, TEXT("N"), true}, {15.0f, TEXT("·"), false}, {30.0f, TEXT("·"), false},
            {45.0f, TEXT("NE"), true}, {60.0f, TEXT("·"), false}, {75.0f, TEXT("·"), false},
            {90.0f, TEXT("E"), true}, {105.0f, TEXT("·"), false}, {120.0f, TEXT("·"), false},
            {135.0f, TEXT("SE"), true}, {150.0f, TEXT("·"), false}, {165.0f, TEXT("·"), false},
            {180.0f, TEXT("S"), true}, {195.0f, TEXT("·"), false}, {210.0f, TEXT("·"), false},
            {225.0f, TEXT("SW"), true}, {240.0f, TEXT("·"), false}, {255.0f, TEXT("·"), false},
            {270.0f, TEXT("W"), true}, {285.0f, TEXT("·"), false}, {300.0f, TEXT("·"), false},
            {315.0f, TEXT("NW"), true}, {330.0f, TEXT("·"), false}, {345.0f, TEXT("·"), false},
        };
        TSharedRef<SOverlay> Overlay = SNew(SOverlay);
        for (const FCompassTick& T : Ticks)
        {
            const float TickDeg = T.Deg;
            const bool bIsNorth = (TickDeg == 0.0f);
            const bool bMajor = T.bMajor;
            Overlay->AddSlot()
                .HAlign(HAlign_Center)
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(T.Label))
                    .Font(MakeUiFont(bIsNorth ? 13.0f : (bMajor ? 11.5f : 11.0f)))
                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                    .ShadowColorAndOpacity(SoftShadowColor)
                    .ColorAndOpacity_Lambda([this, TickDeg, bIsNorth, bMajor]() {
                        const float Yaw = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().CompassYawDeg : 0.0f;
                        const float Bearing = FMath::Fmod(Yaw + 90.0f + 360.0f, 360.0f);
                        const float AbsDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(Bearing, TickDeg));
                        const float Fade = FMath::Clamp(1.0f - (AbsDelta - 52.0f) / 28.0f, 0.0f, 1.0f);
                        FLinearColor Base = bIsNorth ? WarmAmber : (bMajor ? BoneWhite : MutedSage);
                        Base.A *= Fade * (bMajor ? 1.0f : 0.65f);
                        return FSlateColor(Base);
                    })
                    .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                    .RenderTransform_Lambda([this, TickDeg]() {
                        const float Yaw = OwnerHud.IsValid() ? OwnerHud->GetSnapshot().CompassYawDeg : 0.0f;
                        const float Bearing = FMath::Fmod(Yaw + 90.0f + 360.0f, 360.0f);
                        const float Delta = FMath::FindDeltaAngleDegrees(Bearing, TickDeg);
                        return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2D(Delta * 2.9f, 0.0f)));
                    })
                ];
        }
        return Overlay;
    }

    const FSlateBrush* ResolveItemIcon(const FString& ItemId) const
    {
        const FString Key = MapItemIdToIconKey(ItemId);
        if (const FSlateBrush* Found = ItemIconBrushes.Find(Key))
        {
            return Found;
        }
        return &SlotFrameBrush;
    }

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
    FSlateBrush TacticalCardBrush;
    FSlateBrush MinimapFrameBrush;
    FSlateBrush DividerBrush;
    FSlateBrush ValleyMapBrush;
    FSlateBrush FogOfWarBrush;
    FSlateBrush PlayerArrowBrush;
    FSlateBrush MapPinBrush;
    FSlateBrush CoreBackBrush;
    FSlateBrush CoreRingBrushes[5];
    FSlateBrush HotbarItemBrushes[6];
    TMap<FString, FSlateBrush> ItemIconBrushes;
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
    QualityLevel = 2; // Quality-First 默认高画质
    if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
    {
        const float Limit = GUS->GetFrameRateLimit();
        FpsCap = (Limit >= 100.0f) ? 120 : ((Limit >= 45.0f || Limit <= 0.0f) ? 60 : 30);
        ResIndex = (GUS->GetScreenResolution().X <= 1920) ? 0 : 1;
    }
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        QualityLevel = FMath::Clamp(GM->GetUserSettings().QualityLevel, 0, 3);
        FpsCap = GM->GetUserSettings().FpsCap;
        ResIndex = FMath::Clamp(GM->GetUserSettings().ResIndex, 0, 1);
    }
    ApplyQualityPreset(QualityLevel);

    // Dynamic 256x256 bilinear tactical cloud fog-of-war texture over valley map
    FogOfWarTexture = UTexture2D::CreateTransient(256, 256, PF_B8G8R8A8);
    if (FogOfWarTexture)
    {
        FogOfWarTexture->SRGB = true;
        FogOfWarTexture->Filter = TF_Bilinear;
        FogOfWarTexture->LODGroup = TEXTUREGROUP_UI;
        TArray<FColor> InitPixels;
        InitPixels.Init(FColor(14, 18, 16, 195), 256 * 256);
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

void AReclaimedFrontierHUD::ForceShowcaseState(bool bInMainMenu, bool bInHud, bool bInMap, bool bInInventory, bool bInArchiveModal)
{
    bShowcaseOverride = true;
    bShowcaseMainMenu = bInMainMenu;
    bShowcaseHud = bInHud;
    bShowMap = bInMap;
    bShowJournal = false;
    bShowInventory = bInInventory;
    bShowQuickWheel = false;
    bShowArchiveModal = bInArchiveModal;
    bShowDeathSummary = false;
    bShowSettings = false;
    if (bInArchiveModal && ArchiveTitleStr.IsEmpty())
    {
        ArchiveTitleStr = TEXT("旧世档案 · 第 1 区 · 休眠舱检修门内侧");
        ArchiveBodyStr = TEXT("应急备用记录：2099 年冬夜全境断电，所有深层休眠单元按预案进入 72 年自动保温周期。若苏醒后林地植被已覆满旧公路，请沿河谷北行跨越断桥，寻找仍留有工具台的先行营地。");
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OpenArchiveInspectModal(const FString& Title, const FString& Body)
{
    ArchiveTitleStr = Title;
    ArchiveBodyStr = Body;
    bShowArchiveModal = true;
    if (APlayerController* PC = GetOwningPlayerController())
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Mode);
        PC->bShowMouseCursor = true;
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::CloseArchiveInspectModal()
{
    bShowArchiveModal = false;
    if (APlayerController* PC = GetOwningPlayerController())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::CloseDeathSummaryModal(bool bStartNew)
{
    bShowDeathSummary = false;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        if (bStartNew) GM->StartNewGame(false);
    }
    if (APlayerController* PC = GetOwningPlayerController())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickCycleSaveSlot()
{
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        GM->SetActiveSaveSlot((GM->GetActiveSaveSlot() % 3) + 1);
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickAdjustFov(float Delta)
{
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        GM->GetMutableUserSettings().FovDeg = FMath::Clamp(GM->GetUserSettings().FovDeg + Delta, 75.0f, 105.0f);
        GM->SaveUserSettingsToDisk();
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickAdjustSensitivity(float Delta)
{
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        GM->GetMutableUserSettings().MouseSensitivity = FMath::Clamp(GM->GetUserSettings().MouseSensitivity + Delta, 0.4f, 2.0f);
        GM->SaveUserSettingsToDisk();
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickAdjustVolume(int32 Channel, float Delta)
{
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        auto& S = GM->GetMutableUserSettings();
        if (Channel == 0) S.MasterVolume = FMath::Clamp(S.MasterVolume + Delta, 0.0f, 1.0f);
        else if (Channel == 1) S.SfxVolume = FMath::Clamp(S.SfxVolume + Delta, 0.0f, 1.0f);
        else S.AmbientMusicVolume = FMath::Clamp(S.AmbientMusicVolume + Delta, 0.0f, 1.0f);
        GM->SaveUserSettingsToDisk();
    }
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

void AReclaimedFrontierHUD::ToggleInventoryOverlay()
{
    bShowInventory = !bShowInventory;
    if (bShowInventory) bShowQuickWheel = false;
    if (APlayerController* PC = GetOwningPlayerController())
    {
        if (bShowInventory)
        {
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(Mode);
            PC->bShowMouseCursor = true;
        }
        else
        {
            PC->SetInputMode(FInputModeGameOnly());
            PC->bShowMouseCursor = false;
        }
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::SetQuickWheelOpen(bool bOpen)
{
    if (bShowInventory) return;
    bShowQuickWheel = bOpen;
    if (APlayerController* PC = GetOwningPlayerController())
    {
        if (bOpen)
        {
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(Mode);
            PC->bShowMouseCursor = true;
        }
        else
        {
            PC->SetInputMode(FInputModeGameOnly());
            PC->bShowMouseCursor = false;
        }
    }
    RefreshSnapshot();
}

bool AReclaimedFrontierHUD::ShouldBlockLookInput() const
{
    return bShowInventory || bShowQuickWheel || bShowArchiveModal || bShowDeathSummary || bShowSettings;
}

void AReclaimedFrontierHUD::ToggleDebugOverlay()
{
    bShowDebug = !bShowDebug;
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickInventorySlot(int32 SlotIdx)
{
    SelectedInvSlotIdx = FMath::Clamp(SlotIdx, 0, 19);
    AReclaimedFrontierGameMode* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
    if (!GM || !GM->GetSession())
    {
        RefreshSnapshot();
        return;
    }
    // Clicking an already-selected slot triggers Use/Equip/Repair; first click focuses Inspector
    if (Snapshot.SelectedInvSlotIdx == SelectedInvSlotIdx)
    {
        OnClickUseSelectedInvSlot();
        return;
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickUseSelectedInvSlot()
{
    AReclaimedFrontierGameMode* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
    AReclaimedFrontierCharacter* Ch = Cast<AReclaimedFrontierCharacter>(GetOwningPawn());
    if (!GM || !GM->GetSession()) return;
    auto* Session = GM->GetSession();
    const auto& Slots = Session->GetAwakener().slots;
    if (SelectedInvSlotIdx < 0 || SelectedInvSlotIdx >= static_cast<int32>(Slots.size())) return;
    const auto& S = Slots[static_cast<size_t>(SelectedInvSlotIdx)];
    if (!S.occupied) return;

    const FString ItemId = UTF8_TO_TCHAR(S.stack.itemId.c_str());
    if (S.stack.damaged && Session->QuickRepairItem(SelectedInvSlotIdx).ok)
    {
        GM->SetLastToast(TEXT("已修复"));
    }
    else if (ItemId == TEXT("wpn_simple_bow")) { if (Ch) Ch->EquipWeaponMode(EEquippedWeapon::Bow); GM->SetLastToast(TEXT("已装备猎弓")); }
    else if (ItemId == TEXT("wpn_wood_spear")) { if (Ch) Ch->EquipWeaponMode(EEquippedWeapon::Spear); GM->SetLastToast(TEXT("已装备木矛")); }
    else if (ItemId == TEXT("tool_torch")) { if (Ch) Ch->EquipWeaponMode(EEquippedWeapon::Torch); GM->SetLastToast(TEXT("已举起火把")); }
    else if (ItemId == TEXT("gear_grass_pack") || ItemId == TEXT("gear_leather_pack"))
    {
        if (Session->EquipPack(S.stack.itemId).ok) GM->SetLastToast(TEXT("行囊已扩容"));
    }
    else
    {
        const auto Res = Session->ConsumeItem(S.stack.itemId);
        if (Res.ok && Ch) Ch->TriggerFirstPersonAction(ItemId == TEXT("food_clean_water") ? TEXT("Drink") : TEXT("Eat"));
        GM->SetLastToast(Res.ok ? TEXT("已使用") : FString::Printf(TEXT("已选中 %s"), *ItemId));
    }
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickCraftCategory(int32 CatIdx)
{
    CraftCategoryIdx = FMath::Clamp(CatIdx, 0, 4);
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickCraftRecipeIdx(int32 RowIdx)
{
    AReclaimedFrontierGameMode* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
    if (!GM || !GM->GetSession() || !Snapshot.VisibleRecipes.IsValidIndex(RowIdx)) return;
    const FString RcpId = Snapshot.VisibleRecipes[RowIdx].RecipeId;
    if (RcpId.IsEmpty()) return;
    const auto Res = GM->GetSession()->CraftRecipe(TCHAR_TO_UTF8(*RcpId));
    GM->SetLastToast(Res.ok
        ? FString::Printf(TEXT("制作完成：%s"), *Snapshot.VisibleRecipes[RowIdx].TitleText.ToString())
        : FString::Printf(TEXT("制作失败：%s"), UTF8_TO_TCHAR(Res.reason.c_str())));
    RefreshSnapshot();
}

void AReclaimedFrontierHUD::OnClickQuickWheelOption(int32 WheelIdx)
{
    AReclaimedFrontierCharacter* Ch = Cast<AReclaimedFrontierCharacter>(GetOwningPawn());
    if (Ch)
    {
        switch (WheelIdx)
        {
            case 0: Ch->EquipWeaponMode(EEquippedWeapon::Hatchet); break;
            case 1: Ch->EquipWeaponMode(EEquippedWeapon::Spear); break;
            case 2: Ch->EquipWeaponMode(EEquippedWeapon::Bow); break;
            case 3: Ch->EquipWeaponMode(EEquippedWeapon::Torch); break;
            case 4: Ch->ToggleBuildModeForWheel(); break;
            case 5: Ch->UseConsumableFromHud("food_clean_water", TEXT("洁净饮水"), 2); break;
            case 6: Ch->UseConsumableFromHud("food_cooked_meat", TEXT("烤肉"), 0); break;
            case 7: Ch->UseConsumableFromHud("med_bandage", TEXT("草药绷带"), 3); break;
            default: break;
        }
    }
    SetQuickWheelOpen(false);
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

void AReclaimedFrontierHUD::ApplyQualityPreset(int32 Level)
{
    QualityLevel = FMath::Clamp(Level, 0, 3);
    if (!GEngine || !GetWorld()) return;

    if (QualityLevel == 0)
    {
        GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 1"));
        GEngine->Exec(GetWorld(), TEXT("sg.GlobalIlluminationQuality 1"));
        GEngine->Exec(GetWorld(), TEXT("sg.ReflectionQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("r.SSR.Quality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 1"));
        GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 1"));
        GEngine->Exec(GetWorld(), TEXT("sg.ShadingQuality 1"));
        GEngine->Exec(GetWorld(), TEXT("sg.AntiAliasingQuality 1"));
        GEngine->Exec(GetWorld(), TEXT("sg.FoliageQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 65"));
        GEngine->Exec(GetWorld(), TEXT("r.TSR.History.ScreenPercentage 100"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.AllowMaskedMaterials 0"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.ViewMeshLODBias.Offset 1.5"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.MaxPixelsPerEdge 2.5"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 32"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.Allow 0"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog 0"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricCloud 0"));
        GEngine->Exec(GetWorld(), TEXT("r.ViewDistanceScale 0.85"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.DistanceScale 0.60"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.MaxPhysicalPages 1536"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional 1.5"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional 1"));
        GEngine->Exec(GetWorld(), TEXT("r.AmbientOcclusionLevels 0"));
    }
    else if (QualityLevel == 1)
    {
        GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("sg.GlobalIlluminationQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("sg.ReflectionQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("sg.ShadingQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("sg.AntiAliasingQuality 2"));
        GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 75"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.AllowMaskedMaterials 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.ViewMeshLODBias.Offset 0.5"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 24"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.Allow 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.DownsampleFactor 2"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog.GridPixelSize 14"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog.GridSizeZ 96"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricCloud 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricCloud.ViewRaySampleMaxCount 64"));
        GEngine->Exec(GetWorld(), TEXT("r.ViewDistanceScale 1.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.DistanceScale 1.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.MaxPhysicalPages 2048"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional 0.0"));
        GEngine->Exec(GetWorld(), TEXT("r.AmbientOcclusionLevels 1"));
    }
    else if (QualityLevel == 2)
    {
        GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.GlobalIlluminationQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.ReflectionQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.ShadingQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.AntiAliasingQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 100"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.AllowMaskedMaterials 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.ViewMeshLODBias.Offset 0.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.MaxPixelsPerEdge 1.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 16"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.Allow 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.DownsampleFactor 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog.GridPixelSize 8"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog.GridSizeZ 96"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricCloud 0"));
        GEngine->Exec(GetWorld(), TEXT("r.ViewDistanceScale 1.40"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.DistanceScale 1.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.MaxPhysicalPages 2560"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional 0.0"));
        GEngine->Exec(GetWorld(), TEXT("r.AmbientOcclusionLevels 2"));
    }
    else
    {
        GEngine->Exec(GetWorld(), TEXT("sg.ShadowQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.GlobalIlluminationQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.ReflectionQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.EffectsQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.PostProcessQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.ShadingQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("sg.AntiAliasingQuality 3"));
        GEngine->Exec(GetWorld(), TEXT("r.ScreenPercentage 100"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.AllowMaskedMaterials 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Nanite.ViewMeshLODBias.Offset 0.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 16"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.Allow 1"));
        GEngine->Exec(GetWorld(), TEXT("r.Lumen.Reflections.DownsampleFactor 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog.GridPixelSize 8"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog.GridSizeZ 128"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricCloud 1"));
        GEngine->Exec(GetWorld(), TEXT("r.VolumetricCloud.ViewRaySampleMaxCount 128"));
        GEngine->Exec(GetWorld(), TEXT("r.ViewDistanceScale 1.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.DistanceScale 1.0"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.MaxPhysicalPages 3072"));
        GEngine->Exec(GetWorld(), TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional -0.5"));
        GEngine->Exec(GetWorld(), TEXT("r.AmbientOcclusionLevels 3"));
    }
}

void AReclaimedFrontierHUD::OnClickCycleQuality()
{
    QualityLevel = (QualityLevel + 1) % 4;
    if (auto* GM = GetWorld() ? Cast<AReclaimedFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        GM->GetMutableUserSettings().QualityLevel = QualityLevel;
        GM->SaveUserSettingsToDisk();
    }
    if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
    {
        GUS->SetOverallScalabilityLevel(QualityLevel);
        GUS->ApplySettings(false);
    }
    ApplyQualityPreset(QualityLevel);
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
    Snapshot.bShowHud = bShowcaseOverride ? bShowcaseHud : (Mode == ERFUiMode::Playing || Mode == ERFUiMode::Benchmark2K);
    Snapshot.bShowSettings = (!bShowcaseOverride) && bShowSettings && (Mode == ERFUiMode::MainMenu || Mode == ERFUiMode::Paused);
    Snapshot.bShowMap = Snapshot.bShowHud && bShowMap;
    Snapshot.bShowJournal = Snapshot.bShowHud && bShowJournal;
    Snapshot.bShowInventory = Snapshot.bShowHud && bShowInventory;
    Snapshot.bShowQuickWheel = Snapshot.bShowHud && bShowQuickWheel;
    Snapshot.bShowArchiveModal = Snapshot.bShowHud && bShowArchiveModal;
    Snapshot.bShowDeathSummary = Snapshot.bShowHud && bShowDeathSummary;
    Snapshot.bShowDebug = Snapshot.bShowHud && bShowDebug;
    Snapshot.CraftCategoryIdx = CraftCategoryIdx;
    Snapshot.bHasCheckpoint = GM->HasCheckpointOnDisk();
    Snapshot.SaveSlotText = FText::FromString(FString::Printf(TEXT("当前档案：%s  (点击切换 1/2/3)"), *GM->GetSaveSlotSummary(GM->GetActiveSaveSlot())));
    Snapshot.ArchiveModalTitle = FText::FromString(ArchiveTitleStr);
    Snapshot.ArchiveModalBody = FText::FromString(ArchiveBodyStr);

    bool bDeadPerm = false;
    FString DeadCause;
    if (GM->ConsumeDeathChronicleTrigger(bDeadPerm, DeadCause))
    {
        bShowDeathSummary = true;
        Snapshot.bShowDeathSummary = true;
        DeathTitleStr = bDeadPerm ? TEXT("铁人陨落 · 荒野长眠") : TEXT("重伤昏厥 · 已拖回庇护所");
        const auto* Ses = GM->GetSession();
        const float DL = FMath::Max(60.0f, Ses->GetRegistry().tuning.dayLengthRealMinutes * 60.0f);
        const int32 Days = static_cast<int32>(Ses->GetGameTimeSeconds() / DL) + 1;
        DeathBodyStr = FString::Printf(
            TEXT("倒下原因：%s\n存活天数：第 %d 日\n解锁里程碑：%d / 10\n发现旧世档案：%d / 8\n砍伐林木：%d 棵  ·  狩猎：%d 只  ·  构筑：%d 处"),
            *DeadCause, Days,
            static_cast<int32>(Ses->GetUnlockedMilestones().size()),
            static_cast<int32>(Ses->GetDiscoveredArchives().size()),
            Ses->GetStats().treesFelled, Ses->GetStats().wildlifeKilled, Ses->GetStats().structuresBuilt);
        if (APlayerController* PC = GetOwningPlayerController())
        {
            FInputModeGameAndUI InputMode;
            InputMode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(InputMode);
            PC->bShowMouseCursor = true;
        }
    }
    Snapshot.DeathChronicleTitle = FText::FromString(DeathTitleStr);
    Snapshot.DeathChronicleBody = FText::FromString(DeathBodyStr);

    const TCHAR* QualNames[4] = { TEXT("性能 2K60"), TEXT("均衡"), TEXT("高 (推荐)"), TEXT("影视") };
    const TCHAR* ResNames[2] = { TEXT("1920×1080 (1080P)"), TEXT("2560×1440 (原生 2K)") };
    const auto& Us = GM->GetUserSettings();
    Snapshot.GraphicsSummaryText = FText::FromString(FString::Printf(
        TEXT("预设：%s | 上限：%d FPS | FOV %.0f° | 灵敏 %.1fx\n分辨率：%s\n音量：主 %.0f%% · 音效 %.0f%% · 环境音乐 %.0f%%"),
        QualNames[FMath::Clamp(QualityLevel, 0, 3)], FpsCap, Us.FovDeg, Us.MouseSensitivity,
        ResNames[FMath::Clamp(ResIndex, 0, 1)], Us.MasterVolume * 100.0f, Us.SfxVolume * 100.0f, Us.AmbientMusicVolume * 100.0f));

    const auto* Session = GM->GetSession();
    const auto& Aw = Session->GetAwakener();
    const auto& Vt = Aw.vitals;

    FString CompassStr = TEXT("N · 0°");
    if (APlayerController* PC = GetOwningPlayerController())
    {
        const float Yaw = FMath::Fmod(PC->GetControlRotation().Yaw + 360.0f, 360.0f);
        Snapshot.CompassYawDeg = Yaw;
        const float Bearing = FMath::Fmod(Yaw + 90.0f + 360.0f, 360.0f);
        const TCHAR* DirLabel = TEXT("N");
        if (Bearing >= 337.5f || Bearing < 22.5f) DirLabel = TEXT("N");
        else if (Bearing < 67.5f) DirLabel = TEXT("NE");
        else if (Bearing < 112.5f) DirLabel = TEXT("E");
        else if (Bearing < 157.5f) DirLabel = TEXT("SE");
        else if (Bearing < 202.5f) DirLabel = TEXT("S");
        else if (Bearing < 247.5f) DirLabel = TEXT("SW");
        else if (Bearing < 292.5f) DirLabel = TEXT("W");
        else DirLabel = TEXT("NW");
        CompassStr = FString::Printf(TEXT("%s  %.0f°"), DirLabel, Bearing);
    }
    Snapshot.CompassText = FText::FromString(CompassStr);

    FString ObjStr = TEXT("生火取暖 · 探索南岸");
    for (const auto& M : Session->GetRegistry().milestones)
    {
        if (!Session->HasMilestone(M.id))
        {
            ObjStr = UTF8_TO_TCHAR(M.title.c_str());
            break;
        }
    }
    if (Session->HasMilestone("M06_WATCHTOWER"))
    {
        ObjStr = Session->HasCrossedBridge()
            ? TEXT("营建北岸锻造营")
            : TEXT("修复断桥 · 跨岸北进");
    }
    Snapshot.ObjectiveText = FText::FromString(ObjStr);
    Snapshot.ObjectiveTitleText = Snapshot.ObjectiveText;

    const float DayLen = FMath::Max(60.0f, Session->GetRegistry().tuning.dayLengthRealMinutes * 60.0f);
    const int32 DayNum = static_cast<int32>(Session->GetGameTimeSeconds() / DayLen) + 1;
    const TCHAR* WName = Session->GetWeather() == ReclaimedFrontier::WeatherType::Rain ? TEXT("雨")
        : (Session->GetWeather() == ReclaimedFrontier::WeatherType::Fog ? TEXT("雾")
        : (Session->GetWeather() == ReclaimedFrontier::WeatherType::ColdSnap ? TEXT("寒") : TEXT("晴")));
    Snapshot.StatusLine = FText::FromString(FString::Printf(
        TEXT("第%d日·%s  |  %s %.0f°C  |  舒适 Lv.%d"),
        DayNum, Session->IsNight() ? TEXT("夜") : TEXT("昼"), WName,
        Session->GetAmbientTempC(), Session->GetCurrentShelterComfort()));
    Snapshot.bNightRaidActive = Session->HasPendingAttractionRaid();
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
    Snapshot.AmbientTempC = Session->GetAmbientTempC();
    Snapshot.FrostVignetteFrac = bHasCold ? 1.0f : FMath::Clamp((7.5f - Snapshot.AmbientTempC) / 10.0f, 0.0f, 1.0f);

    FString WellStr;
    if (Vt.wellFedActive) WellStr += TEXT(" · 饱腹振奋");
    if (Vt.wellRestedRemainingSec > 0.0f) WellStr += FString::Printf(TEXT(" · 安睡 Lv.%d"), Vt.wellRestedComfortLevel);
    Snapshot.VitalsText = FText::FromString(FString::Printf(
        TEXT("%.1f°C · 生命 %.0f%s"), Vt.bodyTempC, Vt.health, *WellStr));

    AReclaimedFrontierCharacter* Ch = Cast<AReclaimedFrontierCharacter>(GetOwningPawn());
    Snapshot.ContextPrompt = FText::FromString(Ch ? Ch->GetContextPrompt() : TEXT(""));
    Snapshot.ActiveHotbarSlot = Ch ? Ch->GetActiveHotbarSlot() : 0;
    Snapshot.bBuildPreviewActive = Ch && Ch->IsBuildPreviewActive();
    Snapshot.bGhostBuildMode = Ch && Ch->IsGhostBuildMode();
    Snapshot.bAimingBow = Ch && Ch->IsAimingBow();
    Snapshot.BowDrawFrac = Ch ? Ch->GetBowDrawFrac() : 0.0f;
    const FString BpDisplay = Ch ? GetBlueprintDisplayName(Ch->GetActiveBlueprintId()) : TEXT("石圈篝火");
    const float BuildYaw = Ch ? Ch->GetBuildYawDeg() : 0.0f;
    Snapshot.BuildBarText = FText::FromString(FString::Printf(
        TEXT("建造：%s (%.0f°) [%s]  ·  左键/G 放置 | B 换图 | 滚轮 旋转 | V 分步模式 | 右键 收起"),
        *BpDisplay, BuildYaw, Snapshot.bGhostBuildMode ? TEXT("分步幽灵") : TEXT("速建")));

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
    Snapshot.BagCapacityText = FText::FromString(FString::Printf(TEXT("行囊 %d / %d 格"), UsedSlots, Aw.slotCount));
    if (Snapshot.bShowDebug)
    {
        Snapshot.PerfAndSlotsText = FText::FromString(FString::Printf(
            TEXT("%.0f FPS  ·  (%.0fm, %.0fm)"),
            SmoothedFps, Aw.position.x, Aw.position.y));
    }
    else
    {
        Snapshot.PerfAndSlotsText = FText::FromString(FString::Printf(
            TEXT("(%.0fm, %.0fm)  ·  [M] 地图"), Aw.position.x, Aw.position.y));
    }
    Snapshot.InventoryLineText = Snapshot.BagCapacityText;

    // Always keep permanent top-right Minimap + full-screen Map position, heading & fog synced
    if (Snapshot.bShowHud || Snapshot.bShowMap)
    {
        const auto& Cart = Session->GetCartography();
        const int32 GridW = FMath::Max(1, Cart.gridWidth);
        const int32 GridH = FMath::Max(1, Cart.gridHeight);
        const float Extent = FMath::Max(1.0f, Cart.worldExtentMeters);
        const float Half = Extent * 0.5f;

        // World (Xm, Ym) -> UV (U East, V North->South)
        Snapshot.PlayerMapNormPos = FVector2D(
            FMath::Clamp((Aw.position.x + Half) / Extent, 0.02f, 0.98f),
            FMath::Clamp((Half - Aw.position.y) / Extent, 0.02f, 0.98f));
        if (APlayerController* PC = GetOwningPlayerController())
        {
            Snapshot.PlayerMapArrowDeg = 90.0f + PC->GetControlRotation().Yaw;
        }

        Snapshot.MarkerMapNormPositions.Reset();
        for (const auto& M : Cart.markers)
        {
            Snapshot.MarkerMapNormPositions.Add(FVector2D(
                FMath::Clamp((M.position.x + Half) / Extent, 0.02f, 0.98f),
                FMath::Clamp((Half - M.position.y) / Extent, 0.02f, 0.98f)));
        }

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
                    const uint8 FogAlpha = static_cast<uint8>(FMath::Clamp((1.0f - ClearFactor) * 168.0f, 0.0f, 255.0f));
                    Pixels[py * FogW + px] = FColor(16, 20, 18, FogAlpha);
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
            TEXT("已测绘 %.0f%% 河谷  ·  当前 (%.0fm, %.0fm)\n琥珀箭头为当前位置  ·  路标 %d 个"),
            100.0f * RevealedCount / TotalTiles, Aw.position.x, Aw.position.y, static_cast<int32>(Cart.markers.size())));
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

    if (Snapshot.bShowInventory)
    {
        Snapshot.InvSlots.SetNum(20);
        int32 FirstOccupied = -1;
        for (int32 i = 0; i < 20; ++i)
        {
            FRFInvSlotDisplay& D = Snapshot.InvSlots[i];
            if (i < static_cast<int32>(Aw.slots.size()) && Aw.slots[static_cast<size_t>(i)].occupied)
            {
                if (FirstOccupied < 0) FirstOccupied = i;
                const auto& St = Aw.slots[static_cast<size_t>(i)].stack;
                const auto* Def = Session->GetRegistry().FindItem(St.itemId);
                const FString IdStr = UTF8_TO_TCHAR(St.itemId.c_str());
                const FString NameStr = Def ? UTF8_TO_TCHAR(Def->name.c_str()) : IdStr;
                D.bOccupied = true;
                D.ItemId = IdStr;
                D.Count = St.count;
                D.Durability = St.durability;
                D.MaxDurability = Def ? Def->maxDurability : 0;
                D.bDamaged = St.damaged;
                D.ItemNameText = FText::FromString(NameStr);
                D.TitleText = FText::FromString(FString::Printf(TEXT("%s ×%d"), *NameStr, St.count));
                D.CategoryText = Def ? FText::FromString(GetItemCategoryDisplayName(Def->category)) : FText::FromString(TEXT("物品"));
                if (Def && Def->maxDurability > 0)
                {
                    D.SubText = FText::FromString(St.damaged ? TEXT("已损坏 · 需修复")
                        : FString::Printf(TEXT("耐久 %d / %d"), St.durability, Def->maxDurability));
                    D.ActionLabelText = FText::FromString(St.damaged ? TEXT("修复工具") : TEXT("装备物品"));
                }
                else
                {
                    D.SubText = FText::FromString(FString::Printf(TEXT("数量 ×%d"), St.count));
                    D.ActionLabelText = FText::FromString((Def && (Def->category == ReclaimedFrontier::ItemCategory::Food || Def->category == ReclaimedFrontier::ItemCategory::Drink || Def->category == ReclaimedFrontier::ItemCategory::Stew || Def->category == ReclaimedFrontier::ItemCategory::Medical))
                        ? TEXT("使用消耗") : TEXT("查看 / 装备"));
                }
                D.bHighlight = (St.itemId == "wpn_simple_bow" || St.itemId == "wpn_wood_spear" || St.itemId == "tool_stone_axe");
            }
            else
            {
                D.bOccupied = false;
                D.ItemId.Empty();
                D.Count = 0;
                D.Durability = 0;
                D.MaxDurability = 0;
                D.bDamaged = false;
                D.ItemNameText = FText::GetEmpty();
                D.TitleText = FText::GetEmpty();
                D.SubText = FText::GetEmpty();
                D.CategoryText = FText::GetEmpty();
                D.ActionLabelText = FText::GetEmpty();
                D.bHighlight = false;
            }
        }
        if (SelectedInvSlotIdx < 0 || SelectedInvSlotIdx >= 20 || !Snapshot.InvSlots[SelectedInvSlotIdx].bOccupied)
        {
            SelectedInvSlotIdx = (FirstOccupied >= 0) ? FirstOccupied : 0;
        }
        Snapshot.SelectedInvSlotIdx = SelectedInvSlotIdx;

        Snapshot.VisibleRecipes.Reset();
        for (const auto& Pair : Session->GetRegistry().recipes)
        {
            const auto& Rcp = Pair.second;
            if (Rcp.passive) continue;
            const auto* OutDef = Session->GetRegistry().FindItem(Rcp.outputItem);
            bool bMatchCat = (CraftCategoryIdx == 0);
            if (!bMatchCat && OutDef)
            {
                if (CraftCategoryIdx == 1 && (OutDef->category == ReclaimedFrontier::ItemCategory::Tool || OutDef->category == ReclaimedFrontier::ItemCategory::Gear || OutDef->category == ReclaimedFrontier::ItemCategory::Processed)) bMatchCat = true;
                if (CraftCategoryIdx == 2 && (OutDef->category == ReclaimedFrontier::ItemCategory::Weapon || OutDef->category == ReclaimedFrontier::ItemCategory::Ammo)) bMatchCat = true;
                if (CraftCategoryIdx == 3 && (OutDef->category == ReclaimedFrontier::ItemCategory::Food || OutDef->category == ReclaimedFrontier::ItemCategory::Stew || OutDef->category == ReclaimedFrontier::ItemCategory::Medical)) bMatchCat = true;
                if (CraftCategoryIdx == 4 && Rcp.tier >= 2) bMatchCat = true;
            }
            if (!bMatchCat) continue;

            FRFRecipeDisplay Row;
            Row.bValid = true;
            Row.RecipeId = UTF8_TO_TCHAR(Rcp.id.c_str());
            Row.OutputItemId = UTF8_TO_TCHAR(Rcp.outputItem.c_str());
            Row.TitleText = FText::FromString(GetRecipeFriendlyTitle(Row.RecipeId, OutDef ? UTF8_TO_TCHAR(OutDef->name.c_str()) : Row.RecipeId));
            Row.StationText = FText::FromString(GetStationDisplayName(Rcp.station));
            bool bCanCraft = true;
            FString IngStr;
            for (size_t idx = 0; idx < Rcp.ingredients.size(); ++idx)
            {
                const auto& Ing = Rcp.ingredients[idx];
                const int32 Have = Session->GetItemCount(Ing.itemId);
                if (Have < Ing.count) bCanCraft = false;
                const auto* IDef = Session->GetRegistry().FindItem(Ing.itemId);
                if (idx > 0) IngStr += TEXT("  ·  ");
                IngStr += FString::Printf(TEXT("%s %d/%d"),
                    IDef ? UTF8_TO_TCHAR(IDef->name.c_str()) : UTF8_TO_TCHAR(Ing.itemId.c_str()), Have, Ing.count);
            }
            Row.IngredientsText = FText::FromString(IngStr);
            Row.bCraftable = bCanCraft;
            Snapshot.VisibleRecipes.Add(Row);
            if (Snapshot.VisibleRecipes.Num() >= 8) break;
        }
    }
}
