#pragma once
#include <stdint.h>
using esp_err_t = int;
constexpr int ESP_OK = 0;
constexpr int ESP_FAIL = -1;
constexpr int ESP_ERR_INVALID_ARG = 0x102;
constexpr int ESP_ERR_INVALID_STATE = 0x103;
constexpr int ESP_ERR_TIMEOUT = 0x107;
constexpr int ESP_ERR_WIFI_NOT_INIT = 0x3001;
constexpr int ESP_ERR_WIFI_NOT_STARTED = 0x3002;
constexpr int ESP_ERR_WIFI_NOT_CONNECT = 0x300f;
constexpr int WIFI_IF_STA = 0;
constexpr int WIFI_STORAGE_RAM = 1;
constexpr int WIFI_AUTH_WPA2_ENTERPRISE = 5;
struct wifi_config_t {
    struct {
        uint8_t ssid[32]{};
        struct { int authmode = 0; } threshold;
        struct { bool capable = false; bool required = false; } pmf_cfg;
    } sta;
};
esp_err_t esp_wifi_disconnect();
esp_err_t esp_wifi_connect();
esp_err_t esp_wifi_set_storage(int);
esp_err_t esp_wifi_set_config(int, const wifi_config_t*);
