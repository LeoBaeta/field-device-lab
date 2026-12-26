#!/usr/bin/env python3
"""Download the project's Yocto SDK, check it, and install it.

Usage: tools/install-sdk.py [FOLDER]     (default: build/yocto-sdk)

platform/yocto/sdk-release.toml names the release and the SHA-256 of the installer. The
installer runs only if the hash is right, also when it was downloaded earlier (it is kept in
build/downloads). Needs curl. No login: the release is public.

Exit status: 0 installed, 1 refused because of the hash, 2 the command could not do its work.
"""

import hashlib
import pathlib
import re
import subprocess
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parent.parent
PIN = ROOT / "platform" / "yocto" / "sdk-release.toml"
DOWNLOADS = ROOT / "build" / "downloads"
RELEASES = "https://github.com/LeoBaeta/field-device-lab/releases/download"


def curl(url, path):
    subprocess.run(["curl", "--fail", "--location", "--proto", "=https", "--retry", "3",
                    "--no-progress-meter", "--output", path, url], check=True)


def read_pin(path):
    pin = tomllib.loads(path.read_text())
    for field, pattern in (("tag", r"sdk-\d+\.\d+\.\d+-\d+"), ("installer", r"\w[\w.+-]*\.sh"),
                           ("sha256", r"[0-9a-f]{64}")):
        if not re.fullmatch(pattern, pin.get(field, "")):
            raise ValueError(f"{path}: '{field}' is missing or has a wrong form")
    return pin


def sha256(path):
    with open(path, "rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


def install(target, pin, downloads, download):
    """Returns False if the installer is not the one we expect."""
    installer = downloads / pin["tag"] / pin["installer"]
    file = installer
    if not installer.exists():
        installer.parent.mkdir(parents=True, exist_ok=True)
        file = installer.with_suffix(".part")
        download(f"{RELEASES}/{pin['tag']}/{pin['installer']}", file)
    found = sha256(file)
    if found != pin["sha256"]:
        print(f"refused: {file} has the SHA-256\n  {found}, expected\n  {pin['sha256']}",
              file=sys.stderr)
        return False
    file.rename(installer)
    subprocess.run(["sh", installer, "-y", "-d", target], check=True)
    return True


def main(arguments, pin_file=PIN, downloads=DOWNLOADS, download=curl):
    if len(arguments) > 1 or any(argument.startswith("-") for argument in arguments):
        print(__doc__, file=sys.stderr)
        return 2
    target = pathlib.Path(arguments[0] if arguments else ROOT / "build" / "yocto-sdk").resolve()
    try:
        pin = read_pin(pin_file)
        if target.exists():
            raise ValueError(f"{target} already exists; delete it to install the SDK again")
        if not install(target, pin, downloads, download):
            return 1
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    print(f"installed {pin['tag']} in {target}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
