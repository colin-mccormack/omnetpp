#include <cmath>
#include <fstream>
#include <string>
#include <vector>

#include <omnetpp.h>

#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/noise/NoiseSource.h"
#include "inet/physicallayer/wireless/noise/NoiseTransmitter.h"
#include "inet/physicallayer/wireless/noise/NoiseTransmission.h"

namespace common::objects {

using namespace omnetpp;

class ScheduledFerryNoiseSource : public inet::physicallayer::NoiseSource
{
  private:
    struct RoutePoint {
        simtime_t time;
        inet::Coord position;
    };

    std::vector<RoutePoint> route;
    size_t nextPass = 0;
    bool scheduledRoute = false;
    cMessage *passTimer = nullptr;

    /** Interpolates a ferry position along one route segment. */
    inet::Coord positionAt(const RoutePoint& from, const RoutePoint& to, simtime_t time) const
    {
        const double fraction = (time - from.time).dbl() / (to.time - from.time).dbl();
        return inet::Coord(from.position.x + (to.position.x - from.position.x) * fraction,
                from.position.y + (to.position.y - from.position.y) * fraction,
                from.position.z + (to.position.z - from.position.z) * fraction);
    }

    /** Loads and validates the scheduled ferry crossings. */
    void readRoute()
    {
        cModule *mobility = getParentModule()->getSubmodule("mobility");
        if (mobility == nullptr || !mobility->hasPar("traceFile"))
            return;

        scheduledRoute = true;
        const std::string configuredPath = mobility->par("traceFile").stdstringValue();
        const std::string path = getEnvir()->getConfig()->substituteVariables(configuredPath.c_str());
        std::ifstream input(path);
        if (!input)
            throw cRuntimeError("cannot open scheduled route trace '%s'", path.c_str());

        std::vector<double> values;
        double value;
        while (input >> value) {
            if (!std::isfinite(value))
                throw cRuntimeError("scheduled route trace '%s' contains a non-finite value", path.c_str());
            values.push_back(value);
        }
        if (!input.eof() || values.empty() || values.size() % 4 != 0)
            throw cRuntimeError("scheduled route trace '%s' must contain time,x,y,z quadruples", path.c_str());

        for (size_t i = 0; i < values.size(); i += 4) {
            const simtime_t time(values[i]);
            if (time < SIMTIME_ZERO || (!route.empty() && time <= route.back().time))
                throw cRuntimeError("scheduled route times must be nonnegative and strictly increasing");
            route.push_back({time, inet::Coord(values[i + 1], values[i + 2], values[i + 3])});
        }
        if (route.size() < 2)
            throw cRuntimeError("scheduled route trace must contain at least two points");

        bool hasMovement = false;
        for (size_t i = 1; i < route.size(); ++i) {
            const inet::Coord& from = route[i - 1].position;
            const inet::Coord& to = route[i].position;
            hasMovement = hasMovement || from.distance(to) >= 1e-6;
        }
        if (!hasMovement)
            throw cRuntimeError("scheduled route trace contains no movement");
    }

    /** Schedules the next nonstationary route segment. */
    void scheduleNextPass()
    {
        while (nextPass + 1 < route.size() && route[nextPass].position.distance(route[nextPass + 1].position) < 1e-6)
            ++nextPass;
        if (nextPass + 1 >= route.size())
            return;
        const simtime_t startTime = route[nextPass].time;
        if (startTime < simTime())
            throw cRuntimeError("ferry route has a scheduled crossing in the past at %s", startTime.str().c_str());
        scheduleAt(startTime, passTimer);
    }

  protected:
    /** Loads the route and schedules its first pass at the physical stage. */
    void initialize(int stage) override
    {
        inet::physicallayer::NoiseSource::initialize(stage);
        if (stage == inet::INITSTAGE_LOCAL) {
            passTimer = new cMessage("ferryPassStart");
            readRoute();
        }
        else if (stage == inet::INITSTAGE_PHYSICAL_LAYER && scheduledRoute)
            scheduleNextPass();
    }

    /** Starts scheduled passes and delegates unrelated messages to the base. */
    void handleMessage(cMessage *message) override
    {
        if (message == passTimer)
            startTransmission();
        else
            inet::physicallayer::NoiseSource::handleMessage(message);
    }

