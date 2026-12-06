// Model delayed Arduino disconnect events while exercising the real library
// lifecycle. The stand-ins assert that no profile is replaced while connected.
#include "ESP32Eduroam.h"
#include "detail/validation.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_eap_client.h>
#include <cassert>
#include <cstring>

namespace {
uint32_t clockMs = 0;
bool linkUp = false;
int wifiStatus = WL_DISCONNECTED;
int queuedDisconnect = 0;
bool stallDisconnect = false;
bool enterprise = false;
bool ramStorage = false;
bool credentialsSet = false;
bool failDomain = false;
int connects = 0;
int configs = 0;
int identitySets = 0;
int cleared = 0;
const char* radius = nullptr;
const unsigned char* ca = nullptr;

void assertStopped() { assert(!linkUp && wifiStatus != WL_CONNECTED); }
void markConnected() { linkUp = true; wifiStatus = WL_CONNECTED; }

ESP32Eduroam::Config profile() {
    ESP32Eduroam::Config config;
    config.username = "student@example.org";
    config.password = "example-password";
    config.identity = "anonymous@example.org";
    config.radiusName = "radius.example.org";
    config.caPem = "-----BEGIN CERTIFICATE-----\nfixture\n-----END CERTIFICATE-----";
    return config;
}
} // namespace

StubWiFi WiFi;
uint32_t millis() { return clockMs; }
void delay(uint32_t amount) {
    clockMs += amount;
    if (queuedDisconnect && !stallDisconnect && --queuedDisconnect == 0) {
        linkUp = false;
        wifiStatus = WL_DISCONNECTED;
    }
}
bool StubStation::connected() const { return linkUp; }
void StubWiFi::persistent(bool persist) { assert(!persist); }
bool StubWiFi::mode(int mode) {
    if (mode == WIFI_OFF) { linkUp = false; wifiStatus = WL_DISCONNECTED; queuedDisconnect = 0; }
    return true;
}
void StubWiFi::setAutoReconnect(bool enable) { assert(!enable); }
int StubWiFi::status() const { return wifiStatus; }

esp_err_t esp_wifi_disconnect() {
    if (linkUp || wifiStatus == WL_CONNECTED) queuedDisconnect = 3;
    return ESP_OK;
}
esp_err_t esp_wifi_connect() {
    assertStopped();
    assert(enterprise && credentialsSet && ca && radius);
    ++connects;
    return ESP_OK;
}
esp_err_t esp_wifi_set_storage(int storage) {
    assert(storage == WIFI_STORAGE_RAM);
    ramStorage = true;
    return ESP_OK;
}
esp_err_t esp_wifi_set_config(int iface, const wifi_config_t* config) {
    assertStopped();
    assert(ramStorage && iface == WIFI_IF_STA && config->sta.threshold.authmode == WIFI_AUTH_WPA2_ENTERPRISE);
    ++configs;
    return ESP_OK;
}
esp_err_t esp_wifi_sta_enterprise_enable() { enterprise = true; return ESP_OK; }
esp_err_t esp_wifi_sta_enterprise_disable() { assertStopped(); enterprise = false; return ESP_OK; }
esp_err_t esp_eap_client_set_identity(const unsigned char*, int) { ++identitySets; return ESP_OK; }
esp_err_t esp_eap_client_set_username(const unsigned char*, int) { return ESP_OK; }
esp_err_t esp_eap_client_set_password(const unsigned char*, int) { credentialsSet = true; return ESP_OK; }
esp_err_t esp_eap_client_set_ca_cert(const unsigned char* value, int) { ca = value; return ESP_OK; }
esp_err_t esp_eap_client_set_domain_name(const char* value) {
    radius = value;
    return value && failDomain ? ESP_FAIL : ESP_OK;
}
esp_err_t esp_eap_client_set_eap_methods(int methods) { assert(methods == ESP_EAP_TYPE_PEAP); return ESP_OK; }
esp_err_t esp_eap_client_set_disable_time_check(bool disabled) { assert(!disabled); return ESP_OK; }
void esp_eap_client_clear_identity() { ++cleared; }
void esp_eap_client_clear_username() {}
void esp_eap_client_clear_password() { credentialsSet = false; }
void esp_eap_client_clear_new_password() {}
void esp_eap_client_clear_ca_cert() { ca = nullptr; }
void esp_eap_client_clear_certificate_and_key() {}
bool eduroam_detail::setRadiusName(const char*) { assertStopped(); return true; }

