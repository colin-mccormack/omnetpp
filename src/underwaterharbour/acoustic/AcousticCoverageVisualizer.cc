#include <omnetpp.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "inet/common/InitStages.h"
#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/contract/IMobility.h"

using namespace omnetpp;

namespace {

constexpr double pi = 3.1415926535897932;

struct Position3d {
    double x;
    double y;
    double z;
};

/**
 * Projects a physical coordinate into the Qtenv canvas.
 * @param projection Canvas projection used by the network.
 * @param position Physical point in metres.
 * @return Projected canvas point.
 */
static cFigure::Point project(const inet::CanvasProjection *projection, const Position3d& position)
{
    return projection->computeCanvasPoint(inet::Coord(position.x, position.y, position.z));
}

/**
 * Reads a module's current mobility position.
 * @param module Module containing an INET mobility submodule.
 * @return Current three-dimensional position in metres.
 */
static Position3d readPosition(cModule *module)
{
    auto *mobility = check_and_cast<inet::IMobility *>(module->getSubmodule("mobility"));
    const auto position = mobility->getCurrentPosition();
    return {position.x, position.y, position.z};
}

/**
 * Sets a module icon's canvas coordinates from its physical position.
 * @param module Module whose display position is updated.
 * @param projection Projection used to convert physical coordinates.
 * @param position Physical position in metres.
 * Updates the module's Qtenv display string.
 */
static void placeModule(cModule *module, const inet::CanvasProjection *projection, const Position3d& position)
{
    const auto point = project(projection, position);
    const std::string x = std::to_string(point.x);
    const std::string y = std::to_string(point.y);
    module->getDisplayString().setTagArg("p", 0, x.c_str());
    module->getDisplayString().setTagArg("p", 1, y.c_str());
}

/**
 * Adds a canvas polygon projected from physical coordinates.
 * @param canvas Canvas receiving the figure.
 * @param projection Projection used for each vertex.
 * @param name Figure name used by Qtenv.
 * @param vertices Polygon vertices in metres.
 * @param zIndex Figure drawing order.
 * Adds the polygon to the canvas.
 */
static void addProjectedPolygon(cCanvas *canvas, const inet::CanvasProjection *projection, const char *name,
        const std::vector<Position3d>& vertices, int zIndex)
{
    auto *polygon = new cPolygonFigure(name);
    polygon->setZIndex(zIndex);
    for (const auto& vertex : vertices)
        polygon->addPoint(project(projection, vertex));
    canvas->addFigure(polygon);
}

} // namespace

/**
 * Projects the underwater scene into Qtenv's built-in 2D canvas.
 * Draws node positions, seabed, sensing cross-sections, and an illustrative ship.
 */
class AcousticCoverageVisualizer : public cSimpleModule
{
  private:
    /**
     * Repositions underwater icons and collects scene bounds.
     * @param network Network containing batteries, routers, and obstruction.
     * @param projection Canvas projection for physical coordinates.
     * @param sourcePosition Output position of the obstruction.
     * @param minimum Output minimum x/y/z bounds of included modules.
     * @param maximum Output maximum x/y/z bounds of included modules.
     * Updates module display positions.
     */
    void projectObjects(cModule *network, const inet::CanvasProjection *projection, Position3d& sourcePosition,
            Position3d& minimum, Position3d& maximum)
    {
        auto include = [&](cModule *module) {
            const auto position = readPosition(module);
            placeModule(module, projection, position);
            minimum.x = std::min(minimum.x, position.x);
            minimum.y = std::min(minimum.y, position.y);
            minimum.z = std::min(minimum.z, position.z);
            maximum.x = std::max(maximum.x, position.x);
            maximum.y = std::max(maximum.y, position.y);
            maximum.z = std::max(maximum.z, position.z);
            return position;
        };

        for (int i = 0; i < network->getSubmoduleVectorSize("battery"); ++i)
            include(network->getSubmodule("battery", i));
        include(network->getSubmodule("r1"));
        include(network->getSubmodule("r2"));
        include(network->getSubmodule("r3"));
        sourcePosition = include(network->getSubmodule("obstruction"));
    }

