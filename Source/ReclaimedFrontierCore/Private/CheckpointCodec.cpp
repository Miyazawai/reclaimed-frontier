#include "ReclaimedFrontier/CheckpointCodec.h"
#include "SimpleJson.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace ReclaimedFrontier {

using Detail::JsonParser;
using Detail::JsonValue;

namespace {

bool ReadFileToString(const std::string& path, std::string& out, std::string* err) {
    const std::filesystem::path fsPath(
        std::u8string(reinterpret_cast<const char8_t*>(path.data()), path.size()));
    std::ifstream in(fsPath, std::ios::binary);
    if (!in.is_open()) {
        if (err) *err = "Cannot open file: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool ParseJsonFile(const std::string& path, JsonValue& out, std::string* err) {
    std::string text;
    if (!ReadFileToString(path, text, err)) return false;
    JsonParser parser(text);
    if (!parser.Parse(out, err)) {
        if (err) *err = path + ": " + *err;
        return false;
    }
    return true;
}

ItemCategory ParseItemCategory(const std::string& s) {
    if (s == "RawMaterial") return ItemCategory::RawMaterial;
    if (s == "Processed") return ItemCategory::Processed;
    if (s == "Food") return ItemCategory::Food;
    if (s == "Drink") return ItemCategory::Drink;
    if (s == "Stew") return ItemCategory::Stew;
    if (s == "Medical") return ItemCategory::Medical;
    if (s == "Tool") return ItemCategory::Tool;
    if (s == "Weapon") return ItemCategory::Weapon;
    if (s == "Ammo") return ItemCategory::Ammo;
    if (s == "Gear") return ItemCategory::Gear;
    if (s == "Relic") return ItemCategory::Relic;
    return ItemCategory::RawMaterial;
}

StewBuffType ParseStewBuff(const std::string& s) {
    if (s == "ColdResist") return StewBuffType::ColdResist;
    if (s == "CureAccelerate") return StewBuffType::CureAccelerate;
    return StewBuffType::None;
}

CraftingStation ParseStation(const std::string& s) {
    if (s == "Hand") return CraftingStation::Hand;
    if (s == "Campfire") return CraftingStation::Campfire;
    if (s == "Workbench") return CraftingStation::Workbench;
    if (s == "Hearth") return CraftingStation::Hearth;
    if (s == "TanningRack") return CraftingStation::TanningRack;
    if (s == "DryingRack") return CraftingStation::DryingRack;
    if (s == "CharcoalKiln") return CraftingStation::CharcoalKiln;
    if (s == "ClayKiln") return CraftingStation::ClayKiln;
    if (s == "Smelter") return CraftingStation::Smelter;
    if (s == "Forge") return CraftingStation::Forge;
    return CraftingStation::Hand;
}

StructureTrack ParseTrack(const std::string& s) {
    if (s == "FieldBlueprint") return StructureTrack::FieldBlueprint;
    if (s == "Modular") return StructureTrack::Modular;
    if (s == "RelicModular") return StructureTrack::RelicModular;
    if (s == "Facility") return StructureTrack::Facility;
    return StructureTrack::FieldBlueprint;
}

StructureKind ParseStructureKind(const std::string& s) {
    if (s == "LeanTo") return StructureKind::LeanTo;
    if (s == "Campfire") return StructureKind::Campfire;
    if (s == "Station") return StructureKind::Station;
    if (s == "FishTrap") return StructureKind::FishTrap;
    if (s == "FarmPlot") return StructureKind::FarmPlot;
    if (s == "RainCollector") return StructureKind::RainCollector;
    if (s == "Foundation") return StructureKind::Foundation;
    if (s == "Wall") return StructureKind::Wall;
    if (s == "Railing") return StructureKind::Railing;
    if (s == "Floor") return StructureKind::Floor;
    if (s == "Stairs") return StructureKind::Stairs;
    if (s == "Doorway") return StructureKind::Doorway;
    if (s == "Roof") return StructureKind::Roof;
    if (s == "Fence") return StructureKind::Fence;
    if (s == "Hearth") return StructureKind::Hearth;
    if (s == "Fireplace") return StructureKind::Fireplace;
    if (s == "Bed") return StructureKind::Bed;
    if (s == "Storage") return StructureKind::Storage;
    return StructureKind::LeanTo;
}

} // namespace

bool CheckpointCodec::LoadDataFromDirectory(
    const std::string& dataDir,
    DataRegistry& outRegistry,
    std::string* outError) {

    outRegistry = DataRegistry{};
    const std::string base = (!dataDir.empty() && (dataDir.back() == '/' || dataDir.back() == '\\'))
        ? dataDir
        : (dataDir + "/");

    // 1. global_tuning.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "global_tuning.json", root, outError)) return false;
        auto& t = outRegistry.tuning;
        t.dayLengthRealMinutes = static_cast<float>(root.GetNumber("DayLengthRealMinutes", 48.0));
        t.dayRatio = static_cast<float>(root.GetNumber("DayRatio", 0.6666667));
        t.hungerFullToWarnMinutes = static_cast<float>(root.GetNumber("HungerFullToWarnMinutes", 72.0));
        t.thirstFullToWarnMinutes = static_cast<float>(root.GetNumber("ThirstFullToWarnMinutes", 48.0));
        t.wellFedThreshold = static_cast<float>(root.GetNumber("WellFedThreshold", 0.70));
        t.wellFedMaxStaminaBonus = static_cast<float>(root.GetNumber("WellFedMaxStaminaBonus", 0.20));
        t.wellFedStaminaRegenBonus = static_cast<float>(root.GetNumber("WellFedStaminaRegenBonus", 0.25));
        t.rainSoakMinutes = static_cast<float>(root.GetNumber("RainSoakMinutes", 1.0));
        t.wetColdHypothermiaMinutes = static_cast<float>(root.GetNumber("WetColdHypothermiaMinutes", 10.0));
        t.fireDrySeconds = static_cast<float>(root.GetNumber("FireDrySeconds", 15.0));
        t.baseInventorySlots = root.GetInt("BaseInventorySlots", 12);
        t.grassPackSlots = root.GetInt("GrassPackSlots", 20);
        t.leatherPackSlots = root.GetInt("LeatherPackSlots", 30);
        t.woodSledSlots = root.GetInt("WoodSledSlots", 18);
        t.fireFullBurnMinutes = static_cast<float>(root.GetNumber("FireFullBurnMinutes", 16.0));
        t.shelterSanctuaryRadiusMeters = static_cast<float>(root.GetNumber("ShelterSanctuaryRadiusMeters", 25.0));
        t.attractionRaidThreshold = static_cast<float>(root.GetNumber("AttractionRaidThreshold", 40.0));
        t.attractionRaidCooldownGameDays = static_cast<float>(root.GetNumber("AttractionRaidCooldownGameDays", 2.0));
    }

