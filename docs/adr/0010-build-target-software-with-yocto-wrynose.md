# ADR 0010: Build the target software with Yocto 6.0 (Wrynose), 64-bit ARM first

Status: accepted

Date: 2026-12-24

## Context

Everything so far is built for the development host. The next step is to compile the same
code for the device's processor, and later to build the device's whole Linux system.
ADR 0007 made Yocto the source of target dependencies, but no release or target has been
chosen.

The release decides the compiler, the C library, the kernel, the versions of our
dependencies and how long security fixes arrive. Changing it later means testing all of
that again.

The constraints:

- `grid-monitor` asks CMake for `nlohmann_json` 3.12.0 or a later 3.x version. The version
  on the host and on the target should be the same, so that the tests on the host say
  something about the target.
- The device needs security fixes for years (T-30), so only a long-term support (LTS)
  release fits.
- The application processor is assumed to be an i.MX 93-class SoC, which is 64-bit ARM. The
  product concept also names the BeagleBone Black, which is 32-bit ARM. One SDK serves only
  one of them.
- Continuous integration needs a cross-compiler before any board is involved.

What the two LTS releases contain (read from their layers on 2026-12-24):

| | 5.0 Scarthgap | 6.0 Wrynose |
|---|---|---|
| Supported until | April 2028 | April 2030 |
| nlohmann-json | 3.11.3 | 3.12.0 |
| GoogleTest | 1.14.0 | 1.17.0 |
| GCC | 13.5 | 15.3 |
| glibc | 2.39 | 2.43 |
| Kernel (`linux-yocto`) | 6.6 | 6.18 |
| i.MX 93 machines in `meta-freescale` | three | more, including low-cost development boards |
| BeagleBone in `meta-ti` | yes | yes |

## Decision

1. **Release:** software for the device is built with **Yocto Project 6.0 (Wrynose)** and
   the `wrynose` branches of the other layers.
2. **First target:** 64-bit ARM, with the machine `genericarm64`. It needs no vendor files,
   and the programs can run under QEMU. The chosen board's machine follows with the board.
3. **SDK:** we build our own from `openembedded-core`, `meta-yocto` and
   `meta-openembedded`, with `nlohmann-json` in it. The cross build takes its compiler,
   system libraries and dependencies from this SDK only, never from Conan or the host.
4. **Pinned layers:** every layer is fixed to a commit in this repository. Taking newer
   commits of the release branch is a change of its own, reviewed like any other.
5. **Host builds do not change.** They keep GCC 13, Clang 18 and Conan. Host tests are not
   built for the target (ADR 0007).

## Security review

- **Threats:** works against T-30, because fixes arrive until April 2030. It adds to T-29:
  the layers, and the sources they download, are new places where malicious code could
  enter. Pinned commits, and the checksums and commits in the recipes, limit this. It
  creates no new threat.
- **Interfaces and boundaries:** none. No interface of the device changes.
- **Requirements:** a basis for EDR 3.10 (updates), EDR 3.14 (boot) and CR 7.8 (component
  inventory), but provides none of them yet. Settles no Open point.
- **Privileges and secrets:** none. The SDK holds no keys. Building it needs no root rights.
- **When it fails:** a failed build ships nothing. A wrong version of a dependency stops the
  CMake configuration.
- **Still open:** the vulnerability scan and the SBOM cover only what Conan resolves, so
  they do not see what the SDK provides. They have to be extended before a target build is
  released. See also "Deferred decisions".
- **Documents updated:** none yet. The change that adds the SDK registers the layers in the
  dependency register and updates section 7 of the threat model. Interface inventory: not
  affected.

Reviewed by: Claude (AI assistant), which also drafted this record, 2026-12-24.
Independent of the author: no. Accepted by the maintainer, 2026-12-24.

## Consequences

### Benefits

- The code needs no change. A trial on 2026-12-24 built it with GCC 15.2 and
  `nlohmann_json` 3.12.0, with warnings as errors: natively, where all 86 tests passed, and
  for 64-bit and 32-bit ARM, where the programs were built but not run. The trial used
  Ubuntu's compilers, not a Yocto SDK.
- Host and target use the same version of the JSON library.
- A second compiler version checks the code.
- The generic machine separates problems of our build from problems of a board.

### Costs and constraints

- Building the SDK takes much disk space: the Yocto manual asks for 140 GB for an image
  build.
- The target compiler (GCC 15) is newer than the host's (GCC 13), so a warning or an
  optimisation problem can appear only in the target build.
- `genericarm64` code is not tuned for the final processor. Measurements of speed have to
  wait for the board's machine.
- Vendor guides and examples may still describe Scarthgap.
- The pinned commits have to be moved forward regularly, or the long support is worth
  nothing.

## Alternatives considered

### Yocto 5.0 (Scarthgap)

Older, widely used and well described by vendors. Not chosen because its support ends two
years earlier and it has `nlohmann-json` 3.11.3, which our CMake refuses. We would need our
own recipe, or a lower version on the host.

### Yocto 6.1 or the development branch

Newer versions of everything. Rejected because 6.1 is not an LTS release and its support
ends in April 2027.

### The ready-made SDK of the Yocto Project

Saves building one. Not chosen because it does not contain `nlohmann-json`, is a download of
1.35 GB, and would not be made from the layers that later build the image.

### Ubuntu's cross-compiler

One package, and enough for the trial above. Rejected for real use because its C library
and dependencies are not those of the device, so a passing build would say little about the
image.

### 32-bit ARM first

The BeagleBone Black is cheap and well supported. Not chosen because the application
processor is assumed to be 64-bit. The trial shows that the code also builds for 32 bits, so
it can follow.

## Deferred decisions

- How the layers are fetched and pinned: a tool such as kas, or a script of our own.
- Where CI gets the SDK from, and how it checks that it is the right one.
- The board, its machine and the vendor's layers.
- The project's own layer, recipe and image.
- Install rules in CMake, which the recipe will need.

## References

- [ADR 0007](0007-use-conan-for-explicit-host-dependencies.md) and the
  [v1 build design](../design/v1-build-and-dependencies.md#yocto-boundary)
- [Threat model](../security/threat-model.md), T-29 and T-30
- [Release notes for Yocto 6.0](https://docs.yoctoproject.org/6.0/migration-guides/release-notes-6.0.html)
- [Yocto system requirements](https://docs.yoctoproject.org/6.0/ref-manual/system-requirements.html)
- Support dates: [endoflife.date/yocto](https://endoflife.date/yocto)
