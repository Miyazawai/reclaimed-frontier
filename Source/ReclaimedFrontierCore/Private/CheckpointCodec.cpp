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

namespace {

void WriteEscapedString(std::ostringstream& os, const std::string& s) {
    os << '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\b': os << "\\b"; break;
            case '\f': os << "\\f"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default:
                if (c < 0x20) {
                    os << "\\u00";
                    const char* hex = "0123456789abcdef";
                    os << hex[(c >> 4) & 0xF] << hex[c & 0xF];
                } else {
                    os << static_cast<char>(c);
                }
                break;
        }
    }
    os << '"';
}

void WritePosition(std::ostringstream& os, WorldPosition p) {
    os << "{\"x\":" << p.x << ",\"y\":" << p.y << ",\"z\":" << p.z << "}";
}

WorldPosition ReadPosition(const JsonValue* obj, WorldPosition def = {}) {
    if (!obj || !obj->IsObject()) return def;
    return {
        static_cast<float>(obj->GetNumber("x", def.x)),
        static_cast<float>(obj->GetNumber("y", def.y)),
        static_cast<float>(obj->GetNumber("z", def.z))
    };
}

void WriteSlots(std::ostringstream& os, const std::vector<InventorySlot>& slots) {
    os << '[';
    for (size_t i = 0; i < slots.size(); ++i) {
        if (i > 0) os << ',';
        const auto& s = slots[i];
        os << "{\"occupied\":" << (s.occupied ? "true" : "false")
           << ",\"itemId\":";
        WriteEscapedString(os, s.stack.itemId);
        os << ",\"count\":" << s.stack.count
           << ",\"durability\":" << s.stack.durability
           << ",\"damaged\":" << (s.stack.damaged ? "true" : "false")
           << ",\"ageSec\":" << s.stack.ageSec << "}";
    }
    os << ']';
}

void ReadSlots(const JsonValue* arr, std::vector<InventorySlot>& out, int expectedSize) {
    out.clear();
    if (arr && arr->IsArray()) {
        for (const auto& el : arr->arrVal) {
            InventorySlot s;
            s.occupied = el.GetBool("occupied", false);
            s.stack.itemId = el.GetString("itemId");
            s.stack.count = el.GetInt("count", 0);
            s.stack.durability = el.GetInt("durability", 0);
            s.stack.damaged = el.GetBool("damaged", false);
            s.stack.ageSec = static_cast<float>(el.GetNumber("ageSec", 0.0));
            out.push_back(std::move(s));
        }
    }
    if (expectedSize > 0 && static_cast<int>(out.size()) < expectedSize) {
        out.resize(static_cast<size_t>(expectedSize));
    }
}

void WriteStringArray(std::ostringstream& os, const std::vector<std::string>& items) {
    os << '[';
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) os << ',';
        WriteEscapedString(os, items[i]);
    }
    os << ']';
}

void ReadStringArray(const JsonValue* arr, std::vector<std::string>& out) {
    out.clear();
    if (!arr || !arr->IsArray()) return;
    for (const auto& el : arr->arrVal) {
        if (el.IsString()) out.push_back(el.strVal);
    }
}

} // namespace