    // 2. items.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "items.json", root, outError)) return false;
        const JsonValue* arr = root.Find("items");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "items.json missing items array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            ItemDef d;
            d.id = el.GetString("id");
            d.name = el.GetString("name");
            d.category = ParseItemCategory(el.GetString("category"));
            d.maxStack = el.GetInt("maxStack", 1);
            d.spoilGameDays = static_cast<float>(el.GetNumber("spoilGameDays", 0.0));
            d.maxDurability = el.GetInt("maxDurability", 0);
            d.tier = el.GetInt("tier", 1);
            d.relicGear = el.GetBool("relicGear", false);
            d.hungerGain = static_cast<float>(el.GetNumber("hungerGain", 0.0));
            d.thirstGain = static_cast<float>(el.GetNumber("thirstGain", 0.0));
            d.stewBuff = ParseStewBuff(el.GetString("stewBuff"));
            d.stewDurationSec = static_cast<float>(el.GetNumber("stewDurationSec", 0.0));
            d.attractsPredators = el.GetBool("attractsPredators", false);
            d.repairMat = el.GetString("repairMat");
            d.repairCount = el.GetInt("repairCount", 0);
            outRegistry.items[d.id] = std::move(d);
        }
    }

    // 3. recipes.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "recipes.json", root, outError)) return false;
        const JsonValue* arr = root.Find("recipes");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "recipes.json missing recipes array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            RecipeDef r;
            r.id = el.GetString("id");
            r.outputItem = el.GetString("outputItem");
            r.outputCount = el.GetInt("outputCount", 1);
            r.tier = el.GetInt("tier", 1);
            r.station = ParseStation(el.GetString("station"));
            r.durationSec = static_cast<float>(el.GetNumber("durationSec", 0.0));
            r.passive = el.GetBool("passive", false);
            const JsonValue* ing = el.Find("ingredients");
            if (ing && ing->IsArray()) {
                for (const auto& ie : ing->arrVal) {
                    r.ingredients.push_back({ ie.GetString("item"), ie.GetInt("count", 1) });
                }
            }
            outRegistry.recipes[r.id] = std::move(r);
        }
    }

    // 4. structures.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "structures.json", root, outError)) return false;
        const JsonValue* arr = root.Find("structures");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "structures.json missing structures array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            StructureDef s;
            s.id = el.GetString("id");
            s.name = el.GetString("name");
            s.track = ParseTrack(el.GetString("track"));
            s.kind = ParseStructureKind(el.GetString("kind"));
            s.supportProvided = el.GetInt("supportProvided", 0);
            s.supportRequired = el.GetInt("supportRequired", 0);
            s.rainImmune = el.GetBool("rainImmune", false);
            s.enablesRest = el.GetBool("enablesRest", false);
            s.comfortTag = el.GetString("comfortTag");
            const JsonValue* costs = el.Find("costs");
            if (costs && costs->IsArray()) {
                for (const auto& ce : costs->arrVal) {
                    s.costs.push_back({ ce.GetString("item"), ce.GetInt("count", 1) });
                }
            }
            outRegistry.structures[s.id] = std::move(s);
        }
    }

    // 5. crops.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "crops.json", root, outError)) return false;
        const JsonValue* arr = root.Find("crops");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "crops.json missing crops array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            CropDef c;
            c.id = el.GetString("id");
            c.name = el.GetString("name");
            c.growGameDays = static_cast<float>(el.GetNumber("growGameDays", 1.0));
            c.regrowGameDays = static_cast<float>(el.GetNumber("regrowGameDays", 0.0));
            c.yieldItem = el.GetString("yieldItem");
            c.yieldCount = el.GetInt("yieldCount", 1);
            c.seedBonusMin = el.GetInt("seedBonusMin", 0);
            c.seedBonusMax = el.GetInt("seedBonusMax", 1);
            outRegistry.crops[c.id] = std::move(c);
        }
    }

    // 6. wildlife.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "wildlife.json", root, outError)) return false;
        const JsonValue* arr = root.Find("species");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "wildlife.json missing species array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            WildlifeDef w;
            w.id = el.GetString("id");
            w.name = el.GetString("name");
            w.maxHealth = static_cast<float>(el.GetNumber("maxHealth", 10.0));
            w.hostile = el.GetBool("hostile", false);
            w.fearsTorch = el.GetBool("fearsTorch", false);
            w.respawnGameDays = static_cast<float>(el.GetNumber("respawnGameDays", 1.0));
            const JsonValue* drops = el.Find("drops");
            if (drops && drops->IsArray()) {
                for (const auto& de : drops->arrVal) {
                    w.drops.push_back({ de.GetString("item"), de.GetInt("count", 1) });
                }
            }
            outRegistry.wildlife[w.id] = std::move(w);
        }
    }

    // 7. journal_milestones.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "journal_milestones.json", root, outError)) return false;
        const JsonValue* arr = root.Find("milestones");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "journal_milestones.json missing milestones array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            JournalMilestoneDef m;
            m.id = el.GetString("id");
            m.phase = el.GetString("phase");
            m.title = el.GetString("title");
            m.note = el.GetString("note");
            outRegistry.milestones.push_back(std::move(m));
        }
    }

    // 8. archives.json
    {
        JsonValue root;
        if (!ParseJsonFile(base + "archives.json", root, outError)) return false;
        const JsonValue* arr = root.Find("archives");
        if (!arr || !arr->IsArray()) {
            if (outError) *outError = "archives.json missing archives array";
            return false;
        }
        for (const auto& el : arr->arrVal) {
            ArchiveEntryDef a;
            a.id = el.GetString("id");
            a.zone = el.GetInt("zone", 1);
            a.location = el.GetString("location");
            a.text = el.GetString("text");
            outRegistry.archives.push_back(std::move(a));
        }
    }

    return true;
}

std::string CheckpointCodec::SerializeCheckpoint(const SurvivalSession&) {
    return "";
}

bool CheckpointCodec::DeserializeCheckpoint(
    const std::string&,
    const DataRegistry&,
    SurvivalSession&,
    std::string* outError) {
    if (outError) *outError = "Not implemented yet";
    return false;
}

} // namespace ReclaimedFrontier
