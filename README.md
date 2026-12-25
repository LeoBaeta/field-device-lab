# Field Device Lab

[![CI](https://github.com/LeoBaeta/field-device-lab/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/LeoBaeta/field-device-lab/actions/workflows/ci.yml)

Field Device Lab is an educational C++ simulation of a fictional three-phase
distribution-feeder monitoring device. It begins as a deterministic host application
and may later expand into RTOS, embedded Linux, HMI, and utility-protocol experiments.

All measurements and operating scenarios are synthetic. This project is not protection
equipment, production control equipment, or a standards-conformant utility product.

See the [product concept](docs/product-concept.md) and
[development roadmap](docs/development-roadmap.md) for the intended scope and
milestones.
The [security context](docs/security/security-context.md) and
[threat model](docs/security/threat-model.md) describe what the device is designed to
defend against; the [interface inventory](docs/security/interfaces.md) lists what it
exposes and who may use it; the
[62443-4-2 requirements list](docs/security/62443-4-2-mapping.md) says how each targeted
requirement is designed to be met and tested.

## Prerequisites

The native development workflow uses:

- GCC with C++20 support;
- CMake 3.25 or newer;
- Ninja;
- Conan 2; and
- Python with `pipx` for an isolated Conan installation.

On Ubuntu 24.04, everything except Conan comes from APT, and Conan through pipx:

```bash
sudo apt-get update
sudo apt-get install git g++ cmake ninja-build pipx
pipx install conan
pipx ensurepath
```

Then open a new terminal, so that the shell finds `conan`.

## Get the source

```bash
git clone https://github.com/LeoBaeta/field-device-lab.git
cd field-device-lab
```

All commands below run in this folder.

## First-time Conan setup

Create a Conan profile once for the local compiler and platform:

```bash
conan profile detect
```

Review the generated profile before using it:

```bash
conan profile show
```

It must name the compiler (`compiler=gcc`). If GCC was installed only after the profile was
made, make it again with `conan profile detect --force`.

Conan stores this machine-local configuration outside the repository under
`~/.conan2/profiles/`. The project does not build with it directly: the committed host
profile [`conan/profiles/gcc-debug`](conan/profiles/gcc-debug) includes it and pins what
the project needs (GCC, Debug, standard C++20, Ninja), so every machine and CI resolve
dependencies with the same settings.

## Configure and build

Run dependency resolution explicitly before CMake configuration:

```bash
conan install . --build=missing -pr:h conan/profiles/gcc-debug
```

Then configure and build with the authored GCC Debug preset:

```bash
cmake --preset gcc-debug
cmake --build --preset gcc-debug
```

Run the tests with:

```bash
ctest --preset gcc-debug
```

### Other presets

| Preset | Build | Conan install it needs |
|---|---|---|
| `gcc-debug` | Debug, for everyday work | `-pr:h conan/profiles/gcc-debug` |
| `gcc-release` | Release (`-O3`, `NDEBUG`), warnings as errors | `-pr:h conan/profiles/gcc-release` |
| `gcc-asan` | Debug with AddressSanitizer and UBSan, warnings as errors | reuses `gcc-debug` |
| `gcc-tsan` | Debug with ThreadSanitizer, warnings as errors | reuses `gcc-debug` |
| `clang-debug` | Clang Debug with libstdc++, warnings as errors | `-pr:h conan/profiles/clang-debug` |
| `clang-asan` | Clang Debug with AddressSanitizer and UBSan | reuses `clang-debug` |
| `clang-tsan` | Clang Debug with ThreadSanitizer | reuses `clang-debug` |
| `arm64-release` | Release for 64-bit ARM, warnings as errors | none: needs the [Yocto SDK](platform/yocto/README.md) |

Clang builds live under `build/clang/` so they never share a tree with GCC builds. They need
Clang itself (`sudo apt-get install clang` on Ubuntu).

Each preset has the same name for configure, build and test:

```bash
conan install . --build=missing -pr:h conan/profiles/gcc-release
cmake --preset gcc-release
cmake --build --preset gcc-release
ctest --preset gcc-release
```

Sanitizer findings are fatal (`-fno-sanitize-recover=all`), so a report fails the test
that triggered it instead of only printing a warning. The option behind the sanitizer
presets is `FIELD_DEVICE_SANITIZERS`, a comma list passed to `-fsanitize=`.

ThreadSanitizer in GCC 13 (not Clang 18, whose runtime re-executes itself with address
randomisation disabled) does not start on kernels with high address-randomisation
entropy (`FATAL: ThreadSanitizer: unexpected memory mapping`), which includes recent
Ubuntu kernels. Run its tests with address randomisation turned off for that command:

```bash
setarch "$(uname -m)" -R ctest --preset gcc-tsan
```

Alternatively, an administrator can lower the entropy for the whole machine with
`sudo sysctl vm.mmap_rnd_bits=28`.

### Static analysis

[`tools/static-analysis.sh`](tools/static-analysis.sh) runs clang-tidy and cppcheck over
a configured build's compile database and fails on any finding. Configure a preset
first (Clang's flags suit clang-tidy best), then run it:

```bash
conan install . --build=missing -pr:h conan/profiles/clang-debug
cmake --preset clang-debug
tools/static-analysis.sh build/clang/Debug
```

It needs `clang-tidy` (which provides `run-clang-tidy`) and `cppcheck`
(`sudo apt install clang-tidy cppcheck` on Ubuntu). The checks are configured in
[`.clang-tidy`](.clang-tidy), with a few relaxed for GoogleTest code in
[`tests/.clang-tidy`](tests/.clang-tidy), and in
[`cppcheck-suppressions.txt`](cppcheck-suppressions.txt). Every disabled check and
suppression is listed there with its reason. A single false positive is suppressed on
its line, with a comment saying why.

The rules behind these checks are in the
[secure coding standard](docs/security/coding-standard.md). To prove that the tools still
catch the mistakes it names, run:

```bash
tools/test-coding-rules.py build/clang/Debug
```

### Fuzzing

[`tools/fuzz.sh`](tools/fuzz.sh) fuzzes the frame decoder with AFL++ and the sanitizers. It
first has to find a deliberate bug in a decoder that is broken on purpose. How it works and
what was found: [docs/security/fuzzing.md](docs/security/fuzzing.md).

```bash
tools/fuzz.sh 60        # minutes; needs afl++ and libclang-rt-17-dev
```

### Compiler hardening

Every build except the sanitizer ones uses the compiler's protections against exploits
([list and reasons](docs/security/compiler-hardening.md)). The option behind them is
`FIELD_DEVICE_HARDENING`, on by default. To check a finished build:

```bash
tools/check-hardening.py build/Release
```

It needs `checksec` (`sudo apt install checksec` on Ubuntu).

### Dependencies

Every third-party component is listed in the
[dependency register](docs/security/dependencies.toml). Add a new one there in the same
change.

```bash
tools/dependencies.py check                        # register against what is really used
tools/dependencies.py sbom build/sbom/sbom.cdx.json # what ships in the device (CycloneDX)
tools/dependencies.py scan                         # known vulnerabilities (needs a network)
```

CI runs the first two and attaches the SBOM to each run. The
[vulnerability scan](.github/workflows/vulnerability-scan.yml) runs weekly and when a
dependency changes.

### Releases

A release carries checksums, a tag signed by the maintainer and build provenance signed by
GitHub. [docs/releasing.md](docs/releasing.md) explains how to verify a download and how a
release is made.

### Continuous integration

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) builds and tests the strict
presets on every push and pull request to `main`: `gcc-release`, `gcc-asan`, `gcc-tsan`
(under `setarch`, as above), `clang-debug` and `clang-tsan`, plus a static-analysis
job that runs `tools/static-analysis.sh` and `tools/test-coding-rules.py`. The
`gcc-release` and `clang-debug` jobs also check the hardening. Each job runs the same
Conan install and preset commands as a local build, on Ubuntu 24.04 (GCC 13, Clang 18),
with the Conan package cache kept between runs. The workflow has a read-only token and
pins third-party actions to commit SHAs.

The current checkpoint builds the `field_device_core` library (domain types, the
per-phase voltage-sag detector and the built-in scenario), the `grid-monitor`
executable, GoogleTest unit tests, and process-level tests that run the binary against
a golden output file.

Run the first scenario:

```bash
./build/Debug/grid-monitor --scenario phase-b-voltage-sag
```

It writes one JSON object per line: six measurements, the Phase-B sag start and end
events, and a summary. The expected output is
[`tests/integration/phase-b-voltage-sag.jsonl`](tests/integration/phase-b-voltage-sag.jsonl).
Every frame is validated before detection (identifier, time, and per-value presence,
reason, finiteness and range rules); an invalid frame stops the run with exit status 1
and a diagnostic on standard error. The rules are listed in
[`docs/design/v1-cpp-domain-and-targets.md`](docs/design/v1-cpp-domain-and-targets.md#implemented-rules-2026-12-03).

The output is deterministic, and two process tests check it. One runs the scenario with
a different time zone, locale and working directory and still expects the golden
output. The other lists the functions the binary imports (`nm`) and fails if any of them
reads a clock, random source, file, network or environment variable, or sleeps. With
this, every criterion in the [v1 executable contract](docs/specs/v1-executable-contract.md)
is met.

Generated Conan metadata, CMake user presets, and build output are placed under
`build/` or other ignored paths and must not be committed.

## Development workflow

`main` accepts changes only through pull requests whose CI checks pass; pull requests
are rebase-merged, so each commit builds and passes on its own. A versioned Git hook
refuses direct pushes to `main` before anything is sent. Enable it once per clone:

```bash
git config core.hooksPath .githooks
```

Instructions for AI coding assistants are in [CLAUDE.md](CLAUDE.md). To report a
vulnerability, see [SECURITY.md](SECURITY.md); how reports are handled is in
[docs/security/vulnerability-handling.md](docs/security/vulnerability-handling.md).

## Build-system boundary

- Conan resolves pinned dependencies and generates integration metadata.
- CMake defines project targets and consumes dependencies through imported targets.
- Ninja executes the generated compiler and linker commands.
- CMake does not download dependencies or invoke Conan.

The accepted rationale and detailed dependency graph are documented in
[ADR 0007](docs/adr/0007-use-conan-for-explicit-host-dependencies.md) and the
[v1 build and dependency design](docs/design/v1-build-and-dependencies.md).

## License

Copyright (C) 2026 Leonardo Baeta Lopes.

Licensed under the GNU General Public License, version 3 only (`GPL-3.0-only`). You may
use, study, modify and share this project; if you distribute it or work based on it,
you must do so under the same license with its source code. See [LICENSE](LICENSE).

Earlier commits were published under the Apache License 2.0; copies obtained under that
license keep it. From this commit on, the project is GPL-3.0-only.