std::string CheckpointCodec::SerializeCheckpoint(const SurvivalSession& session) {
    std::ostringstream os;
    os.precision(9);
    os << "{";
    os << "\"version\":1";
    os << ",\"permadeath\":" << (session.permadeath_ ? "true" : "false");
    os << ",\"gameOver\":" << (session.gameOver_ ? "true" : "false");
    os << ",\"gameTimeSeconds\":" << session.gameTimeSeconds_;
    os << ",\"weather\":" << static_cast<int>(session.weather_);
    os << ",\"elevationMeters\":" << session.elevationMeters_;
    os << ",\"lastAttractionRaidGameSec\":" << session.lastAttractionRaidGameSec_;
    os << ",\"pendingAttractionRaid\":" << (session.pendingAttractionRaid_ ? "true" : "false");
    os << ",\"attractionRaidCount\":" << session.attractionRaidCount_;
    os << ",\"bridgeCrossed\":" << (session.bridgeCrossed_ ? "true" : "false");
    os << ",\"watchtowerClimbed\":" << (session.watchtowerClimbed_ ? "true" : "false");
    os << ",\"signalRestored\":" << (session.signalRestored_ ? "true" : "false");
    os << ",\"nextIdCounter\":" << session.nextIdCounter_;
    os << ",\"stats\":{\"treesFelled\":" << session.stats_.treesFelled
       << ",\"wildlifeKilled\":" << session.stats_.wildlifeKilled
       << ",\"structuresBuilt\":" << session.stats_.structuresBuilt
       << ",\"deathCount\":" << session.stats_.deathCount << "}";

    const auto& aw = session.awakener_;
    os << ",\"awakener\":{";
    os << "\"position\":"; WritePosition(os, aw.position);
    os << ",\"crouching\":" << (aw.crouching ? "true" : "false");
    os << ",\"holdingLitTorch\":" << (aw.holdingLitTorch ? "true" : "false");
    os << ",\"slotCount\":" << aw.slotCount;
    os << ",\"slots\":"; WriteSlots(os, aw.slots);
    os << ",\"woodSledUnlocked\":" << (aw.woodSledUnlocked ? "true" : "false");
    os << ",\"sledSlots\":"; WriteSlots(os, aw.sledSlots);
    os << ",\"furCoatDurability\":" << aw.furCoatDurability;
    os << ",\"activeStewBuff\":" << static_cast<int>(aw.activeStewBuff);
    os << ",\"stewBuffRemainingSec\":" << aw.stewBuffRemainingSec;

    const auto& vt = aw.vitals;
    os << ",\"vitals\":{"
       << "\"health\":" << vt.health
       << ",\"maxHealth\":" << vt.maxHealth
       << ",\"stamina\":" << vt.stamina
       << ",\"maxStamina\":" << vt.maxStamina
       << ",\"hunger\":" << vt.hunger
       << ",\"thirst\":" << vt.thirst
       << ",\"bodyTempC\":" << vt.bodyTempC
       << ",\"ambientTempC\":" << vt.ambientTempC
       << ",\"staminaRegenMultiplier\":" << vt.staminaRegenMultiplier
       << ",\"staminaCostMultiplier\":" << vt.staminaCostMultiplier
       << ",\"wellFedActive\":" << (vt.wellFedActive ? "true" : "false")
       << ",\"wellRestedRemainingSec\":" << vt.wellRestedRemainingSec
       << ",\"wellRestedComfortLevel\":" << vt.wellRestedComfortLevel
       << ",\"wellRestedColdBonusC\":" << vt.wellRestedColdBonusC
       << ",\"wetProgressSec\":" << vt.wetProgressSec
       << ",\"dryProgressSec\":" << vt.dryProgressSec
       << ",\"hypothermiaProgressSec\":" << vt.hypothermiaProgressSec
       << ",\"infectionProgressSec\":" << vt.infectionProgressSec
       << "}";

    os << ",\"afflictions\":[";
    for (size_t i = 0; i < aw.afflictions.size(); ++i) {
        if (i > 0) os << ',';
        os << static_cast<int>(aw.afflictions[i]);
    }
    os << "]}";

    os << ",\"structures\":[";
    for (size_t i = 0; i < session.structures_.size(); ++i) {
        if (i > 0) os << ',';
        const auto& s = session.structures_[i];
        os << "{\"placedId\":"; WriteEscapedString(os, s.placedId);
        os << ",\"structureId\":"; WriteEscapedString(os, s.structureId);
        os << ",\"position\":"; WritePosition(os, s.position);
        os << ",\"gridX\":" << s.gridX << ",\"gridY\":" << s.gridY << ",\"gridZ\":" << s.gridZ;
        os << ",\"facingYawDeg\":" << s.facingYawDeg;
        os << ",\"durability\":" << s.durability << ",\"maxDurability\":" << s.maxDurability;
        os << ",\"fuelRemainingSec\":" << s.fuelRemainingSec;
        os << ",\"doorOpen\":" << (s.doorOpen ? "true" : "false");
        os << ",\"underConstruction\":" << (s.underConstruction ? "true" : "false");
        os << ",\"buildStepsCompleted\":" << s.buildStepsCompleted;
        os << ",\"buildStepsTotal\":" << s.buildStepsTotal;
        os << ",\"storedRawMeatCount\":" << s.storedRawMeatCount;
        os << ",\"cookSlots\":[";
        for (size_t j = 0; j < s.cookSlots.size(); ++j) {
            if (j > 0) os << ',';
            const auto& cs = s.cookSlots[j];
            os << "{\"occupied\":" << (cs.occupied ? "true" : "false")
               << ",\"cookProgressSec\":" << cs.cookProgressSec
               << ",\"cooked\":" << (cs.cooked ? "true" : "false")
               << ",\"burnt\":" << (cs.burnt ? "true" : "false") << "}";
        }
        os << "]";
        os << ",\"farmSlots\":[";
        for (size_t j = 0; j < s.farmSlots.size(); ++j) {
            if (j > 0) os << ',';
            const auto& f = s.farmSlots[j];
            os << "{\"occupied\":" << (f.occupied ? "true" : "false")
               << ",\"cropId\":"; WriteEscapedString(os, f.cropId);
            os << ",\"progress\":" << f.progress
               << ",\"readyToHarvest\":" << (f.readyToHarvest ? "true" : "false") << "}";
        }
        os << "]}";
    }
    os << "]";

    os << ",\"wildlife\":[";
    for (size_t i = 0; i < session.wildlife_.size(); ++i) {
        if (i > 0) os << ',';
        const auto& w = session.wildlife_[i];
        os << "{\"entityId\":"; WriteEscapedString(os, w.entityId);
        os << ",\"speciesId\":"; WriteEscapedString(os, w.speciesId);
        os << ",\"position\":"; WritePosition(os, w.position);
        os << ",\"homePosition\":"; WritePosition(os, w.homePosition);
        os << ",\"health\":" << w.health
           << ",\"alive\":" << (w.alive ? "true" : "false")
           << ",\"alerted\":" << (w.alerted ? "true" : "false")
           << ",\"fleeing\":" << (w.fleeing ? "true" : "false")
           << ",\"wounded\":" << (w.wounded ? "true" : "false")
           << ",\"bloodTrailActive\":" << (w.bloodTrailActive ? "true" : "false")
           << ",\"skinned\":" << (w.skinned ? "true" : "false")
           << ",\"respawnAtSec\":" << w.respawnAtSec << "}";
    }
    os << "]";

    os << ",\"resourceNodes\":[";
    for (size_t i = 0; i < session.resourceNodes_.size(); ++i) {
        if (i > 0) os << ',';
        const auto& n = session.resourceNodes_[i];
        os << "{\"id\":"; WriteEscapedString(os, n.id);
        os << ",\"itemId\":"; WriteEscapedString(os, n.itemId);
        os << ",\"yieldCount\":" << n.yieldCount;
        os << ",\"position\":"; WritePosition(os, n.position);
        os << ",\"harvested\":" << (n.harvested ? "true" : "false")
           << ",\"respawnAtSec\":" << n.respawnAtSec
           << ",\"hitsRemaining\":" << n.hitsRemaining
           << ",\"maxHits\":" << n.maxHits << "}";
    }
    os << "]";

    os << ",\"relics\":[";
    for (size_t i = 0; i < session.relics_.size(); ++i) {
        if (i > 0) os << ',';
        const auto& r = session.relics_[i];
        os << "{\"id\":"; WriteEscapedString(os, r.id);
        os << ",\"itemId\":"; WriteEscapedString(os, r.itemId);
        os << ",\"position\":"; WritePosition(os, r.position);
        os << ",\"collected\":" << (r.collected ? "true" : "false")
           << ",\"requiresBridgeCrossed\":" << (r.requiresBridgeCrossed ? "true" : "false") << "}";
    }
    os << "]";

    os << ",\"passiveJobs\":[";
    for (size_t i = 0; i < session.passiveJobs_.size(); ++i) {
        if (i > 0) os << ',';
        const auto& p = session.passiveJobs_[i];
        os << "{\"jobId\":"; WriteEscapedString(os, p.jobId);
        os << ",\"stationPlacedId\":"; WriteEscapedString(os, p.stationPlacedId);
        os << ",\"recipeId\":"; WriteEscapedString(os, p.recipeId);
        os << ",\"elapsedSec\":" << p.elapsedSec
           << ",\"durationSec\":" << p.durationSec
           << ",\"completed\":" << (p.completed ? "true" : "false")
           << ",\"collected\":" << (p.collected ? "true" : "false") << "}";
    }
    os << "]";

    const auto& cart = session.cartography_;
    os << ",\"cartography\":{"
       << "\"gridWidth\":" << cart.gridWidth
       << ",\"gridHeight\":" << cart.gridHeight
       << ",\"worldExtentMeters\":" << cart.worldExtentMeters
       << ",\"revealedTiles\":[";
    for (size_t i = 0; i < cart.revealedTiles.size(); ++i) {
        if (i > 0) os << ',';
        os << (cart.revealedTiles[i] ? 1 : 0);
    }
    os << "],\"markers\":[";
    for (size_t i = 0; i < cart.markers.size(); ++i) {
        if (i > 0) os << ',';
        os << "{\"id\":"; WriteEscapedString(os, cart.markers[i].id);
        os << ",\"label\":"; WriteEscapedString(os, cart.markers[i].label);
        os << ",\"position\":"; WritePosition(os, cart.markers[i].position);
        os << "}";
    }
    os << "]}";

    os << ",\"unlockedMilestones\":"; WriteStringArray(os, session.unlockedMilestones_);
    os << ",\"discoveredArchives\":"; WriteStringArray(os, session.discoveredArchives_);
    os << "}";
    return os.str();
}

