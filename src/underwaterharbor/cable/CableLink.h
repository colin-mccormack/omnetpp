#ifndef __UNDERWATERHARBOR_CABLE_CABLELINK_H
#define __UNDERWATERHARBOR_CABLE_CABLELINK_H

#include <omnetpp.h>

namespace underwaterharbor::cable {

class CableLink : public omnetpp::cDatarateChannel
{
  protected:
    virtual void initialize() override;
};

} // namespace underwaterharbor::cable

#endif