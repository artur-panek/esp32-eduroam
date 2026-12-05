#pragma once

#include "ESP32Eduroam.h"

namespace eduroam_detail {
constexpr time_t minimumTime = 1704067200; // 2024-01-01 UTC; rejects an unset RTC.
const char* validateConfig(const ESP32Eduroam::Config& config);
bool setRadiusName(const char* name);
} // namespace eduroam_detail
