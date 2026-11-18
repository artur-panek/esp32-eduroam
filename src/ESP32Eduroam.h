#pragma once

#include <stdint.h>
#include <time.h>

class ESP32Eduroam {
public:
    struct Config {
        const char* username = nullptr;
        const char* password = nullptr;
        const char* identity = nullptr;
        const char* radiusName = nullptr;
        const char* caPem = nullptr;
        const char* ssid = "eduroam";
        // Optional UTC epoch supplied by the application. It only advances
        // the clock. Zero requires a clock already set by the application.
        time_t bootstrapTime = 0;
    };

    enum class Status { Stopped, Connecting, Connected, Retrying, Error };

    ESP32Eduroam() = default;
    ~ESP32Eduroam();
    ESP32Eduroam(const ESP32Eduroam&) = delete;
    ESP32Eduroam& operator=(const ESP32Eduroam&) = delete;

    // One active instance. Call lifecycle methods from the same application
    // task. Keep all configuration strings alive until end().
    bool begin(const Config& config);
    void poll();
    void end();
    bool connected() const;
    Status status() const { return status_; }
    const char* lastError() const { return error_; }
    int errorCode() const { return errorCode_; }

private:
    bool running_ = false;
    uint32_t lastAttempt_ = 0;
    Status status_ = Status::Stopped;
    const char* error_ = "";
    int errorCode_ = 0;

    bool fail(const char* message, int code);
    void stopWifi();
};
