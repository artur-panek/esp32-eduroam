# Configure eduroam for your institution

The original ESP32 configuration was based on the eduroam profile published by Thomas More University College in Belgium. The example uses the `eduroam` SSID. When you visit another campus, keep the profile from the institution that issued your account.

## Get the Wi-Fi profile

Open [eduroam CAT](https://cat.eduroam.org/), select your home institution and user group, then choose **EAP config** from the device list if available. If your institution uses its own setup portal, get the eduroam settings from campus IT. Use the CA certificates and RADIUS name published through one of those sources.

Open the downloaded `.eap-config` file in a text editor. Find the `AuthenticationMethod` block with outer `EAPMethod/Type` **25** (PEAP) and inner `InnerAuthenticationMethod/EAPMethod/Type` **26** (EAP-MSCHAPv2). Read the following fields from that same block. Profiles that require EAP-TLS client certificates or TTLS are outside this library's current scope.

| Profile field | Where it goes in a copy of the example |
| --- | --- |
| Each `ServerSideCredential/CA` | Put all of the selected method's CA certificates in `eduroamProfile::caPem` in `eduroam_profile.h`. |
| `ServerSideCredential/ServerID` | Set `eduroamProfile::serverName` to the exact DNS name. The library accepts one name. If several are listed, ask IT whether one name works across their servers. |
| `ClientSideCredential/OuterIdentity` | Set `exampleSecrets::identity` in `secrets.h`. If the field is absent, use the outer identity prescribed by IT. |

## Convert the CA certificates to PEM

If IT supplies PEM files, use them directly. For CAT entries marked `format="X.509" encoding="base64"`, copy the text **inside** each `CA` element into a separate file such as `ca-1.b64` and `ca-2.b64`. Save the following Python 3 script as `ca_to_pem.py` beside those files.

```python
import base64
import ssl
import sys
from pathlib import Path

for filename in sys.argv[1:]:
    source = Path(filename)
    body = b"".join(source.read_bytes().split())
    der = base64.b64decode(body, validate=True)
    source.with_suffix(".pem").write_text(ssl.DER_cert_to_PEM_cert(der), encoding="ascii")
```

Run `python ca_to_pem.py ca-1.b64 ca-2.b64` with the files from your profile. In `eduroam_profile.h`, replace the example certificates inside the `caPem` raw string with the complete PEM blocks, including each `BEGIN CERTIFICATE` and `END CERTIFICATE` line.

## Configure and test the board

Copy `secrets.example.h` to `secrets.h` beside the sketch. Set the outer identity from your profile and enter your institutional username and password. The credentials become part of the firmware. Set the ESP32's UTC clock before authentication so the certificate dates can be checked. [Clock setup](../README.md#configure-a-connection).

For Thomas More, the published profile contains two CA certificates, the server name `radius-tm.local.thomasmore.be` and the outer identity `anonymous@thomasmore.be`. Those are the values in the [example](../examples/ThomasMore/ThomasMore.ino). [Thomas More CAT profile](https://cat.eduroam.org/user/API.php?action=downloadInstaller&device=eap-generic&profile=3414).

Flash the sketch and open the serial monitor at 115200 baud. A successful connection prints `eduroam connected:` and the board's IP address. To check server-name verification, change only `serverName` to `wrong.invalid`, reflash and confirm the board stays disconnected. Restore the published name, reflash and confirm it gets an IP again.
