#ifndef ACOUSTICCOMMON_PACKETS_REPORTIDENTITY_H
#define ACOUSTICCOMMON_PACKETS_REPORTIDENTITY_H

#include <string>

namespace acousticcommon::packets {

inline std::string reportIdentity(const std::string& sourceId, int sequence)
{
    return sourceId + "#" + std::to_string(sequence);
}

} // namespace acousticcommon::packets

#endif
