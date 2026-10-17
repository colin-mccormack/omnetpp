#ifndef __UNDERWATERHARBOR_ACOUSTICPASSIVESENSORAPP_H
#define __UNDERWATERHARBOR_ACOUSTICPASSIVESENSORAPP_H

#include <omnetpp.h>

/** One completed passive-listening result passed from the sensor to its battery app. */
class AcousticDetection : public omnetpp::cMessage
{
  public:
    double estimatedRangeMeters = 0;          // estimated 3D slant range (m)
    double estimatedBearingDegrees = 0;       // horizontal bearing counterclockwise from +x (degrees)
    double estimatedElevationDegrees = 0;    // elevation above horizontal (degrees)
    double receivedLevelDb = 0;                // received source level (dB)
    omnetpp::simtime_t detectionTime;           // end of the listening window

    explicit AcousticDetection(const char *name = nullptr) : cMessage(name) {}
    /** Copies the measured values when OMNeT++ duplicates this message. */
    AcousticDetection(const AcousticDetection& other) : cMessage(other),
        estimatedRangeMeters(other.estimatedRangeMeters),
        estimatedBearingDegrees(other.estimatedBearingDegrees),
        estimatedElevationDegrees(other.estimatedElevationDegrees),
        receivedLevelDb(other.receivedLevelDb),
        detectionTime(other.detectionTime) {}
    AcousticDetection *dup() const override { return new AcousticDetection(*this); }
};

#endif
