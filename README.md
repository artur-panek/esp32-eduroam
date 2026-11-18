# ESP32Eduroam

C++ library for connecting ESP32 to eduroam using PEAP and EAP-MSCHAPv2. It configures the institution's CA certificates and RADIUS name, checks certificate dates, and retries after Wi-Fi loss.

The application owns its clock and credentials. The library has no VPN, HTTP client or background task. Call `poll()` from `loop()`.

## Supported setup

Version 0.1.0 is a pre-release.

| | Supported setup |
| --- | --- |
| Hardware | Original ESP32 |
| Framework | Arduino-ESP32 3.3.12 |
| Build tools | PlatformIO and Arduino IDE |

Builds and host regression tests pass. Testing the library on a board, including reconnection, is still pending. Other EAP methods and ESP32 variants are not covered by this release.

## Install

### Arduino IDE

Download **ESP32Eduroam-0.1.0.zip** from the [v0.1.0 release](https://github.com/artur-panek/esp32-eduroam/releases/tag/v0.1.0). Install **esp32 by Espressif Systems 3.3.12** in Boards Manager. Import the ZIP with **Sketch → Include Library → Add .ZIP Library**, then open **File → Examples → ESP32Eduroam → ThomasMore**.

You can also get the ZIP from a successful [Verify workflow](https://github.com/artur-panek/esp32-eduroam/actions/workflows/verify.yml) run's `ESP32Eduroam` artifact, or generate it locally with `python tools/package_arduino.py`. GitHub's **Source code (zip)** archive is not the installable library package.

The Arduino package includes a small ESP32 archive for the certificate-date link hook. The rest of the library builds from source. Its source and build information are included under `extras/`.

### PlatformIO

Add the library to a project using the pinned framework below:

```ini
[env:esp32]
platform = platformio/espressif32 @ 8.0.0
platform_packages =
    platformio/framework-arduinoespressif32 @ 4.30312.261116
    platformio/framework-arduinoespressif32-esp32-libs @ 3.3.12
board = esp32doit-devkit-v1
framework = arduino
lib_deps = https://github.com/artur-panek/esp32-eduroam.git
monitor_speed = 115200
```

The library applies its required linker flag automatically. To build the included example from this checkout, run `pio run -e esp32doit-devkit-v1`.

## Configure the example

Copy `examples/ThomasMore/secrets.example.h` to `secrets.h` in the same sketch folder and enter your eduroam username and password. The example contains Thomas More's public CA chain, RADIUS name and outer identity. For another institution, replace those values with its official [eduroam CAT](https://cat.eduroam.org/) settings. Keep certificate validation enabled.

The clock must be set **before** enterprise authentication. With a trusted RTC, leave `bootstrapTime` at zero. For a freshly prepared board, the helper writes an explicit UTC epoch from your computer:

```sh
python tools/bootstrap_time.py
```

For an Arduino sketch copied elsewhere, run the packaged helper with `--output` pointing to `time_config.h` in that sketch folder. Check your computer's time before generating it. The example synchronizes with NTP after Wi-Fi connects.

A saved bootstrap timestamp is approximate: after a cold boot it does not know how long the board was stored. Refresh it before flashing a long-stored device, or supply a trusted RTC. The library rejects an unset clock; it cannot establish that a plausible clock is accurate.

## Use it in your sketch

Keep the configuration strings alive until `end()` and use one active instance. Call lifecycle methods from the same application task.

```cpp
#include <ESP32Eduroam.h>

ESP32Eduroam eduroam;

void setup() {
    ESP32Eduroam::Config config;
    config.username = username;
    config.password = password;
    config.identity = outerIdentity;
    config.radiusName = radiusName;
    config.caPem = trustedCaPem;
    config.bootstrapTime = utcEpoch; // Or 0 with an already-set RTC.
    eduroam.begin(config);
}

void loop() {
    eduroam.poll();
    if (eduroam.connected()) {
        // Run your application, including a separate VPN client if needed.
    }
    delay(10);
}
```

`begin()` returns when configuration and the connection attempt have started. Use `connected()` to check Wi-Fi, `status()` for progress, and `lastError()` / `errorCode()` for setup or retry errors. `poll()` retries every 30 seconds without changing the EAP settings. `end()` disconnects and clears the enterprise credentials. Starting or ending a connection can wait up to one second for Wi-Fi disconnect events. Authentication failures appear as an unsuccessful connection; the library does not invent a driver diagnosis.

## Certificate checks

The pinned ESP32 SDK omits mbedTLS's built-in certificate date checks. The library wraps the SDK chain verifier for the configured RADIUS name and adds dates to every certificate in its selected chain. CA validation, name validation, existing callbacks and verification failure flags remain intact. Unrelated TLS connections pass through unchanged.

The CA is public, but the password is embedded in the resulting firmware. Keep configured headers and firmware images out of public repositories.

## Development

```sh
pio run -e esp32doit-devkit-v1 -e configured
python tools/test_native.py
python tools/package_arduino.py
```

The `configured` environment uses disposable example credentials. Native regressions cover certificate expiry, future validity, clock failure, runtime name changes, preservation of trust/name failures, configuration bounds, delayed disconnects, restarts and partial setup failures. The verification workflow also compiles the generated Arduino ZIP and checks that its linker hook is present.

## License

Original code is [MIT licensed](LICENSE). The example CA data comes from the institution's public profile; see [Third-party notes](THIRD_PARTY.md) and the [profile provenance](docs/eduroam-profile-provenance.json).

## Support and Warranty

lmao
