#include "detail/validation.h"
#include <cassert>
#include <string>

int main() {
    ESP32Eduroam::Config config;
    assert(eduroam_detail::validateConfig(config));
    config.username = "student@example.org";
    config.password = "example-password";
    config.identity = "anonymous@example.org";
    config.radiusName = "radius.example.org";
    config.caPem = "-----BEGIN CERTIFICATE-----\nfixture\n-----END CERTIFICATE-----";
    assert(!eduroam_detail::validateConfig(config));

    const char* invalidNames[] = {"", "*", "*.example.org", ".example.org", "example.org.",
                                  "a..b", "-radius.example.org", "radius-.example.org", "a/b"};
    for (const char* name : invalidNames) {
        config.radiusName = name;
        assert(eduroam_detail::validateConfig(config));
    }
    std::string label(64, 'a');
    config.radiusName = label.c_str();
    assert(eduroam_detail::validateConfig(config));
    config.radiusName = "RADIUS.example.org";
    assert(!eduroam_detail::validateConfig(config));

    std::string username(127, 'a');
    config.username = username.c_str();
    assert(!eduroam_detail::validateConfig(config));
    username += 'a';
    config.username = username.c_str();
    assert(eduroam_detail::validateConfig(config));
    config.username = "student@example.org";
    config.password = "";
    assert(eduroam_detail::validateConfig(config));
    config.password = "example-password";
    config.caPem = "";
    assert(eduroam_detail::validateConfig(config));
    config.caPem = "-----BEGIN CERTIFICATE-----\nfixture\n-----END CERTIFICATE-----";

    std::string ssid(32, 'a');
    config.ssid = ssid.c_str();
    assert(!eduroam_detail::validateConfig(config));
    ssid += 'a';
    config.ssid = ssid.c_str();
    assert(eduroam_detail::validateConfig(config));
    config.ssid = "eduroam";
    config.bootstrapTime = 1;
    assert(eduroam_detail::validateConfig(config));
    config.bootstrapTime = 1795000000;
    assert(!eduroam_detail::validateConfig(config));
}
