#ifndef __UNDERWATERHARBOR_ACOUSTICPASSIVESENSORAPP_H
#define __UNDERWATERHARBOR_ACOUSTICPASSIVESENSORAPP_H

#include <omnetpp.h>

/**
 * One completed passive-listening result passed to the battery app.
 * Stores the detector decision, measured power, signal duration, and sample end time.
 */
class AcousticDetection : public omnetpp::cMessage
{
  public:
    bool detected = false;                    // measured local received power exceeded threshold
    double receivedPowerDbm = -200;            // mean received power in dBm; sentinel for no signal
    double signalPresentSeconds = 0;           // time with a received signal during the window
    omnetpp::simtime_t detectionTime;           // end of the listening window

    /**
     * Creates a passive-listening result message.
     * @param name Optional OMNeT++ message name.
     */
    explicit AcousticDetection(const char *name = nullptr) : cMessage(name) {}
    /**
     * Copies all measured values and message metadata.
     * @param other Result message to copy.
     */
    AcousticDetection(const AcousticDetection& other) : cMessage(other),
        detected(other.detected),
        receivedPowerDbm(other.receivedPowerDbm),
        signalPresentSeconds(other.signalPresentSeconds),
        detectionTime(other.detectionTime) {}
    /**
     * Returns a duplicate of this result.
     * @return Heap-allocated copy owned by the caller.
     */
    AcousticDetection *dup() const override { return new AcousticDetection(*this); }
};

#endif
