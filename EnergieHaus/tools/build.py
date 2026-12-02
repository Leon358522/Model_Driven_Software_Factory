"""Build EnergieHaus from the saved EA model without copying WLAN credentials into source."""
import argparse
import html
import json
import os
from pathlib import Path
import sqlite3
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
FQBN = "esp32:esp32:esp32:PartitionScheme=min_spiffs,UploadSpeed=115200"


def wlan_settings():
    model = ROOT / "specs/model/EnergieHaus.qea"
    with sqlite3.connect(model.resolve().as_uri() + "?mode=ro", uri=True) as db:
        note, = db.execute("SELECT Note FROM t_object WHERE Name = 'WLAN'").fetchone()
    note = html.unescape(note or "").replace("\\r\\n", "\n")
    settings = dict(line.split(":", 1) for line in note.splitlines() if ":" in line)
    # A WLAN note without a "PW" line models an open network: an empty passphrase joins without authentication.
    return settings["Netz"].strip(), settings.get("PW", "").strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino-cli", default="arduino-cli")
    parser.add_argument("--build-path", type=Path, required=True)
    parser.add_argument("--async-tcp", type=Path, help="Explicit library directory if multiple copies are installed")
    args = parser.parse_args()
    windows_cli_from_wsl = os.name == "posix" and args.arduino_cli.lower().endswith(".exe")

    def cli_path(path):
        path = path.resolve()
        if windows_cli_from_wsl:
            return subprocess.check_output(["wslpath", "-w", str(path)], text=True).strip()
        return str(path)

    ssid, password = wlan_settings()
    args.build_path.mkdir(parents=True, exist_ok=True)
    # A Windows CLI running from WSL needs an include directory accessible to Windows.
    with TemporaryDirectory(prefix="EnergieHaus-config-", dir=args.build_path.parent.resolve()) as temp:
        config = Path(temp)
        (config / "EnergieHausWiFi.h").write_text(
            "inline constexpr char energieHausWifiSsid[] = " + json.dumps(ssid, ensure_ascii=False) + ";\n"
            "inline constexpr char energieHausWifiPassword[] = " + json.dumps(password, ensure_ascii=False) + ";\n",
            encoding="utf-8",
        )
        # Sqlite3Esp32 2.5 includes the removed esp_spi_flash.h and uses none of its APIs.
        (config / "esp_spi_flash.h").write_text("#pragma once\n#include <esp_flash.h>\n", encoding="utf-8")
        include_dir = cli_path(config).replace("\\", "/")
        if " " in include_dir:
            include_dir = '"' + include_dir + '"'
        command = [
            args.arduino_cli, "compile", "--fqbn", FQBN, "--warnings", "all",
            "--build-path", cli_path(args.build_path),
            "--build-property", f"compiler.cpp.extra_flags=-I{include_dir}",
        ]
        if args.async_tcp:
            command.extend(["--library", cli_path(args.async_tcp)])
        subprocess.run([*command, cli_path(ROOT / "src")], check=True)


if __name__ == "__main__":
    main()
