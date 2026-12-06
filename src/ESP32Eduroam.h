#pragma once

#include <stdint.h>
#include <time.h>

class ESP32Eduroam {
public:
    // Strings are null-terminated and must remain valid until end(). Lengths
    // below are in bytes, excluding the terminator. Config itself is not kept.
    struct Config {
        // Inner EAP-MSCHAPv2 credentials: 1–127 and 1–4096 bytes respectively.
        const char* username = nullptr;
        const char* password = nullptr;
        // Outer EAP identity, including the institution's realm: 1–127 bytes.
        const char* identity = nullptr;
        // One exact RADIUS DNS name, without wildcards: at most 253 bytes.
        const char* radiusName = nullptr;
        // Trusted CA certificate(s) in PEM format: at most 65535 bytes.
        const char* caPem = nullptr;
        // Station SSID: 1–32 bytes.
        const char* ssid = "eduroam";
        // Optional current UTC epoch in seconds. Only advances the clock.
        // Zero uses the existing clock. Dates before 2024 are rejected.
        time_t bootstrapTime = 0;
    };

    enum class Status {
        Stopped,    // Not started, or end() has been called.
        Connecting, // The initial connection attempt was accepted.
        Connected,  // poll() last observed a station link and IPv4 address.
        Retrying,   // Offline; poll() retries at 30-second intervals.
        Error       // Connection setup failed for this instance.
    };

    ESP32Eduroam() = default;
    ~ESP32Eduroam();
    ESP32Eduroam(const ESP32Eduroam&) = delete;
    ESP32Eduroam& operator=(const ESP32Eduroam&) = delete;

    // Takes over the Wi-Fi station and starts an asynchronous connection.
    // True means the driver accepted the request. Calling again while active
    // returns false and leaves that connection running. One instance owns the
    // station at a time; use it from one application task. Disconnecting a
    // previous network can wait up to one second.
    bool begin(const Config& config);
    // Updates status and retries while disconnected. Call from loop(). A retry
    // can wait up to one second for the previous connection to stop.
    void poll();
    // Disconnects, clears credentials and errors, and releases the station.
    // Switches Wi-Fi off if disconnection takes longer than one second.
    // Safe to repeat; also called by the destructor.
    void end();
    // Current station link and IPv4 status. status() is the last observed state.
    bool connected() const;
    Status status() const { return status_; }
    // Local setup or driver error; empty string and zero mean none recorded.
    // A rejected password or certificate need not produce a driver error.
    // The string is static and must not be freed. Codes are ESP-IDF errors.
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
