#include "TextEncoding.h"

#include <iomanip>
#include <sstream>

namespace acousticcommon::format {

/** Escapes a string as one quoted CSV field. */
std::string csvEscape(const std::string& value)
{
    std::string escaped = "\"";
    for (char ch : value) {
        if (ch == '"')
            escaped += "\"\"";
        else
            escaped += ch;
    }
    escaped += '"';
    return escaped;
}

/** Encodes a byte vector as lowercase hexadecimal text. */
std::string bytesToHex(const std::vector<uint8_t>& bytes)
{
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (uint8_t byte : bytes)
        output << std::setw(2) << static_cast<unsigned int>(byte);
    return output.str();
}

} // namespace acousticcommon::format
