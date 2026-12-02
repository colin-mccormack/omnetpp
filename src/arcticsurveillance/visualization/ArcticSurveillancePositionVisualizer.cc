#include <omnetpp.h>

#include <string>

#include "inet/common/InitStages.h"
#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/contract/IMobility.h"

using namespace omnetpp;

namespace arcticsurveillance::visualization {

/** Places Arctic node icons from their physical mobility coordinates. */
class ArcticSurveillancePositionVisualizer : public cSimpleModule
{
  private:
    /** Projects one module's physical position into the network canvas. */
    static void placeFromMobility(cModule *module, const inet::CanvasProjection *projection)
    {
        auto *mobility = check_and_cast<inet::IMobility *>(module->getSubmodule("mobility"));
        const auto point = projection->computeCanvasPoint(mobility->getCurrentPosition());
        const std::string x = std::to_string(point.x);
        const std::string y = std::to_string(point.y);
        auto& displayString = module->getDisplayString();
        displayString.setTagArg("p", 0, x.c_str());
        displayString.setTagArg("p", 1, y.c_str());
        displayString.setTagArg("p", 2, "");
        displayString.setTagArg("p", 3, "");
    }

  protected:
    /** Projects all icons after INET has initialized their mobility modules. */
    void initialize(int stage) override
    {
        if (stage != inet::INITSTAGE_LAST)
            return;

        cModule *network = getParentModule();
        const auto *projection = inet::CanvasProjection::getCanvasProjection(network->getCanvas());
        for (int i = 0; i < network->par("fixedNodeCount").intValue(); ++i)
            placeFromMobility(network->getSubmodule("battery", i), projection);
        placeFromMobility(network->getSubmodule("receiver"), projection);
        placeFromMobility(network->getSubmodule("terminalHost"), projection);
    }

    /** Declares the staged initialization count required by INET. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }
};

} // namespace arcticsurveillance::visualization

Define_Module(arcticsurveillance::visualization::ArcticSurveillancePositionVisualizer);