    /**
     * Draws a seabed plane and sparse grid within the scene bounds.
     * @param canvas Canvas receiving the figures.
     * @param projection Projection used for all physical points.
     * @param minimum Minimum scene coordinates in metres.
     * @param maximum Maximum scene coordinates in metres.
     * Adds seabed and grid figures to the canvas.
     */
    void drawSeabed(cCanvas *canvas, const inet::CanvasProjection *projection,
            const Position3d& minimum, const Position3d& maximum)
    {
        constexpr double margin = 1200; // metres, presentation-only space around the scene
        const double x0 = minimum.x - margin;
        const double x1 = maximum.x + margin;
        const double y0 = minimum.y - margin;
        const double y1 = maximum.y + margin;
        const double floorZ = minimum.z - 40;

        auto *floor = new cPolygonFigure("isometricSeabed");
        floor->setZIndex(-100);
        floor->addPoint(project(projection, {x0, y0, floorZ}));
        floor->addPoint(project(projection, {x1, y0, floorZ}));
        floor->addPoint(project(projection, {x1, y1, floorZ}));
        floor->addPoint(project(projection, {x0, y1, floorZ}));
        floor->setFilled(true);
        // Match the network background so the seabed plane has no visible edge.
        floor->setFillColor(cFigure::Color(20, 93, 119));
        floor->setFillOpacity(1);
        floor->setLineColor(cFigure::Color(20, 93, 119));
        floor->setLineOpacity(1);
        floor->setLineWidth(1.5);
        canvas->addFigure(floor);

        auto addGridLine = [&](const char *name, const Position3d& a, const Position3d& b) {
            auto *line = new cPolylineFigure(name);
            line->setZIndex(-99);
            line->addPoint(project(projection, a));
            line->addPoint(project(projection, b));
            line->setLineColor(cFigure::Color(112, 190, 207));
            line->setLineOpacity(0.32);
            line->setLineWidth(1);
            canvas->addFigure(line);
        };

        int index = 0;
        for (double x = std::ceil(x0 / 1000) * 1000; x < x1; x += 1000)
            addGridLine(("seabedGridX-" + std::to_string(index++)).c_str(), {x, y0, floorZ}, {x, y1, floorZ});
        index = 0;
        for (double y = std::ceil(y0 / 1000) * 1000; y < y1; y += 1000)
            addGridLine(("seabedGridY-" + std::to_string(index++)).c_str(), {x0, y, floorZ}, {x1, y, floorZ});
    }

    /**
     * Draws battery sensing cross-sections and a ship footprint.
     * @param network Network containing the battery vector.
     * @param canvas Canvas receiving the figures.
     * @param projection Projection used for physical points.
     * @param sourcePosition Obstruction position used as the cross-section depth.
     * Adds coverage and ship figures to the canvas.
     */
    void drawCoverageAndShip(cModule *network, cCanvas *canvas,
            const inet::CanvasProjection *projection, const Position3d& sourcePosition)
    {
        constexpr int samples = 64;
        const int batteryCount = network->getSubmoduleVectorSize("battery");
        for (int i = 0; i < batteryCount; ++i) {
            cModule *battery = network->getSubmodule("battery", i);
            const auto position = readPosition(battery);
            const double sensingRadius = battery->par("sensingRadius").doubleValue();
            const double depthOffset = sourcePosition.z - position.z;
            if (std::abs(depthOffset) > sensingRadius)
                continue;

            const double horizontalRadius = std::sqrt(sensingRadius * sensingRadius - depthOffset * depthOffset);
            std::vector<Position3d> ring;
            ring.reserve(samples);
            for (int sample = 0; sample < samples; ++sample) {
                const double angle = 2 * pi * sample / samples;
                ring.push_back({position.x + horizontalRadius * std::cos(angle),
                        position.y + horizontalRadius * std::sin(angle), sourcePosition.z});
            }

            const std::string name = "acousticCoverage-" + std::to_string(i);
            auto *figure = new cPolygonFigure(name.c_str());
            figure->setZIndex(-90);
            for (const auto& point : ring)
                figure->addPoint(project(projection, point));
            figure->setLineColor(cFigure::Color(91, 220, 235));
            figure->setLineWidth(1.5);
            figure->setLineStyle(cFigure::LINE_DASHED);
            figure->setLineOpacity(0.85);
            figure->setFilled(false);
            canvas->addFigure(figure);
        }

        constexpr double shipLength = 100; // metres, illustrative footprint
        constexpr double shipBeam = 20; // metres, illustrative footprint
        const double halfLength = shipLength / 2;
        const double halfBeam = shipBeam / 2;
        addProjectedPolygon(canvas, projection, "illustrativeShipFootprint", {
                {sourcePosition.x - halfLength, sourcePosition.y - halfBeam, sourcePosition.z},
                {sourcePosition.x + halfLength, sourcePosition.y - halfBeam, sourcePosition.z},
                {sourcePosition.x + halfLength, sourcePosition.y + halfBeam, sourcePosition.z},
                {sourcePosition.x - halfLength, sourcePosition.y + halfBeam, sourcePosition.z}}, -80);
    }

    /**
     * Projects network modules and draws the complete presentation scene.
     * Adds figures to the network canvas and updates module icons.
     */
    void drawScene()
    {
        cModule *network = getParentModule();
        cCanvas *canvas = network->getCanvas();
        const auto *projection = inet::CanvasProjection::getCanvasProjection(canvas);
        Position3d minimum{INFINITY, INFINITY, INFINITY};
        Position3d maximum{-INFINITY, -INFINITY, -INFINITY};
        Position3d sourcePosition{};
        projectObjects(network, projection, sourcePosition, minimum, maximum);
        drawSeabed(canvas, projection, minimum, maximum);
        drawCoverageAndShip(network, canvas, projection, sourcePosition);
    }

  protected:
    /**
     * Returns the staged initialization count required by INET mobility.
     * @return INET's declared number of initialization stages.
     */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /**
     * Draws the scene after mobility positions have been initialized.
     * @param stage Current INET initialization stage.
     * Draws figures when the last initialization stage is reached.
     */
    void initialize(int stage) override
    {
        // Mobility is initialized before INITSTAGE_LAST; draw before Qtenv opens.
        if (stage == inet::INITSTAGE_LAST)
            drawScene();
    }
};

Define_Module(AcousticCoverageVisualizer);
