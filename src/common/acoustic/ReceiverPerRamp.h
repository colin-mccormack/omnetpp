#ifndef __COMMON_ACOUSTIC_RECEIVERPERRAMP_H
#define __COMMON_ACOUSTIC_RECEIVERPERRAMP_H

#include <cmath>
#include <sstream>
#include <string>

#include <omnetpp.h>

namespace acousticcommon::acoustic {

/** Resolves a receiver-local linear PER ramp, falling back to the shared PER. */
class ReceiverPerRamp
{
  private:
    double fallbackPer = 0;
    double startPer = -1;
    double endPer = -1;
    omnetpp::simtime_t startTime = -1;
    omnetpp::simtime_t endTime = -1;
    bool enabled = false;

  public:
    /** Reads optional receiverPer* parameters and validates their range. */
    void configure(omnetpp::cComponent *component, double fallback)
    {
        if (!std::isfinite(fallback) || fallback < 0 || fallback > 1)
            throw omnetpp::cRuntimeError("shared packetErrorRate must be in [0, 1]");
        fallbackPer = fallback;
        startPer = component->par("receiverPerStart").doubleValue();
        endPer = component->par("receiverPerEnd").doubleValue();
        startTime = component->par("receiverPerStartTime");
        endTime = component->par("receiverPerEndTime");

        if (startPer == -1 && endPer == -1 && startTime == -1 && endTime == -1)
            return;
        if (!std::isfinite(startPer) || startPer < 0 || startPer > 1 ||
                !std::isfinite(endPer) || endPer < 0 || endPer > 1 ||
                startTime < 0 || endTime <= startTime)
            throw omnetpp::cRuntimeError("receiver PER ramp requires rates in [0, 1] and 0s <= start < end");
        enabled = true;
    }

    /** Returns the fallback PER or the configured linear ramp at time t. */
    double at(omnetpp::simtime_t time) const
    {
        if (!enabled)
            return fallbackPer;
        if (time <= startTime)
            return startPer;
        if (time >= endTime)
            return endPer;
        const double fraction = (time - startTime).dbl() / (endTime - startTime).dbl();
        return startPer + fraction * (endPer - startPer);
    }

    /** Reports whether a local ramp overrides the shared receiver PER. */
    bool isEnabled() const { return enabled; }

    /** Formats the configured ramp's boundary and midpoint values for startup logging. */
    std::string sampleSummary(omnetpp::cComponent *component) const
    {
        if (!enabled)
            return "";
        const omnetpp::simtime_t midpoint = startTime + (endTime - startTime) / 2;
        std::ostringstream summary;
        summary << "RECEIVER_PER_RAMP node=" << component->getFullPath()
                << " start=" << startTime << " per=" << at(startTime)
                << " midpoint=" << midpoint << " per=" << at(midpoint)
                << " end=" << endTime << " per=" << at(endTime);
        return summary.str();
    }
};

} // namespace acousticcommon::acoustic

#endif
