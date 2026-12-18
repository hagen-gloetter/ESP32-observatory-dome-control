# PlatformIO pre-build script: generates WifiBuildConfig.h in the build
# directory so credentials never live inside the repository.
import os
import sys
from pathlib import Path

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

sys.path.insert(0, os.path.join(env.subst("$PROJECT_DIR"), "scripts"))  # noqa: F821
import wifi_credentials  # noqa: E402

config_path = wifi_credentials.default_config_path()
values = wifi_credentials.resolve(path=config_path)

if not values["ssid"]:
    if wifi_credentials.ensure_template(config_path):
        print("[wifi-config] created template %s" % config_path)
    print("[wifi-config] WARNING: no Wi-Fi SSID in %s or DOME_WIFI_SSID." % config_path)
    print("[wifi-config] WARNING: the device will open its setup hotspot unless credentials are stored on it.")
else:
    print("[wifi-config] using ssid=%s from environment or %s" % (values["ssid"], config_path))

errors = []
if len(values["ssid"].encode("utf-8")) > 32:
    errors.append("ssid must have at most 32 bytes")
if values["password"] and not 8 <= len(values["password"].encode("utf-8")) <= 63:
    errors.append("password must be empty or have 8 to 63 bytes")
if values["ap_password"] and not 8 <= len(values["ap_password"].encode("utf-8")) <= 63:
    errors.append("ap_password must be empty or have 8 to 63 bytes")
if errors:
    for error in errors:
        sys.stderr.write("[wifi-config] ERROR: %s (%s)\n" % (error, config_path))
    env.Exit(1)  # noqa: F821

generated_dir = Path(env.subst("$BUILD_DIR")) / "generated"  # noqa: F821
wifi_credentials.write_if_changed(generated_dir / "WifiBuildConfig.h", wifi_credentials.render_header(values))
env.Append(CPPPATH=[str(generated_dir)])  # noqa: F821
