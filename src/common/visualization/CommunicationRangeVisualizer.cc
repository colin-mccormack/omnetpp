#include <omnetpp.h>

#include <cmath>
#include <string>
#include <vector>

#include "inet/common/InitStages.h"
#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/contract/IMobility.h"

using namespace omnetpp;

/** Draws configured per-node communication radii on the projected scene canvas. */
class CommunicationRangeVisualizer : public cSimpleModule
{
  private:
    static constexpr int circleSamples = 64;
    static constexpr double refreshIntervalSeconds = 1;
    cMessage *refreshMessage = nullptr;
    std::vector<cFigure *> rangeFigures;

    /** Removes all previously drawn communication-range figures. */
    void clearFigures(cCanvas *canvas)
    {
        for (auto *figure : rangeFigures)
            delete canvas->removeFigure(figure);
        rangeFigures.clear();
    }

    /** Draws the projected communication-range circles for network nodes. */
    void drawRanges()
    {
        cModule *network = getParentModule();
        cCanvas *canvas = network->getCanvas();
        clearFigures(canvas);
        const auto *projection = inet::CanvasProjection::getCanvasProjection(canvas);

        for (cModule::SubmoduleIterator it(network); !it.end(); ++it) {
            cModule *node = *it;
            if (!node->hasPar("communicationRange") || !node->hasSubmodule("mobility"))
                continue;

            const double radius = node->par("communicationRange").doubleValue();
            if (!std::isfinite(radius) || radius <= 0)
                continue;

            auto *mobility = check_and_cast<inet::IMobility *>(node->getSubmodule("mobility"));
            const auto position = mobility->getCurrentPosition();
            const std::string name = std::string("communicationRange-") + node->getFullName();
            auto *circle = new cPolygonFigure(name.c_str());
            circle->setZIndex(-70);
            circle->setFilled(false);
            circle->setLineColor(cFigure::Color(255, 220, 90));
            circle->setLineWidth(1.5);
            circle->setLineStyle(cFigure::LINE_DASHED);
            circle->setLineOpacity(0.85);
            for (int i = 0; i < circleSamples; ++i) {
                const double angle = 2 * M_PI * i / circleSamples;
                const inet::Coord point(position.x + radius * std::cos(angle),
                        position.y + radius * std::sin(angle), position.z);
                circle->addPoint(projection->computeCanvasPoint(point));
            }
            canvas->addFigure(circle);
            rangeFigures.push_back(circle);
        }
    }

  protected:
    /** Returns the initialization stage count required by INET mobility. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Draws the initial ranges and starts GUI-only refreshes when needed. */
    void initialize(int stage) override
    {
        if (stage == inet::INITSTAGE_LAST) {
            drawRanges();
            // Refresh moving-node overlays only in Qtenv; Cmdenv runs gain no extra events.
            if (getEnvir()->isGUI()) {
                refreshMessage = new cMessage("refreshCommunicationRanges");
                scheduleAt(simTime() + refreshIntervalSeconds, refreshMessage);
            }
        }
    }

    /** Refreshes the range figures after each scheduled update message. */
    void handleMessage(cMessage *message) override
    {
        drawRanges();
        scheduleAt(simTime() + refreshIntervalSeconds, message);
    }

    /** Cancels the refresh event and removes all range figures. */
    void finish() override
    {
        if (refreshMessage != nullptr) {
            cancelAndDelete(refreshMessage);
            refreshMessage = nullptr;
        }
        clearFigures(getParentModule()->getCanvas());
    }
};

Define_Module(CommunicationRangeVisualizer);
