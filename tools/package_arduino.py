"""Build an Arduino IDE ZIP with the certificate-date hook for ESP32 core 3.3.12."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]
ENVIRONMENT = "esp32doit-devkit-v1"


def main():
    version = json.loads((ROOT / "library.json").read_text(encoding="utf-8"))["version"]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "dist" / f"ESP32Eduroam-{version}.zip")
    parser.add_argument("--pio", default="pio")
    parser.add_argument("--packages", type=Path, default=Path(os.environ.get("PLATFORMIO_CORE_DIR", str(Path.home() / ".platformio"))) / "packages")
    args = parser.parse_args()
    subprocess.run([args.pio, "run", "-e", ENVIRONMENT], cwd=ROOT, check=True)
    objects = list((ROOT / ".pio/build" / ENVIRONMENT).glob("lib*/**/detail/cert_time.cpp.o"))
    if len(objects) != 1:
        raise SystemExit(f"Expected one certificate wrapper object, found {len(objects)}")
    toolchain = args.packages / "toolchain-xtensa-esp-elf/bin"
    suffix = ".exe" if os.name == "nt" else ""
    archiver = toolchain / f"xtensa-esp32-elf-ar{suffix}"
    objcopy = toolchain / f"xtensa-esp32-elf-objcopy{suffix}"
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="eduroam-package-") as temporary:
        package = Path(temporary) / "ESP32Eduroam"
        package.mkdir()
        # Explicit selections keep local credentials and generated headers out.
        for name in ("README.md", "LICENSE", "THIRD_PARTY.md", "library.properties"):
            shutil.copy2(ROOT / name, package / name)
        shutil.copytree(ROOT / "src", package / "src")
        shutil.copytree(ROOT / "docs", package / "docs")
        example = package / "examples/ThomasMore"
        example.mkdir(parents=True)
        for name in ("ThomasMore.ino", "secrets.example.h", "eduroam_profile.h"):
            shutil.copy2(ROOT / "examples/ThomasMore" / name, example / name)
        extras = package / "extras"
        extras.mkdir()
        shutil.copy2(ROOT / "docs/eduroam-profile-provenance.json", extras)
        shutil.copy2(ROOT / "tools/bootstrap_time.py", extras)
        source = extras / "source/src/detail"
        source.mkdir(parents=True)
        shutil.copy2(package / "src/ESP32Eduroam.h", extras / "source/src/ESP32Eduroam.h")
        shutil.copy2(package / "src/detail/validation.h", source / "validation.h")
        shutil.move(package / "src/detail/cert_time.cpp", source / "cert_time.cpp")
        shutil.copy2(ROOT / "tools/package_arduino.py", extras / "source/package_arduino.py")

        binary = package / "src/esp32"
        binary.mkdir()
        obj = Path(temporary) / "cert_time.o"
        subprocess.run([str(objcopy), "--strip-debug", str(objects[0]), str(obj)], check=True)
        archive = binary / "libESP32EduroamTime.a"
        subprocess.run([str(archiver), "rcsD", str(archive), str(obj)], check=True)
        properties = package / "library.properties"
        properties.write_text(properties.read_text() + "precompiled=true\n", encoding="utf-8")
        manifest = {
            "arduino_esp32": "3.3.12",
            "chip": "esp32",
            "purpose": "Certificate-date verification wrapper; all other library code builds from source.",
            "source_sha256": hashlib.sha256((source / "cert_time.cpp").read_bytes()).hexdigest(),
            "archive_sha256": hashlib.sha256(archive.read_bytes()).hexdigest(),
            "rebuild": "Run python tools/package_arduino.py from the matching source checkout after installing PlatformIO.",
        }
        (extras / "build.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        with zipfile.ZipFile(args.output, "w", compression=zipfile.ZIP_DEFLATED) as output:
            for path in sorted(package.rglob("*")):
                if path.is_file():
                    info = zipfile.ZipInfo(path.relative_to(package.parent).as_posix(), (2026, 1, 1, 0, 0, 0))
                    info.external_attr = 0o644 << 16
                    output.writestr(info, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
    print(f"Created {args.output}")


if __name__ == "__main__":
    main()
