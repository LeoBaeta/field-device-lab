# ADR 0011: Give CI the target SDK through a GitHub release

Status: proposed

Date: 2026-12-25

## Context

The preset `arm64-release` cross-compiles the software with the project's Yocto SDK
(ADR 0010). CI does not run it, so a change can break the ARM64 build without anybody
noticing. ADR 0010 left open where CI gets the SDK and how it checks that it is the right one.

What limits the choice:

- **The build is large.** On a laptop with 8 threads, limited to 4 tasks at a time, it took
  about 9 hours and 50 GB. A standard GitHub runner has 4 processors and 14 GB of disk, and
  stops a job after 6 hours.
- **The installer is small:** 262 MB, or 2 GB installed, in half a minute.
- **It changes only when the layers do.** Yocto has published five 6.0.x versions so far; the
  project decides which ones to take.
- **The repository is public.** Anyone can open a pull request, and CI then runs its code.
- **The SDK contains programs under the GPL and LGPL,** such as GCC, GDB, QEMU and glibc.
  Whoever publishes it must also offer the matching source code.

## Decision

1. **Where:** each SDK is a GitHub release of this repository, with its own tag
   `sdk-<Yocto version>-<number>`, for example `sdk-6.0.5-1`. It is never marked as the
   latest release, and it is not a release of the device software. A published one is never
   changed; a correction gets the next number.
