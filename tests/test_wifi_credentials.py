from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "firmware/kuppel-alpaca/scripts"))

import wifi_credentials  # noqa: E402


class WifiCredentialTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.path = Path(self.tmp.name) / "wifi.ini"

    def tearDown(self):
        self.tmp.cleanup()

    def test_file_values_are_read_without_interpolation(self):
        self.path.write_text("[wifi]\nssid = Sternwarte\npassword = 100%geheim\n", encoding="utf-8")
        values = wifi_credentials.resolve(environ={}, path=self.path)
        self.assertEqual(values, {"ssid": "Sternwarte", "password": "100%geheim", "ap_password": ""})

    def test_environment_overrides_file_per_value(self):
        self.path.write_text("[wifi]\nssid = Datei\npassword = dateipass\n", encoding="utf-8")
        values = wifi_credentials.resolve(environ={"DOME_WIFI_PASSWORD": "envpass1"}, path=self.path)
        self.assertEqual(values["ssid"], "Datei")
        self.assertEqual(values["password"], "envpass1")

    def test_missing_file_yields_empty_values(self):
        values = wifi_credentials.resolve(environ={}, path=self.path)
        self.assertEqual(values, {"ssid": "", "password": "", "ap_password": ""})

    def test_config_path_can_be_overridden(self):
        path = wifi_credentials.default_config_path({"DOME_WIFI_FILE": str(self.path)})
        self.assertEqual(path, self.path)

    def test_c_string_escapes_quotes_backslashes_and_utf8(self):
        self.assertEqual(wifi_credentials.c_string('a"b\\c?ü1'), '"a\\"b\\\\c\\?\\303\\2741"')

    def test_template_is_created_once_and_never_overwritten(self):
        self.assertTrue(wifi_credentials.ensure_template(self.path))
        self.path.write_text("[wifi]\nssid = Eigen\n", encoding="utf-8")
        self.assertFalse(wifi_credentials.ensure_template(self.path))
        self.assertIn("Eigen", self.path.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
