#include "validation.h"
#include <cstring>

namespace {
bool lengthIn(const char* value, size_t minimum, size_t maximum) {
    if (!value) return false;
    const size_t length = strnlen(value, maximum + 1);
    return length >= minimum && length <= maximum;
}

bool alphaNumeric(char value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
           (value >= '0' && value <= '9');
}

bool validName(const char* name) {
    if (!lengthIn(name, 1, 253)) return false;
    size_t label = 0;
    char previous = 0;
    for (const char* at = name; *at; ++at) {
        if (*at == '.') {
            if (label == 0 || !alphaNumeric(previous)) return false;
            label = 0;
        } else {
            if ((!alphaNumeric(*at) && *at != '-') || (label == 0 && !alphaNumeric(*at)) || ++label > 63)
                return false;
        }
        previous = *at;
    }
    return label > 0 && alphaNumeric(previous);
}
} // namespace

const char* eduroam_detail::validateConfig(const ESP32Eduroam::Config& config) {
    if (!lengthIn(config.username, 1, 127)) return "Username must contain 1 to 127 bytes";
    if (!lengthIn(config.password, 1, 4096)) return "Password must contain 1 to 4096 bytes";
    if (!lengthIn(config.identity, 1, 127)) return "Outer identity must contain 1 to 127 bytes";
    if (!validName(config.radiusName)) return "Set the institution's exact RADIUS DNS name";
    if (!lengthIn(config.caPem, 1, 65535) || !std::strstr(config.caPem, "-----BEGIN CERTIFICATE-----") ||
        !std::strstr(config.caPem, "-----END CERTIFICATE-----")) return "Set the institution's PEM CA certificate";
    if (!lengthIn(config.ssid, 1, 32)) return "SSID must contain 1 to 32 bytes";
    if (config.bootstrapTime != 0 && config.bootstrapTime < minimumTime) return "bootstrapTime must be a recent UTC epoch or zero";
    return nullptr;
}