bool CheckpointCodec::DeserializeCheckpoint(
    const std::string& jsonText,
    const DataRegistry& registry,
    SurvivalSession& outSession,
    std::string* outError) {

    JsonValue root;
    JsonParser parser(jsonText);
    if (!parser.Parse(root, outError)) {
        return false;
    }
    if (!root.IsObject() || root.GetInt("version", 0) != 1) {
        if (outError) *outError = "Unsupported checkpoint format or version";
        return false;
    }

    SurvivalSession next(registry);
    next.permadeath_ = root.GetBool("permadeath", false);
    next.gameOver_ = root.GetBool("gameOver", false);
    if (next.permadeath_ && next.gameOver_) {
        if (outError) *outError = "Permadeath save is permanently locked";
        return false;
    }
    next.gameTimeSeconds_ = root.GetNumber("gameTimeSeconds", 0.0);
    next.weather_ = static_cast<WeatherType>(root.GetInt("weather", 0));
    next.elevationMeters_ = static_cast<float>(root.GetNumber("elevationMeters", 60.0));
    next.lastAttractionRaidGameSec_ = root.GetNumber("lastAttractionRaidGameSec", -1e9);
    next.pendingAttractionRaid_ = root.GetBool("pendingAttractionRaid", false);
    next.attractionRaidCount_ = root.GetInt("attractionRaidCount", 0);
    next.bridgeCrossed_ = root.GetBool("bridgeCrossed", false);
    next.watchtowerClimbed_ = root.GetBool("watchtowerClimbed", false);
    next.signalRestored_ = root.GetBool("signalRestored", false);
    next.nextIdCounter_ = root.GetInt("nextIdCounter", 1);
    if (const JsonValue* st = root.Find("stats"); st && st->IsObject()) {
        next.stats_.treesFelled = st->GetInt("treesFelled", 0);
        next.stats_.wildlifeKilled = st->GetInt("wildlifeKilled", 0);
        next.stats_.structuresBuilt = st->GetInt("structuresBuilt", 0);
        next.stats_.deathCount = st->GetInt("deathCount", 0);
    }
    next.lastCheckpointJson_ = jsonText;

    const JsonValue* awObj = root.Find("awakener");
    if (!awObj || !awObj->IsObject()) {
        if (outError) *outError = "Missing awakener state";
        return false;
    }
    auto& aw = next.awakener_;
    aw.position = ReadPosition(awObj->Find("position"));
    aw.crouching = awObj->GetBool("crouching", false);
    aw.holdingLitTorch = awObj->GetBool("holdingLitTorch", false);
    aw.slotCount = awObj->GetInt("slotCount", registry.tuning.baseInventorySlots);
    ReadSlots(awObj->Find("slots"), aw.slots, aw.slotCount);
    aw.woodSledUnlocked = awObj->GetBool("woodSledUnlocked", false);
    ReadSlots(awObj->Find("sledSlots"), aw.sledSlots, registry.tuning.woodSledSlots);
    aw.furCoatDurability = static_cast<float>(awObj->GetNumber("furCoatDurability", 0.0));
    aw.activeStewBuff = static_cast<StewBuffType>(awObj->GetInt("activeStewBuff", 0));
    aw.stewBuffRemainingSec = static_cast<float>(awObj->GetNumber("stewBuffRemainingSec", 0.0));

    if (const JsonValue* vtObj = awObj->Find("vitals"); vtObj && vtObj->IsObject()) {
        auto& vt = aw.vitals;
        vt.health = static_cast<float>(vtObj->GetNumber("health", 100.0));
        vt.maxHealth = static_cast<float>(vtObj->GetNumber("maxHealth", 100.0));
        vt.stamina = static_cast<float>(vtObj->GetNumber("stamina", 100.0));
        vt.maxStamina = static_cast<float>(vtObj->GetNumber("maxStamina", 100.0));
        vt.hunger = static_cast<float>(vtObj->GetNumber("hunger", 100.0));
        vt.thirst = static_cast<float>(vtObj->GetNumber("thirst", 100.0));
        vt.bodyTempC = static_cast<float>(vtObj->GetNumber("bodyTempC", 37.0));
        vt.ambientTempC = static_cast<float>(vtObj->GetNumber("ambientTempC", 18.0));
        vt.staminaRegenMultiplier = static_cast<float>(vtObj->GetNumber("staminaRegenMultiplier", 1.0));
        vt.staminaCostMultiplier = static_cast<float>(vtObj->GetNumber("staminaCostMultiplier", 1.0));
        vt.wellFedActive = vtObj->GetBool("wellFedActive", false);
        vt.wellRestedRemainingSec = static_cast<float>(vtObj->GetNumber("wellRestedRemainingSec", 0.0));
        vt.wellRestedComfortLevel = vtObj->GetInt("wellRestedComfortLevel", 0);
        vt.wellRestedColdBonusC = static_cast<float>(vtObj->GetNumber("wellRestedColdBonusC", 0.0));
        vt.wetProgressSec = static_cast<float>(vtObj->GetNumber("wetProgressSec", 0.0));
        vt.dryProgressSec = static_cast<float>(vtObj->GetNumber("dryProgressSec", 0.0));
        vt.hypothermiaProgressSec = static_cast<float>(vtObj->GetNumber("hypothermiaProgressSec", 0.0));
        vt.infectionProgressSec = static_cast<float>(vtObj->GetNumber("infectionProgressSec", 0.0));
    }

    if (const JsonValue* affArr = awObj->Find("afflictions"); affArr && affArr->IsArray()) {
        for (const auto& el : affArr->arrVal) {
            if (el.IsNumber()) {
                aw.afflictions.push_back(static_cast<AfflictionType>(static_cast<int>(el.numVal)));
            }
        }
    }

    if (const JsonValue* stArr = root.Find("structures"); stArr && stArr->IsArray()) {
        for (const auto& el : stArr->arrVal) {
            PlacedStructure ps;
            ps.placedId = el.GetString("placedId");
            ps.structureId = el.GetString("structureId");
            ps.position = ReadPosition(el.Find("position"));
            ps.gridX = el.GetInt("gridX", 0);
            ps.gridY = el.GetInt("gridY", 0);
            ps.gridZ = el.GetInt("gridZ", 0);
            ps.facingYawDeg = static_cast<float>(el.GetNumber("facingYawDeg", 0.0));
            ps.durability = static_cast<float>(el.GetNumber("durability", 100.0));
            ps.maxDurability = static_cast<float>(el.GetNumber("maxDurability", 100.0));
            ps.fuelRemainingSec = static_cast<float>(el.GetNumber("fuelRemainingSec", 0.0));
            ps.doorOpen = el.GetBool("doorOpen", false);
            ps.underConstruction = el.GetBool("underConstruction", false);
            ps.buildStepsCompleted = el.GetInt("buildStepsCompleted", 0);
            ps.buildStepsTotal = el.GetInt("buildStepsTotal", 0);
            ps.storedRawMeatCount = el.GetInt("storedRawMeatCount", 0);
            if (const JsonValue* csArr = el.Find("cookSlots"); csArr && csArr->IsArray()) {
                for (const auto& cel : csArr->arrVal) {
                    CookSlot cs;
                    cs.occupied = cel.GetBool("occupied", false);
                    cs.cookProgressSec = static_cast<float>(cel.GetNumber("cookProgressSec", 0.0));
                    cs.cooked = cel.GetBool("cooked", false);
                    cs.burnt = cel.GetBool("burnt", false);
                    ps.cookSlots.push_back(cs);
                }
            }
            if (const JsonValue* fsArr = el.Find("farmSlots"); fsArr && fsArr->IsArray()) {
                for (const auto& fel : fsArr->arrVal) {
                    PlantedCrop pc;
                    pc.occupied = fel.GetBool("occupied", false);
                    pc.cropId = fel.GetString("cropId");
                    pc.progress = static_cast<float>(fel.GetNumber("progress", 0.0));
                    pc.readyToHarvest = fel.GetBool("readyToHarvest", false);
                    ps.farmSlots.push_back(std::move(pc));
                }
            }
            next.structures_.push_back(std::move(ps));
        }
    }

    if (const JsonValue* wArr = root.Find("wildlife"); wArr && wArr->IsArray()) {
        for (const auto& el : wArr->arrVal) {
            WildlifeEntity w;
            w.entityId = el.GetString("entityId");
            w.speciesId = el.GetString("speciesId");
            w.position = ReadPosition(el.Find("position"));
            w.homePosition = ReadPosition(el.Find("homePosition"), w.position);
            w.health = static_cast<float>(el.GetNumber("health", 10.0));
            w.alive = el.GetBool("alive", true);
            w.alerted = el.GetBool("alerted", false);
            w.fleeing = el.GetBool("fleeing", false);
            w.wounded = el.GetBool("wounded", false);
            w.bloodTrailActive = el.GetBool("bloodTrailActive", false);
            w.skinned = el.GetBool("skinned", false);
            w.respawnAtSec = el.GetNumber("respawnAtSec", 0.0);
            next.wildlife_.push_back(std::move(w));
        }
    }

    if (const JsonValue* nArr = root.Find("resourceNodes"); nArr && nArr->IsArray()) {
        for (const auto& el : nArr->arrVal) {
            ResourceNode n;
            n.id = el.GetString("id");
            n.itemId = el.GetString("itemId");
            n.yieldCount = el.GetInt("yieldCount", 1);
            n.position = ReadPosition(el.Find("position"));
            n.harvested = el.GetBool("harvested", false);
            n.respawnAtSec = el.GetNumber("respawnAtSec", 0.0);
            n.hitsRemaining = el.GetInt("hitsRemaining", 1);
            n.maxHits = el.GetInt("maxHits", 1);
            next.resourceNodes_.push_back(std::move(n));
        }
    }

    if (const JsonValue* rArr = root.Find("relics"); rArr && rArr->IsArray()) {
        for (const auto& el : rArr->arrVal) {
            RelicNode r;
            r.id = el.GetString("id");
            r.itemId = el.GetString("itemId");
            r.position = ReadPosition(el.Find("position"));
            r.collected = el.GetBool("collected", false);
            r.requiresBridgeCrossed = el.GetBool("requiresBridgeCrossed", false);
            next.relics_.push_back(std::move(r));
        }
    }

    if (const JsonValue* jArr = root.Find("passiveJobs"); jArr && jArr->IsArray()) {
        for (const auto& el : jArr->arrVal) {
            PassiveJob pj;
            pj.jobId = el.GetString("jobId");
            pj.stationPlacedId = el.GetString("stationPlacedId");
            pj.recipeId = el.GetString("recipeId");
            pj.elapsedSec = static_cast<float>(el.GetNumber("elapsedSec", 0.0));
            pj.durationSec = static_cast<float>(el.GetNumber("durationSec", 0.0));
            pj.completed = el.GetBool("completed", false);
            pj.collected = el.GetBool("collected", false);
            next.passiveJobs_.push_back(std::move(pj));
        }
    }

    if (const JsonValue* cObj = root.Find("cartography"); cObj && cObj->IsObject()) {
        auto& cart = next.cartography_;
        cart.gridWidth = std::max(1, cObj->GetInt("gridWidth", 20));
        cart.gridHeight = std::max(1, cObj->GetInt("gridHeight", 20));
        cart.worldExtentMeters = std::max(1.0f, static_cast<float>(cObj->GetNumber("worldExtentMeters", 1000.0)));
        if (const JsonValue* rt = cObj->Find("revealedTiles"); rt && rt->IsArray()) {
            cart.revealedTiles.clear();
            cart.revealedTiles.reserve(rt->arrVal.size());
            for (const auto& el : rt->arrVal) {
                cart.revealedTiles.push_back(el.IsNumber() && static_cast<int>(el.numVal) != 0);
            }
        }
        cart.revealedTiles.resize(static_cast<size_t>(cart.gridWidth) * static_cast<size_t>(cart.gridHeight), false);
        if (const JsonValue* mk = cObj->Find("markers"); mk && mk->IsArray()) {
            for (const auto& el : mk->arrVal) {
                MapMarker m;
                m.id = el.GetString("id");
                m.label = el.GetString("label");
                m.position = ReadPosition(el.Find("position"));
                cart.markers.push_back(std::move(m));
            }
        }
    }

    ReadStringArray(root.Find("unlockedMilestones"), next.unlockedMilestones_);
    ReadStringArray(root.Find("discoveredArchives"), next.discoveredArchives_);
    next.stateEpoch_ = outSession.stateEpoch_ + 1;

    outSession = std::move(next);
    return true;
}

} // namespace ReclaimedFrontier
