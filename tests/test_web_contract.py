from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
UI = (ROOT / "firmware/kuppel-alpaca/src/web_ui.h").read_text(encoding="utf-8")
SERVER = (ROOT / "firmware/kuppel-alpaca/src/main.cpp").read_text(encoding="utf-8")
HARDWARE = (ROOT / "firmware/kuppel-alpaca/include/HardwareConfig.h").read_text(encoding="utf-8")
MAKEFILE = (ROOT / "Makefile").read_text(encoding="utf-8")
README = (ROOT / "README.md").read_text(encoding="utf-8")


class WebContractTests(unittest.TestCase):
    def test_panel_exposes_requested_fields(self):
        for field in ("azimuth", "direction", "target", "lastRfid", "Nord", "Ost", "Süd", "West"):
            with self.subTest(field=field):
                self.assertIn(field, UI)

    def test_status_endpoint_and_manual_control_are_connected(self):
        self.assertIn('server.on("/api/status.ndjson", HTTP_GET, handleStatus)', SERVER)
        self.assertIn('"application/x-ndjson; charset=utf-8"', SERVER)
        self.assertIn('server.on("/api/move", HTTP_POST, handleMove)', SERVER)
        self.assertIn("fetch('/api/status.ndjson'", UI)
        self.assertIn("pending.split('\\n')", UI)
        self.assertIn("reader.read()", UI)
        self.assertIn("fetch('/api/move'", UI)

    def test_movement_defaults_to_fail_closed(self):
        self.assertIn("kMotorHardwareVerified = false", HARDWARE)
        self.assertIn("kEncoderAvailable = false", HARDWARE)
        self.assertIn("HardwareConfig::kMotorHardwareVerified && HardwareConfig::kEncoderAvailable", SERVER)
        self.assertIn("if (!motionAllowed())", SERVER)
        self.assertIn('status["motionAllowed"] = motionAllowed()', SERVER)
        self.assertIn('id="move-button" type="submit" disabled', UI)
        self.assertIn("s.motionAllowed !== true", UI)

    def test_manual_angle_rejects_malformed_and_out_of_range_values(self):
        self.assertIn("*end != '\\0'", SERVER)
        self.assertIn("azimuth < 0.0f || azimuth >= 360.0f", SERVER)

    def test_makefile_uses_clean_target(self):
        self.assertIn(".PHONY: all install build test clean", MAKEFILE)
        self.assertIn("clean:\n", MAKEFILE)
        self.assertNotIn("cleanup:", MAKEFILE)
        self.assertIn("make clean", README)


if __name__ == "__main__":
    unittest.main()