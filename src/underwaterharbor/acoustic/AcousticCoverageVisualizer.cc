#include <omnetpp.h>
#include <cmath>
#include <string>

#include "inet/common/InitStages.h"
#include "inet/mobility/contract/IMobility.h"

using namespace omnetpp;

/** Draws each battery's configured sensing radius on the Qtenv network canvas. */
class AcousticCoverageVisualizer : public cSimpleModule
{
  private:
    /** Reads initialized mobility positions and draws each battery's range slice. */
    void drawCoverage() {
        // Keep this projection aligned with the battery, gateway, and ship icons.
        constexpr double pixelsPerMeter = 0.1166666667;
        constexpr double originX = 400;
        constexpr double originY = 600;
        cModule *network = getParentModule();
        cCanvas *canvas = network->getCanvas();
        const auto sourcePosition = check_and_cast<inet::IMobility *>(
                network->getSubmodule("obstruction")->getSubmodule("mobility"))->getCurrentPosition();
        const int batteryCount = network->getSubmoduleVectorSize("battery");
        for (int i = 0; i < batteryCount; ++i) {
            cModule *battery = network->getSubmodule("battery", i);
            const auto position = check_and_cast<inet::IMobility *>(
                    battery->getSubmodule("mobility"))->getCurrentPosition();
            const double radiusMeters = battery->par("sensingRadius").doubleValue();
            const double depthOffset = sourcePosition.z - position.z;
            if (std::abs(depthOffset) > radiusMeters)
                continue;

            // A top-down view shows the 3D detection sphere's slice at source depth.
            const double radius = std::sqrt(radiusMeters * radiusMeters - depthOffset * depthOffset) * pixelsPerMeter;
            const std::string name = "acousticCoverage-" + std::to_string(i);
            auto *circle = new cOvalFigure(name.c_str());
            circle->setBounds(cFigure::Rectangle(originX + position.x * pixelsPerMeter - radius,
                    originY - position.y * pixelsPerMeter - radius, 2 * radius, 2 * radius));
            circle->setLineColor(cFigure::Color(35, 150, 205));
            circle->setLineWidth(1.5);
            circle->setLineStyle(cFigure::LINE_DASHED);
            circle->setLineOpacity(0.8);
            circle->setFilled(false);
            canvas->addFigure(circle);
        }

        // The outline is a schematic top-down footprint; draft is shown in the ship label.
        constexpr double shipLengthMeters = 100;
        constexpr double shipBeamMeters = 20;
        auto *shipOutline = new cRectangleFigure("illustrativeShipFootprint");
        shipOutline->setBounds(cFigure::Rectangle(
                originX + sourcePosition.x * pixelsPerMeter - shipLengthMeters * pixelsPerMeter / 2,
                originY - sourcePosition.y * pixelsPerMeter - shipBeamMeters * pixelsPerMeter / 2,
                shipLengthMeters * pixelsPerMeter, shipBeamMeters * pixelsPerMeter));
        shipOutline->setLineColor(cFigure::Color(30, 60, 85));
        shipOutline->setLineWidth(2);
        shipOutline->setFilled(false);
        canvas->addFigure(shipOutline);
    }

  protected:
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        // INET mobility is initialized before INITSTAGE_LAST; draw before Qtenv opens.
        if (stage == inet::INITSTAGE_LAST)
            drawCoverage();
    }
};

Define_Module(AcousticCoverageVisualizer);