int main() {
    ESP32Eduroam wifi;
    auto config = profile();

    // A pre-existing Wi-Fi connection's delayed status must be drained first.
    markConnected();
    assert(wifi.begin(config));
    assert(clockMs == 15 && !wifi.connected());
    assert(wifi.status() == ESP32Eduroam::Status::Connecting);
    const int initialConfigs = configs;
    assert(!wifi.begin(config) && configs == initialConfigs);
    {
        ESP32Eduroam second;
        assert(!second.begin(config));
    }
    markConnected();
    wifi.poll();
    assert(wifi.connected() && wifi.status() == ESP32Eduroam::Status::Connected);

    // Retries keep the original EAP settings and do not reassign borrowed CAs.
    linkUp = false;
    // The link event can arrive before Arduino clears WL_CONNECTED.
    assert(!wifi.connected());
    wifi.poll();
    assert(wifi.status() == ESP32Eduroam::Status::Retrying);
    wifiStatus = WL_DISCONNECTED;
    const int beforeRetry = connects;
    clockMs += 29999;
    wifi.poll();
    assert(connects == beforeRetry);
    ++clockMs;
    wifi.poll();
    assert(connects == beforeRetry + 1 && configs == initialConfigs && identitySets == 1);

    // An associated station may still be waiting for DHCP when the timer fires.
    linkUp = true;
    stallDisconnect = true;
    clockMs += 30000;
    wifi.poll();
    assert(connects == beforeRetry + 1 && wifi.errorCode() == ESP_ERR_TIMEOUT);
    stallDisconnect = false;
    clockMs += 30000;
    wifi.poll();
    assert(connects == beforeRetry + 2 && wifi.errorCode() == ESP_OK);
    assert(std::strcmp(wifi.lastError(), "") == 0);

    // end() waits too, releases the borrowed profile, and supports a new one.
    markConnected();
    wifi.end();
    assert(!wifi.connected() && !enterprise && !credentialsSet && !ca && !radius && cleared == 1);
    config.radiusName = "radius.new.example.org";
    assert(wifi.begin(config) && std::strcmp(radius, config.radiusName) == 0);
    wifi.end();

    // A failed setup clears partial credentials and releases single ownership.
    failDomain = true;
    assert(!wifi.begin(config));
    assert(wifi.status() == ESP32Eduroam::Status::Error && !ca && !credentialsSet && !enterprise);
    failDomain = false;
    assert(wifi.begin(config));
    wifi.end();

    // Never replace a profile if the old connection cannot be stopped.
    markConnected();
    stallDisconnect = true;
    const int beforeFailure = configs;
    const uint32_t start = clockMs;
    assert(!wifi.begin(config) && wifi.errorCode() == ESP_ERR_TIMEOUT);
    assert(clockMs - start == 1000 && configs == beforeFailure);
    stallDisconnect = false;
    assert(wifi.begin(config));
    markConnected();
    stallDisconnect = true;
    wifi.end(); // Falls back to switching the station off before clearing EAP.
    assert(!linkUp && !enterprise && !ca);
    stallDisconnect = false;

    clockMs = UINT32_MAX - 100;
    assert(wifi.begin(config));
    const int beforeWrap = connects;
    clockMs += 30000;
    wifi.poll();
    assert(connects == beforeWrap + 1);
    wifi.end();
}
