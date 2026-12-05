#pragma once
#include "esp_wifi.h"
constexpr int ESP_EAP_TYPE_PEAP = 4;
esp_err_t esp_wifi_sta_enterprise_enable();
esp_err_t esp_wifi_sta_enterprise_disable();
esp_err_t esp_eap_client_set_identity(const unsigned char*, int);
esp_err_t esp_eap_client_set_username(const unsigned char*, int);
esp_err_t esp_eap_client_set_password(const unsigned char*, int);
esp_err_t esp_eap_client_set_ca_cert(const unsigned char*, int);
esp_err_t esp_eap_client_set_domain_name(const char*);
esp_err_t esp_eap_client_set_eap_methods(int);
esp_err_t esp_eap_client_set_disable_time_check(bool);
void esp_eap_client_clear_identity();
void esp_eap_client_clear_username();
void esp_eap_client_clear_password();
void esp_eap_client_clear_new_password();
void esp_eap_client_clear_ca_cert();
void esp_eap_client_clear_certificate_and_key();
