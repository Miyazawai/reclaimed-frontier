#pragma once

#include "ReclaimedFrontier/CoreExport.h"
#include "ReclaimedFrontier/DataRegistry.h"
#include "ReclaimedFrontier/SurvivalSession.h"

#include <string>

namespace ReclaimedFrontier {

class RECLAIMEDFRONTIERCORE_API CheckpointCodec {
public:
    static bool LoadDataFromDirectory(
        const std::string& dataDir,
        DataRegistry& outRegistry,
        std::string* outError = nullptr);

    static std::string SerializeCheckpoint(const SurvivalSession& session);

    static bool DeserializeCheckpoint(
        const std::string& jsonText,
        const DataRegistry& registry,
        SurvivalSession& outSession,
        std::string* outError = nullptr);
};

} // namespace ReclaimedFrontier
