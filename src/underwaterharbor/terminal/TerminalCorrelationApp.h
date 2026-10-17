#ifndef __UNDERWATERHARBOR_TERMINALCORRELATIONAPP_H
#define __UNDERWATERHARBOR_TERMINALCORRELATIONAPP_H

#include <string>
#include <vector>

struct AcousticObservation {
    std::string nodeId;
    int detectionCount = 0;     // weight for this battery's summary
    double estimatedRange = 0;  // estimated source range in metres
    double estimatedX = 0;      // battery's estimated target coordinate in metres
    double estimatedY = 0;      // estimated target north-south coordinate in metres
    double estimatedZ = 0;      // estimated target depth coordinate in metres
    double receivedLevelDb = 0; // received acoustic level in dB
    double estimatedBearingDeg = 0; // bearing counterclockwise from +x in degrees
    double estimatedElevationDeg = 0; // elevation above horizontal in degrees
};

struct AcousticEstimate {
    double x = 0;               // weighted obstruction estimate (m)
    double y = 0;
    double z = 0;
    double residual = 0;      // weighted RMS 3D distance from battery estimates (m)
    double meanRange = 0;
};

/** Returns the detection-count-weighted location and spread for one event. */
AcousticEstimate calculateAcousticEstimate(const std::vector<AcousticObservation>& observations);

#endif
