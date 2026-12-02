#include "NodeLabels.h"

namespace acousticcommon::format {

/** Maps numeric mobile node identifiers to their display letters. */
std::string displayNodeLabel(const std::string& nodeId)
{
    if (nodeId.size() == 2 && nodeId[0] == 'n' && nodeId[1] >= '0' && nodeId[1] <= '6')
        return std::string(1, static_cast<char>('a' + nodeId[1] - '0'));
    return nodeId;
}

/** Rewrites mobile and battery module paths to their display labels. */
std::string displayNodePath(const std::string& path)
{
    const char *prefixes[] = {"mobile[", "battery["};
    for (const char *prefix : prefixes) {
        const std::string::size_type marker = path.rfind(prefix);
        if (marker == std::string::npos)
            continue;
        const std::string::size_type digit = marker + std::char_traits<char>::length(prefix);
        if (digit + 2 == path.size() && path[digit] >= '0' && path[digit] <= '6' && path[digit + 1] == ']')
            return displayNodeLabel(std::string("n") + path[digit]);
    }
    return path;
}

} // namespace acousticcommon::format
