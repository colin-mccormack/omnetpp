#ifndef __UNDERWATERHARBOR_ACOUSTICPASSIVESENSORAPP_H
#define __UNDERWATERHARBOR_ACOUSTICPASSIVESENSORAPP_H

#include <omnetpp.h>

/** One completed passive-listening result passed from the sensor to its battery app. */
class AcousticDetection : public omnetpp::cMessage
{
  public:
    double receivedLevelDb = 0;                // received source level (dB)
    omnetpp::simtime_t detectionTime;           // end of the listening window

    explicit AcousticDetection(const char *name = nullptr) : cMessage(name) {}
    /** Copies the measured values when OMNeT++ duplicates this message. */
    AcousticDetection(const AcousticDetection& other) : cMessage(other),
        receivedLevelDb(other.receivedLevelDb),
        detectionTime(other.detectionTime) {}
    AcousticDetection *dup() const override { return new AcousticDetection(*this); }
};

#endif
