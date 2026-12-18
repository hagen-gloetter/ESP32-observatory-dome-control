"""Resolve Wi-Fi build credentials from outside the repository.

Priority per value: environment variable, then the local INI file
(default ~/.kuppel-alpaca/wifi.ini, override with DOME_WIFI_FILE).
"""

import configparser
import os
from pathlib import Path

ENV_KEYS = {
    "ssid": "DOME_WIFI_SSID",
    "password": "DOME_WIFI_PASSWORD",
    "ap_password": "DOME_AP_PASSWORD",
}

TEMPLATE = """# Local Wi-Fi credentials for kuppel-alpaca. Never commit this file.
[wifi]
ssid =
password =
# Optional, at least 8 characters: password of the setup hotspot.
ap_password =
"""


def default_config_path(environ=os.environ):
    override = environ.get("DOME_WIFI_FILE")
    if override:
        return Path(override).expanduser()
    return Path.home() / ".kuppel-alpaca" / "wifi.ini"


def read_config_file(path):
    if not path.is_file():
        return {}
    parser = configparser.ConfigParser(interpolation=None)
    parser.read(path, encoding="utf-8")
    if not parser.has_section("wifi"):
        return {}
    return {key: parser.get("wifi", key, fallback="") for key in ENV_KEYS}


def resolve(environ=os.environ, path=None):
    path = path or default_config_path(environ)
    file_values = read_config_file(path)
    return {
        key: environ.get(env_key) or file_values.get(key, "")
        for key, env_key in ENV_KEYS.items()
    }


def c_string(value):
    # Octal escapes have a fixed width, so following characters cannot be
    # misparsed as part of the escape (unlike \x).
    out = []
    for byte in value.encode("utf-8"):
        char = chr(byte)
        if char in '"\\?':
            out.append("\\" + char)
        elif 0x20 <= byte < 0x7F:
            out.append(char)
        else:
            out.append("\\%03o" % byte)
    return '"' + "".join(out) + '"'


def render_header(values):
    lines = [
        "#pragma once",
        "// Generated at build time from local Wi-Fi settings. Do not commit.",
        "#define DOME_WIFI_SSID " + c_string(values["ssid"]),
        "#define DOME_WIFI_PASSWORD " + c_string(values["password"]),
        "#define DOME_AP_PASSWORD " + c_string(values["ap_password"]),
    ]
    return "\n".join(lines) + "\n"


def write_if_changed(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_text(encoding="utf-8") == content:
        return False
    path.write_text(content, encoding="utf-8")
    return True


def ensure_template(path):
    if path.exists():
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(TEMPLATE, encoding="utf-8")
    return True
