#pragma once

#include "ReclaimedFrontier/DomainTypes.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace ReclaimedFrontier {

struct DataRegistry {
    GlobalTuning tuning;
    std::unordered_map<std::string, ItemDef> items;
    std::unordered_map<std::string, RecipeDef> recipes;
    std::unordered_map<std::string, StructureDef> structures;
    std::unordered_map<std::string, CropDef> crops;
    std::unordered_map<std::string, WildlifeDef> wildlife;
    std::vector<JournalMilestoneDef> milestones;
    std::vector<ArchiveEntryDef> archives;

    const ItemDef* FindItem(const std::string& id) const {
        auto it = items.find(id);
        return it == items.end() ? nullptr : &it->second;
    }
    const RecipeDef* FindRecipe(const std::string& id) const {
        auto it = recipes.find(id);
        return it == recipes.end() ? nullptr : &it->second;
    }
    const StructureDef* FindStructure(const std::string& id) const {
        auto it = structures.find(id);
        return it == structures.end() ? nullptr : &it->second;
    }
    const CropDef* FindCrop(const std::string& id) const {
        auto it = crops.find(id);
        return it == crops.end() ? nullptr : &it->second;
    }
    const WildlifeDef* FindWildlife(const std::string& id) const {
        auto it = wildlife.find(id);
        return it == wildlife.end() ? nullptr : &it->second;
    }
};

} // namespace ReclaimedFrontier
