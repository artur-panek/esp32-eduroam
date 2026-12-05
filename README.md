# ESP32Eduroam

eduroam client for the original ESP32 using PEAP with EAP-MSCHAPv2. Checks the institution's CA, RADIUS name and certificate dates. Requires the Arduino-ESP32 framework **3.3.12**.

## Installation

### PlatformIO

```ini
[env:esp32]
platform = platformio/espressif32 @ 8.0.0
platform_packages =
    platformio/framework-arduinoespressif32 @ 4.30312.261116
    platformio/framework-arduinoespressif32-esp32-libs @ 3.3.12
board = esp32doit-devkit-v1
framework = arduino
lib_deps = https://github.com/artur-panek/esp32-eduroam.git#v1.0.0
```

### Arduino IDE

Install **esp32 by Espressif Systems 3.3.12** in Boards Manager. Download [ESP32Eduroam-1.0.0.zip](https://github.com/artur-panek/esp32-eduroam/releases/download/v1.0.0/ESP32Eduroam-1.0.0.zip) and install it through **Sketch → Include Library → Add .ZIP Library**. Use the release ZIP, not GitHub's source archive: it contains the certificate-date verification library and linker settings.

## Configure a connection

Open **File → Examples → ESP32Eduroam → ThomasMore** or use the [example sketch](examples/ThomasMore/ThomasMore.ino). Copy `secrets.example.h` to `secrets.h` beside the sketch and fill in the credentials. They become part of the firmware.

The example uses Thomas More University College's eduroam profile. For another institution, set its CA certificates, RADIUS server name and outer identity. See [institution profiles](docs/eduroam-profile.md).

Set the UTC clock before connecting. The library rejects times before 2024-01-01. An RTC can supply the current time. For a bench test, run `python3 tools/bootstrap_time.py` shortly before flashing. In the Arduino ZIP the script is in `extras/`. Use `--output /path/to/sketch/time_config.h` for a copy of the example. A timestamp embedded in firmware goes stale while the board is off. The example starts NTP once it has an IP address.

## API

Include [`ESP32Eduroam.h`](src/ESP32Eduroam.h) and keep one `ESP32Eduroam` instance for the connection. Use it from one application task. It takes over the Wi-Fi station, disconnects any previous network and disables Wi-Fi persistence and automatic reconnection.

| `Config` field | Value |
| --- | --- |
| `username`, `password` | Inner EAP credentials. |
| `identity` | Outer EAP identity, including the realm when required. |
| `radiusName`, `caPem` | RADIUS DNS name and trusted CA certificate(s) in PEM format. |
| `ssid` | Defaults to `"eduroam"`. |
| `bootstrapTime` | Optional UTC epoch in seconds. Only advances the clock. Zero uses the existing clock. |

The `Config` object can be local to `setup()`. Keep its strings valid until `end()`.

- `begin(config)` returns `true` when the driver accepts the connection attempt. A second call while active returns `false` and leaves the existing connection running.
- Call `poll()` from `loop()`. It checks the station and retries at 30-second intervals while offline. Starting, stopping or retrying can wait up to one second for a disconnect.
- `connected()` reads the current station link and IPv4 status. `status()` returns the last observed state (`Stopped`, `Connecting`, `Connected`, `Retrying` or `Error`).
- `lastError()` and `errorCode()` report local setup or driver errors as a static string and an ESP-IDF error code. An empty string and zero indicate no recorded error. A rejected password or server certificate can leave the instance in `Retrying` with no driver error.
- `end()` disconnects, clears the enterprise credentials and releases the station. Destruction also calls `end()`. The application can then configure Wi-Fi again.

## Verification

```sh
pio run -e esp32doit-devkit-v1 -e configured
python3 tools/test_native.py
python3 tools/package_arduino.py
```

CI builds the example with blank and fixture credentials and compiles the installed Arduino ZIP. The host tests cover configuration, certificate dates and the connection lifecycle. Authentication on a campus network and reconnection after loss of coverage still need a board test.

## License

[MIT](LICENSE). The example's CA certificates are documented in the [third-party notes](THIRD_PARTY.md).

## Support and Warranty

lmao
