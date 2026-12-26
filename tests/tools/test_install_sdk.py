"""Tests of tools/install-sdk.py with a made-up installer. No network.

Run: python3 -m unittest discover -s tests/tools
"""

import contextlib
import hashlib
import importlib.util
import io
import pathlib
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parents[2] / "tools" / "install-sdk.py"
spec = importlib.util.spec_from_file_location("install_sdk", TOOL)
install = importlib.util.module_from_spec(spec)
spec.loader.exec_module(install)

# Like the real one, it is called with -y -d FOLDER.
INSTALLER = b'#!/bin/sh\n[ "$1 $2" = "-y -d" ] && mkdir -p "$3" && touch "$3/installed"\n'


class InstallSdkTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = pathlib.Path(folder.name)
        self.target = self.work / "sdk"
        self.kept = self.work / "downloads" / "sdk-6.0.5-1" / "sdk.sh"
        self.pin = self.work / "sdk-release.toml"
        self.write_pin()
        self.requests = []

    def write_pin(self, **fields):
        pin = {"tag": "sdk-6.0.5-1", "installer": "sdk.sh",
               "sha256": hashlib.sha256(INSTALLER).hexdigest(), **fields}
        self.pin.write_text("".join(f'{k} = "{v}"\n' for k, v in pin.items()))

    def run_tool(self, content=INSTALLER):
        def download(url, path):
            self.requests.append(url)
            path.write_bytes(content)
        messages = io.StringIO()
        with contextlib.redirect_stderr(messages), contextlib.redirect_stdout(messages):
            status = install.main([str(self.target)], self.pin, self.work / "downloads", download)
        return status, messages.getvalue()

    def assert_not_installed(self, status, expected=1):
        self.assertEqual(status, expected)
        self.assertFalse(self.target.exists())

    def test_downloads_checks_and_installs(self):
        status, messages = self.run_tool()
        self.assertEqual(status, 0, messages)
        self.assertTrue((self.target / "installed").exists())
        self.assertEqual(self.requests, ["https://github.com/LeoBaeta/field-device-lab/releases/"
                                         "download/sdk-6.0.5-1/sdk.sh"])

    def test_changed_download_is_not_run(self):
        status, messages = self.run_tool(INSTALLER + b"touch elsewhere\n")
        self.assert_not_installed(status)
        self.assertIn("SHA-256", messages)
        self.assertFalse(self.kept.exists(), "a refused download must not be kept")

    def test_kept_download_is_used_again(self):
        self.kept.parent.mkdir(parents=True)
        self.kept.write_bytes(INSTALLER)
        self.assertEqual(self.run_tool()[0], 0)
        self.assertEqual(self.requests, [])

    def test_kept_download_is_checked_again(self):
        self.kept.parent.mkdir(parents=True)
        self.kept.write_bytes(INSTALLER + b"touch elsewhere\n")
        self.assert_not_installed(self.run_tool()[0])

    def test_existing_folder_is_not_touched(self):
        self.target.mkdir()
        self.assertEqual(self.run_tool()[0], 2)
        self.assertEqual(list(self.target.iterdir()), [])

    def test_strange_names_in_the_pin_are_refused(self):
        for fields in ({"tag": "v1.0.0"}, {"tag": "sdk-6.0.5-1/../x"}, {"installer": "../sdk.sh"},
                       {"sha256": ""}, {"sha256": "abc"}):
            self.write_pin(**fields)
            self.assert_not_installed(self.run_tool()[0], 2)
        self.assertEqual(self.requests, [])


if __name__ == "__main__":
    unittest.main()
