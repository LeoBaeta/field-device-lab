# Yocto layers and SDK

[`sdk.yml`](sdk.yml) lists the layers that build the software for the device, each fixed to
a commit, and the settings of the project's SDK. The reasons are in
[ADR 0010](../../docs/adr/0010-build-target-software-with-yocto-wrynose.md).

Status: the SDK builds, and `grid-monitor` built with it passes its program tests under QEMU.
CI does the same on every pull request. It has not run on a real ARM64 device.

To cross-compile the project you do not have to build anything here: go to
[Install the SDK and build the project](#install-the-sdk-and-build-the-project).

## Fetch the layers

```bash
pipx install kas==5.5
export KAS_WORK_DIR=$PWD/build/yocto    # any folder outside Git
mkdir -p "$KAS_WORK_DIR"
kas checkout platform/yocto/sdk.yml
```

This takes about 500 MB. kas stops if a release tag no longer points to its commit.

## Build the SDK

Plan for about 50 GB of disk space and several hours. The first complete build took about
9 hours on a laptop with 8 CPU threads, limited to 4 tasks at a time. Later builds reuse
what is already in `$KAS_WORK_DIR`.

```bash
kas build platform/yocto/sdk.yml
```

The installer is written to `$KAS_WORK_DIR/build/tmp/deploy/sdk/`, next to the lists of the
packages it contains (`.manifest`).

- To pause, press Ctrl+C once and wait: BitBake finishes the running tasks. The same command
  continues from there.
- To limit the load on your computer, put `BB_NUMBER_THREADS` and `PARALLEL_MAKE` in a second
  kas file outside Git, and join the two with a colon: `kas build platform/yocto/sdk.yml:FILE`.

### Ubuntu: allow user namespaces for BitBake

BitBake uses user namespaces to cut the network off from its tasks. Ubuntu 23.10 and later
block them for programs without an AppArmor profile, and BitBake stops with
`User namespaces are not usable by BitBake, possibly due to AppArmor`. Allow them for this
one program, in `/etc/apparmor.d/bitbake-field-device-lab`:

```
abi <abi/4.0>,
include <tunables/global>
profile bitbake-field-device-lab /FULL/PATH/TO/build/yocto/bitbake/bin/bitbake flags=(unconfined) {
  userns,
}
```

Write the full path of your `$KAS_WORK_DIR`, then load the profile:

```bash
sudo apparmor_parser -r /etc/apparmor.d/bitbake-field-device-lab
```

Do not turn the restriction off for the whole system.

## Install the SDK and build the project

```bash
tools/install-sdk.py
```

This downloads the published SDK (250 MB), checks its SHA-256 against
[`sdk-release.toml`](sdk-release.toml), and installs it in `build/yocto-sdk`. To try an SDK that
you built yourself, run its installer instead:

```bash
sh "$KAS_WORK_DIR"/build/tmp/deploy/sdk/poky-*-toolchain-*.sh -y -d "$PWD/build/yocto-sdk"
```

The installed SDK takes about 2 GB. Its files contain the full path of the folder, so do not move it: install
it again instead. Then, in a terminal that you use only for the cross build:

```bash
. build/yocto-sdk/environment-setup-armv8a-poky-linux
cmake --preset arm64-release
cmake --build --preset arm64-release
ctest --preset arm64-release
```

- Without the first line CMake says `Could not use disabled preset "arm64-release"`.
- The compiler and `nlohmann_json` come from the SDK. Conan is not used.
- The unit tests are not built for the target
  ([ADR 0007](../../docs/adr/0007-use-conan-for-explicit-host-dependencies.md)). The program
  tests run the ARM64 `grid-monitor` with the SDK's QEMU, against the same golden file as the
  host builds.
- QEMU runs the program, not the device: it says nothing about speed, the kernel or the board.

To run the program by hand:

```bash
qemu-aarch64 -L "$OECORE_TARGET_SYSROOT" build/arm64/Release/grid-monitor --scenario phase-b-voltage-sag
```

`tools/check-hardening.py build/arm64/Release` checks its protections against exploits.

## Prepare an SDK release

Whoever publishes the SDK must also offer the source code of the programs in it
([ADR 0011](../../docs/adr/0011-publish-the-sdk-as-a-release.md)). `sdk-sources.yml` saves it
during the build:

```bash
kas build platform/yocto/sdk.yml:platform/yocto/sdk-sources.yml
tools/package-sdk.py "$KAS_WORK_DIR" build/sdk-release
```

The second command puts the release files together: the installer, its package lists and SPDX
file, the licence texts, the source code with the layers, and `SHA256SUMS`. It writes nothing
if the source or the licence text of a package is missing. Plan for 5 GB of disk space.

The check is needed because Yocto's `archiver` class skips a source without a warning when
BitBake downloaded it as a shallow Git archive, as happened with binutils. The script takes
such a source from the download folder.

Turning `sdk-sources.yml` on or off makes BitBake remove files from `build/tmp/deploy`, even
in a dry run (`bitbake -n`). It makes them again in the next build.

## Take newer commits

1. Read the release notes of the new Yocto 6.0.x version.
2. Change `tag` and `commit` in `sdk.yml`. `git ls-remote URL 'refs/tags/yocto-6.0*'` shows
   both; the commit is on the line that ends in `^{}`. For meta-openembedded, take the head
   of `wrynose`.
3. Change the versions in the [dependency register](../../docs/security/dependencies.toml).
4. `tools/dependencies.py check` fails if a layer is not fixed to a full commit, is not
   registered, or has another version in the register. CI runs it too.
5. It also fails until there is a new SDK: build and
   [publish it](../../docs/releasing.md#release-the-yocto-sdk), then change `sdk-release.toml`
   and the register in the same pull request as the layers.
