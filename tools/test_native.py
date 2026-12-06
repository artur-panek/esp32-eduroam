"""Run certificate-verification and configuration regressions on the host."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=Path.home() / ".platformio/packages/framework-arduinoespressif32-esp32-libs")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    headers = args.sdk / "include/mbedtls/mbedtls/include"
    with tempfile.TemporaryDirectory(prefix="eduroam-tests-") as temporary:
        for name, source in (("config", "validation"), ("cert_time", "cert_time")):
            output = Path(temporary) / name
            subprocess.run([
                os.environ.get("CXX", "g++"), "-std=c++17", "-pthread", "-Wall", "-Wextra", "-Werror",
                f"-I{root / 'src'}", f"-I{headers}", str(root / f"src/detail/{source}.cpp"),
                str(root / f"tests/{name}_test.cpp"), "-o", str(output),
            ], check=True)
            subprocess.run([str(output)], check=True)
            print(f"{name}: passed")
        output = Path(temporary) / "lifecycle"
        subprocess.run([
            os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
            f"-I{root / 'tests/stubs'}", f"-I{root / 'src'}",
            str(root / "src/ESP32Eduroam.cpp"), str(root / "src/detail/validation.cpp"),
            str(root / "tests/lifecycle_test.cpp"), "-o", str(output),
        ], check=True)
        subprocess.run([str(output)], check=True)
        print("lifecycle: passed")


if __name__ == "__main__":
    main()
