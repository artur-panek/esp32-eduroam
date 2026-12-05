#include "ESP32Eduroam.h"
#include "detail/validation.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_arduino_version.h>
#include <esp_eap_client.h>
#include <esp_wifi.h>
#include <cstring>
#include <sys/time.h>

#if ESP_ARDUINO_VERSION != ESP_ARDUINO_VERSION_VAL(3, 3, 12)
#error "ESP32Eduroam currently requires Arduino-ESP32 3.3.12 (the verified EAP and mbedTLS build)."
#endif
#if !defined(CONFIG_IDF_TARGET_ESP32)
#error "ESP32Eduroam currently targets the original ESP32."
#endif

namespace {
ESP32Eduroam* owner = nullptr;
constexpr uint32_t retryMs = 30000;

esp_err_t disconnectStation() {
    const esp_err_t result = esp_wifi_disconnect();
    if (result != ESP_OK && result != ESP_ERR_WIFI_NOT_CONNECT &&
        result != ESP_ERR_WIFI_NOT_STARTED && result != ESP_ERR_WIFI_NOT_INIT) return result;
    // The driver and Arduino status update on different event queues. Wait
    // for both before replacing a profile or reporting a new connection.
    const uint32_t started = millis();
    while (WiFi.STA.connected() || WiFi.status() == WL_CONNECTED) {
        if (static_cast<uint32_t>(millis() - started) >= 1000) return ESP_ERR_TIMEOUT;
        delay(5);
    }
    return ESP_OK;
}
} // namespace

ESP32Eduroam::~ESP32Eduroam() { end(); }

bool ESP32Eduroam::fail(const char* message, int code) {
    error_ = message;
    errorCode_ = code;
    status_ = Status::Error;
    return false;
}

void ESP32Eduroam::stopWifi() {
    if (owner != this) return;
    // Disable reconnect before clearing enterprise authentication. Never
    // attempt a password-only Wi-Fi connection with these credentials.
    WiFi.setAutoReconnect(false);
    if (disconnectStation() != ESP_OK) WiFi.mode(WIFI_OFF);
    esp_wifi_sta_enterprise_disable();
    esp_eap_client_clear_identity();
    esp_eap_client_clear_username();
    esp_eap_client_clear_password();
    esp_eap_client_clear_new_password();
    esp_eap_client_clear_ca_cert();
    esp_eap_client_clear_certificate_and_key();
    esp_eap_client_set_domain_name(nullptr);
    // Retain the copied verifier name so an in-flight verification still
    // receives date checks while the Wi-Fi task completes disconnection.
    running_ = false;
    owner = nullptr;
}

bool ESP32Eduroam::begin(const Config& config) {
    if (owner != nullptr) {
        error_ = "An eduroam connection is already active; call end() first";
        errorCode_ = ESP_ERR_INVALID_STATE;
        if (owner != this) status_ = Status::Error;
        return false;
    }
    if (const char* problem = eduroam_detail::validateConfig(config)) return fail(problem, ESP_ERR_INVALID_ARG);
    if (config.bootstrapTime > time(nullptr)) {
        timeval now{};
        now.tv_sec = config.bootstrapTime;
        if (settimeofday(&now, nullptr) != 0) return fail("Could not initialize the certificate-validation clock", ESP_FAIL);
    }
    if (time(nullptr) < eduroam_detail::minimumTime) return fail("Set the system clock or provide bootstrapTime before connecting", ESP_ERR_INVALID_STATE);

    owner = this;
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_STA)) {
        owner = nullptr;
        return fail("Could not start Wi-Fi station mode", ESP_FAIL);
    }
    WiFi.setAutoReconnect(false);
    const esp_err_t disconnected = disconnectStation();
    if (disconnected != ESP_OK) {
        owner = nullptr;
        return fail("Previous Wi-Fi connection did not stop", disconnected);
    }
    // This also clears any enterprise configuration left by the application.
    const esp_err_t disabled = esp_wifi_sta_enterprise_disable();
    if (disabled != ESP_OK && disabled != ESP_ERR_INVALID_STATE) {
        stopWifi();
        return fail("Could not reset enterprise authentication", disabled);
    }
    if (!eduroam_detail::setRadiusName(config.radiusName)) {
        stopWifi();
        return fail("Could not set the certificate date-check target", ESP_ERR_INVALID_ARG);
    }

    wifi_config_t station{};
    std::memcpy(station.sta.ssid, config.ssid, std::strlen(config.ssid));
    station.sta.threshold.authmode = WIFI_AUTH_WPA2_ENTERPRISE;
    station.sta.pmf_cfg.capable = true;
    station.sta.pmf_cfg.required = false;

    auto apply = [this](esp_err_t result, const char* operation) {
        if (result == ESP_OK) return true;
        stopWifi();
        return fail(operation, result);
    };
    // WiFi.persistent(false) only takes effect during driver initialization.
    // An already-running station may still use flash storage.
    if (!apply(esp_wifi_set_storage(WIFI_STORAGE_RAM), "Could not select RAM for the Wi-Fi configuration") ||
        !apply(esp_wifi_set_config(WIFI_IF_STA, &station), "Could not configure the enterprise SSID") ||
        !apply(esp_eap_client_set_identity(reinterpret_cast<const unsigned char*>(config.identity), std::strlen(config.identity)), "Could not set the outer identity") ||
        !apply(esp_eap_client_set_username(reinterpret_cast<const unsigned char*>(config.username), std::strlen(config.username)), "Could not set the EAP username") ||
        !apply(esp_eap_client_set_password(reinterpret_cast<const unsigned char*>(config.password), std::strlen(config.password)), "Could not set the EAP password") ||
        !apply(esp_eap_client_set_ca_cert(reinterpret_cast<const unsigned char*>(config.caPem), std::strlen(config.caPem) + 1), "Could not set the trusted CA") ||
        !apply(esp_eap_client_set_domain_name(config.radiusName), "Could not set the RADIUS certificate name") ||
        !apply(esp_eap_client_set_eap_methods(ESP_EAP_TYPE_PEAP), "Could not select PEAP") ||
        !apply(esp_eap_client_set_disable_time_check(false), "Could not enable certificate date checks") ||
        !apply(esp_wifi_sta_enterprise_enable(), "Could not enable enterprise authentication") ||
        !apply(esp_wifi_connect(), "Could not start the Wi-Fi connection")) return false;

    running_ = true;
    lastAttempt_ = millis();
    status_ = Status::Connecting;
    error_ = "";
    errorCode_ = ESP_OK;
    return true;
}

void ESP32Eduroam::poll() {
    if (!running_ || owner != this) return;
    if (connected()) {
        status_ = Status::Connected;
        error_ = "";
        errorCode_ = ESP_OK;
        return;
    }
    if (status_ == Status::Connected) {
        status_ = Status::Retrying;
        lastAttempt_ = millis();
    }
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastAttempt_) < retryMs) return;
    lastAttempt_ = now;
    status_ = Status::Retrying;
    // Keep the configured CA, name and PEAP credentials across retries.
    esp_err_t result = disconnectStation();
    if (result == ESP_OK) result = esp_wifi_connect();
    errorCode_ = result;
    error_ = result == ESP_OK ? "" : "Wi-Fi reconnect failed";
}

void ESP32Eduroam::end() {
    stopWifi();
    status_ = Status::Stopped;
    error_ = "";
    errorCode_ = 0;
}

bool ESP32Eduroam::connected() const {
    return running_ && owner == this && WiFi.STA.connected() && WiFi.status() == WL_CONNECTED;
}
