#ifndef __COMMON_ACOUSTIC_ACOUSTICDETECTION_H
#define __COMMON_ACOUSTIC_ACOUSTICDETECTION_H

#include <omnetpp.h>

namespace acousticcommon::acoustic {

/** One completed passive listening window sent to its scenario app. */
class AcousticDetection : public omnetpp::cMessage
{
  public:
    bool detected = false;
    double receivedPowerDbm = -200;
    double signalPresentSeconds = 0;
    omnetpp::simtime_t detectionTime;

    explicit AcousticDetection(const char *name = nullptr) : cMessage(name) {}
    AcousticDetection(const AcousticDetection& other) : cMessage(other), detected(other.detected),
        receivedPowerDbm(other.receivedPowerDbm), signalPresentSeconds(other.signalPresentSeconds),
        detectionTime(other.detectionTime) {}
    AcousticDetection *dup() const override { return new AcousticDetection(*this); }
};

} // namespace acousticcommon::acoustic

#endif
