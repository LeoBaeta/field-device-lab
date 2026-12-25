# Yocto layers and SDK

[`sdk.yml`](sdk.yml) lists the layers that build the software for the device, each fixed to
a commit, and the settings of the project's SDK. The reasons are in
[ADR 0010](../../docs/adr/0010-build-target-software-with-yocto-wrynose.md).

Status: the SDK builds. It has not been installed or used to build the project yet.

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

## Take newer commits

1. Read the release notes of the new Yocto 6.0.x version.
2. Change `tag` and `commit` in `sdk.yml`. `git ls-remote URL 'refs/tags/yocto-6.0*'` shows
   both; the commit is on the line that ends in `^{}`. For meta-openembedded, take the head
   of `wrynose`.
3. Change the versions in the [dependency register](../../docs/security/dependencies.toml).
4. `tools/dependencies.py check` fails if a layer is not fixed to a full commit, is not
   registered, or has another version in the register. CI runs it too.
