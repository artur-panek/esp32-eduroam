#include <ESP32Eduroam.h>
#include <WiFi.h>
#include "eduroam_profile.h"

#if defined(EDUROAM_BUILD_FIXTURE)
namespace exampleSecrets {
constexpr char username[] = "fixture@example.org";
constexpr char password[] = "fixture";
constexpr char identity[] = "anonymous@thomasmore.be";
}
constexpr time_t bootstrapTime = 1795000000;
#else
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif
#if __has_include("time_config.h")
#include "time_config.h"
#else
constexpr time_t bootstrapTime = 0;
#endif
#endif

ESP32Eduroam eduroam;
ESP32Eduroam::Status previous = ESP32Eduroam::Status::Stopped;
bool started = false;

void setup() {
    Serial.begin(115200);
    delay(1000);
    ESP32Eduroam::Config config;
    config.username = exampleSecrets::username;
    config.password = exampleSecrets::password;
    config.identity = exampleSecrets::identity;
    config.radiusName = eduroamProfile::serverName;
    config.caPem = eduroamProfile::caPem;
    config.bootstrapTime = bootstrapTime;
    started = eduroam.begin(config);
    if (!started) Serial.printf("eduroam: %s (%d)\n", eduroam.lastError(), eduroam.errorCode());
}

void loop() {
    if (started) eduroam.poll();
    const auto status = eduroam.status();
    if (status != previous) {
        if (eduroam.connected()) {
            Serial.printf("eduroam connected: %s\n", WiFi.localIP().toString().c_str());
            configTime(0, 0, "time.cloudflare.com", "pool.ntp.org");
        } else if (status == ESP32Eduroam::Status::Retrying) {
            Serial.println("eduroam disconnected; retrying every 30 seconds");
        } else if (status == ESP32Eduroam::Status::Connecting) {
            Serial.println("eduroam connecting");
        }
        previous = status;
    }
    delay(10);
}
