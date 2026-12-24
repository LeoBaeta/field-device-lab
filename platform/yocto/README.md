# Yocto layers and SDK

[`sdk.yml`](sdk.yml) lists the layers that build the software for the device, each fixed to
a commit, and the settings of the project's SDK. The reasons are in
[ADR 0010](../../docs/adr/0010-build-target-software-with-yocto-wrynose.md).

Status: the layers are fetched and fixed. The SDK has not been built yet.

## Fetch the layers

```bash
pipx install kas==5.5
export KAS_WORK_DIR=$PWD/build/yocto    # any folder outside Git
mkdir -p "$KAS_WORK_DIR"
kas checkout platform/yocto/sdk.yml
```

This takes about 500 MB. kas stops if a release tag no longer points to its commit.

## Take newer commits

1. Read the release notes of the new Yocto 6.0.x version.
2. Change `tag` and `commit` in `sdk.yml`. `git ls-remote URL 'refs/tags/yocto-6.0*'` shows
   both; the commit is on the line that ends in `^{}`. For meta-openembedded, take the head
   of `wrynose`.
3. Change the versions in the [dependency register](../../docs/security/dependencies.toml).
4. `tools/dependencies.py check` fails if a layer is not fixed to a full commit, is not
   registered, or has another version in the register. CI runs it too.
