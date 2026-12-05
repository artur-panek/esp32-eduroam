# Third-party notes

ESP32Eduroam uses the Wi-Fi enterprise and mbedTLS APIs supplied by the separately installed Espressif Arduino core. This repository does not redistribute the SDK.

The Thomas More example contains public CA certificates, a RADIUS server name and an anonymous outer identity from [eduroam CAT profile 3414](https://cat.eduroam.org/user/API.php?action=downloadInstaller&device=eap-generic&profile=3414), retrieved on 18 November 2026. These are trust settings, not client credentials. Their hashes and certificate details are recorded in [the provenance file](docs/eduroam-profile-provenance.json).

The Arduino distribution includes this project's MIT-licensed certificate-date wrapper compiled for the original ESP32 and Arduino-ESP32 3.3.12. Its source and build manifest accompany the archive.
