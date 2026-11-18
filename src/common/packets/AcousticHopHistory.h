#ifndef __ACOUSTIC_HOP_HISTORY_H
#define __ACOUSTIC_HOP_HISTORY_H

#include <omnetpp.h>
#include <string>

namespace acoustichops {

// Format a simulation timestamp for storage in the hop-history string.
std::string formatTime(omnetpp::simtime_t time);

// Append a node and receive time, leaving the send-time field open.
void appendOpenHop(std::string& history, const std::string& node, omnetpp::simtime_t received);

// Fill in the send time for the last open hop entry.
void closeOpenHop(std::string& history, omnetpp::simtime_t sent);

} // namespace acoustichops

#endif