    /** Updates route positions and starts the configured noise transmission. */
    void startTransmission() override
    {
        if (scheduledRoute) {
            const RoutePoint& from = route[nextPass];
            const RoutePoint& to = route[nextPass + 1];
            const simtime_t segmentEnd = std::min(simTime() + par("movementUpdateInterval").doubleValue(), to.time);
            const inet::Coord segmentStartPosition = positionAt(from, to, simTime());
            const inet::Coord segmentEndPosition = positionAt(from, to, segmentEnd);
            cModule *transmitter = getSubmodule("transmitter");
            transmitter->par("routeDuration").setDoubleValue((segmentEnd - simTime()).dbl());
            transmitter->par("startX").setDoubleValue(segmentStartPosition.x);
            transmitter->par("startY").setDoubleValue(segmentStartPosition.y);
            transmitter->par("startZ").setDoubleValue(segmentStartPosition.z);
            transmitter->par("endX").setDoubleValue(segmentEndPosition.x);
            transmitter->par("endY").setDoubleValue(segmentEndPosition.y);
            transmitter->par("endZ").setDoubleValue(segmentEndPosition.z);
            transmitter->par("useRoutePositions").setBoolValue(true);
            if (simTime() == from.time)
                EV_INFO << "Ferry noise crossing " << from.position << " -> " << to.position
                        << " over " << (to.time - from.time) << endl;
        }
        inet::physicallayer::NoiseSource::startTransmission();
    }

    /** Completes a pass segment and schedules its continuation or next crossing. */
    void endTransmission() override
    {
        inet::physicallayer::NoiseSource::endTransmission();
        if (scheduledRoute) {
            if (simTime() < route[nextPass + 1].time)
                scheduleAt(simTime(), passTimer);
            else {
                ++nextPass;
                scheduleNextPass();
            }
        }
    }

    /** Uses base sleep scheduling only when no route schedule is configured. */
    void scheduleSleepTimer() override
    {
        if (!scheduledRoute)
            inet::physicallayer::NoiseSource::scheduleSleepTimer();
    }

  public:
    /** Cancels and deletes the owned route timer. */
    ~ScheduledFerryNoiseSource() override { cancelAndDelete(passTimer); }
};

class ScheduledFerryNoiseTransmitter : public inet::physicallayer::NoiseTransmitter
{
  public:
    /** Creates a noise transmission using scheduled route endpoints when enabled. */
    const inet::physicallayer::ITransmission *createTransmission(const inet::physicallayer::IRadio *radio,
            const inet::Packet *packet, simtime_t startTime) const override
    {
        const simtime_t duration = par("useRoutePositions").boolValue()
                ? par("routeDuration").doubleValue() : durationParameter->doubleValue();
        inet::IMobility *mobility = radio->getAntenna()->getMobility();
        const inet::Coord startPosition = par("useRoutePositions").boolValue()
                ? inet::Coord(par("startX").doubleValue(), par("startY").doubleValue(), par("startZ").doubleValue())
                : mobility->getCurrentPosition();
        const inet::Coord endPosition = par("useRoutePositions").boolValue()
                ? inet::Coord(par("endX").doubleValue(), par("endY").doubleValue(), par("endZ").doubleValue())
                : startPosition;
        const inet::Quaternion orientation = mobility->getCurrentAngularPosition();
        const inet::Hz centerFrequency(centerFrequencyParameter->doubleValue());
        const inet::Hz bandwidth(bandwidthParameter->doubleValue());
        const inet::W power(powerParameter->doubleValue());
        auto analogModel = getAnalogModel()->createAnalogModel(0, 0, duration, centerFrequency, bandwidth, power);
        return new inet::physicallayer::NoiseTransmission(radio, packet, startTime, startTime + duration,
                0, 0, duration, startPosition, endPosition, orientation, orientation,
                nullptr, nullptr, nullptr, nullptr, analogModel);
    }
};

} // namespace common::objects

Define_Module(common::objects::ScheduledFerryNoiseSource);
Define_Module(common::objects::ScheduledFerryNoiseTransmitter);