2. **Who builds it:** the maintainer, from the layers fixed in `platform/yocto/sdk.yml`, and
   from source: without the public build cache of the Yocto Project (see "Alternatives
   considered"). The maintainer signs the tag, as for every release.
3. **What it contains:**
   - the installer, its package lists and its SPDX file;
   - the licence texts;
   - the complete source code of everything in the installer: the original archives, the
     patches, and the layers with their recipes;
   - `SHA256SUMS`.
4. **How CI checks it:** a file in `platform/yocto/` names the release and the SHA-256 of the
   installer. CI compares the hash **before** it runs the installer, also when the file comes
   from a cache. Changing the SDK is therefore a reviewed change in this repository.
5. **SDK and layers stay together:** the same file records a hash of the `sdk.yml` that the
   SDK was built from, taken without its comments. `tools/dependencies.py check` fails if the
   two differ.
6. **The CI job** runs on every pull request with the read-only token: install the SDK, then
   configure, build, test under QEMU and check the hardening with `arm64-release`.

The source code comes from Yocto's `archiver` class. The first release needs a check that
nothing is missing. The SPDX file is not enough for that: its list of sources leaves out
GCC, because all GCC recipes share one source recipe.

## Security review

- **Threats:** T-29. The SDK contains the compiler, so a manipulated one could put code into
  every ARM64 program without a trace in the source. The hash in the repository stops a file
  that was exchanged later. It does not show that the maintainer's computer was clean when
  the SDK was built.
- **Interfaces and boundaries:** none of the device. CI gets one more download.
- **Requirements:** not affected.
- **Privileges and secrets:** CI needs no new permission or secret. Only the maintainer can
  publish. The tag rules protect only `v*` tags today and have to cover `sdk-*` too.
- **When it fails:** a wrong hash or a missing release stops the job. CI never falls back to
  another compiler.
- **Still open:** no build provenance, because GitHub did not build the file. Nobody has
  checked that a second build gives the same SDK. Until one of the two exists, this SDK is
  good enough to test in CI, and a release of device software must not depend on it without a
  new review.
- **Documents updated:** none yet. The change that adds the CI job updates T-29 and section 7
  of the threat model, the dependency register and `docs/releasing.md`. Interface inventory
  and requirements list: not affected.

Reviewed by: Claude (AI assistant), which also drafted this record, 2026-12-25.
Independent of the author: no.

## Consequences

### Benefits

- Every pull request is built for ARM64 with the compiler and libraries of the device.
- The job adds a download and half a minute of installation, not hours.
- Anyone can cross-compile the project without building an SDK first.
- An old commit can still be built with its own SDK.

### Costs and constraints

- Moving the layers takes a long build and an upload by the maintainer before the pull
  request can pass.
- The source code is larger than the installer: about 1 GB, estimated from the downloaded
  archives. GitHub allows files up to 2 GiB and does not limit the size of a release.
- As long as an installer is offered, its source code has to be offered too. Remove them
  only together.
- The project has to answer for the licences of about 320 packages, most of them not its own
  work.
- This record is a technical reading of the licences, not legal advice.

## Alternatives considered

| | Fits a standard runner | Compiler and libraries of the device | We publish GPL programs | Main risk |
|---|---|---|---|---|
| **SDK as a release** | yes | yes | yes | trust in the maintainer's computer |
| Container image | yes | yes | yes, plus a Linux system | the same, plus an image to maintain |
| Build in CI | not shown | yes | only if the SDK is offered for download | unsigned files from the public cache |
| CI cache or run artifact only | yes | yes | only if it can be downloaded | disappears; somebody has to rebuild it |
| Own computer as runner | not needed | yes | no | foreign code on that computer |
| Ubuntu's cross-compiler | yes | **no** | no | a green check that says little |

### A container image with the SDK

CI would start with everything installed, and developers would get the same environment.
GitHub's registry is free for public images today. Not chosen because an installed SDK is
about 2 GB instead of 262 MB, the image adds a Linux distribution with its own licences and
security updates, and the installer has to be built and trusted first anyway. It can be added
later, made from the released installer.

### Build the SDK in CI

The best answer in the long run: GitHub would prove what the SDK was built from, and nobody
would have to trust the maintainer's computer. Without help it does not fit in 6 hours and
14 GB of disk. The Yocto Project offers a public cache of finished build results. A trial on
2026-12-25 asked it for this exact SDK: it had 2,634 of the 3,366 results needed (78%).
Asking alone took more than 20 minutes on a home connection.

Not chosen now for two reasons. Nobody has tried whether the remaining 22%, and the disk
space, fit on a runner; the Linux kernel, 3 h 40 min on the laptop, may be among them. And
BitBake does not check signatures of cached results by default, and the Yocto setting for
this cache downloads them over plain HTTP, so it would move the trust instead of removing it.

### Keep the SDK only in the CI cache or as a run artifact

Nothing to publish as a release. Rejected as the only place: GitHub deletes caches that
nobody used for 7 days, and artifacts expire too. The cache may still save the job a
download, with the hash checked after it.

### The maintainer's computer as a CI runner

Fast, with no upload. Rejected because GitHub advises against own runners for public
repositories: a pull request could run code on that computer and leave something behind.
Checks would also wait whenever the computer is off.

### Ubuntu's cross-compiler

A small package and no SDK at all. Rejected in ADR 0010 for real use, because its C library
and dependencies are not those of the device. It could find plain compile errors, but its
green check would look like more than it is.

### The ready-made SDK of the Yocto Project

Somebody else builds, hosts and answers for it. It does not contain `nlohmann-json` (ADR
0010), so CI would have to add the library from another source, and it would not come from our
layers.

## Deferred decisions

- Building the SDK in CI, with provenance. First step: a trial on a runner that measures time
  and disk space with the public cache.
- A comparison of two independent builds.
- The SDK for the final board, whose vendor may add files that must not be published.
- Where BitBake's cache lives once the project builds complete images.

## References

- [ADR 0010](0010-build-target-software-with-yocto-wrynose.md),
  [releases](../releasing.md), [Yocto layers and SDK](../../platform/yocto/README.md)
- [Threat model](../security/threat-model.md), T-29
- GitHub: [releases and their limits](https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases),
  [immutable releases](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases),
  [runners](https://docs.github.com/en/actions/reference/runners/github-hosted-runners),
  [limits of a job](https://docs.github.com/en/actions/reference/limits),
  [caches](https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching),
  [container registry](https://docs.github.com/en/packages/working-with-a-github-packages-registry/working-with-the-container-registry),
  [secure use](https://docs.github.com/en/actions/reference/security/secure-use)
- Yocto: [working with licences](https://docs.yoctoproject.org/dev-manual/licenses.html),
  [shared state mirrors](https://docs.yoctoproject.org/dev/dev-manual/sstate-mirrors-setup.html)
- GNU: [GPL version 2, section 3](https://www.gnu.org/licenses/old-licenses/gpl-2.0.en.html),
  [GPL version 3, section 6](https://www.gnu.org/licenses/gpl-3.0.txt),
  [questions and answers](https://www.gnu.org/licenses/gpl-faq.html)
