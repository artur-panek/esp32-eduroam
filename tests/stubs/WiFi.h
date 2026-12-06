#pragma once
constexpr int WIFI_OFF = 0;
constexpr int WIFI_STA = 1;
constexpr int WL_DISCONNECTED = 0;
constexpr int WL_CONNECTED = 3;
struct StubStation { bool connected() const; };
struct StubWiFi {
    StubStation STA;
    void persistent(bool);
    bool mode(int);
    void setAutoReconnect(bool);
    int status() const;
};
extern StubWiFi WiFi;
