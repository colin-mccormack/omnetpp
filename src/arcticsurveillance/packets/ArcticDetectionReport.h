#ifndef __ARCTICSURVEILLANCE_ARCTICDETECTIONREPORT_H
#define __ARCTICSURVEILLANCE_ARCTICDETECTIONREPORT_H

#include <string>

#include "inet/common/packet/chunk/FieldsChunk.h"

namespace arcticsurveillance::packets {

/** Passive-listening result carried as scenario-local packet metadata. */
class ArcticDetectionReport : public inet::FieldsChunk
{
  public:
    std::string nodeId;
    int sequence = 0;
    omnetpp::simtime_t sentAt;
    std::string hopHistory;
    bool boatDetected = false;
    double receivedPowerDbm = -200;
    double signalPresentSeconds = 0;

    ArcticDetectionReport();
    ArcticDetectionReport(const ArcticDetectionReport& other);
    ArcticDetectionReport *dup() const override;
};

} // namespace arcticsurveillance::packets

#endif
