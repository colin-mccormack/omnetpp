#include <filesystem>

#include <omnetpp.h>

#include "inet/common/InitStages.h"
#include "inet/mobility/single/BonnMotionMobility.h"

namespace common::mobility {

using namespace omnetpp;

class ScheduledBonnMotionMobility : public inet::BonnMotionMobility
{
  protected:
    /** Resolves the route path before delegating each initialization stage. */
    void initialize(int stage) override
    {
        if (stage == inet::INITSTAGE_LOCAL) {
            const char *iniFile = getEnvir()->getConfigEx()->getFileName();
            if (iniFile == nullptr)
                throw cRuntimeError("cannot resolve scheduled route path without an INI file");

            std::filesystem::path traceFile = par("traceFile").stdstringValue();
            if (!traceFile.is_absolute())
                traceFile = std::filesystem::absolute(iniFile).parent_path() / traceFile;
            const std::string resolvedPath = traceFile.lexically_normal().string();
            par("traceFile").setStringValue(resolvedPath.c_str());
        }
        inet::BonnMotionMobility::initialize(stage);
    }
};

} // namespace common::mobility

Define_Module(common::mobility::ScheduledBonnMotionMobility);
