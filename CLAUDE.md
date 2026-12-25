# Instructions for AI coding assistants

Field Device Lab is an educational C++20 simulation of a fictional three-phase
distribution-feeder monitoring device. All data is synthetic. Start with `README.md`,
then `docs/` (product concept, roadmap, ADRs, design notes, specs).

## Build and test

Dependencies come from Conan; CMake presets drive configure, build and test.

```bash
conan install . --build=missing -pr:h conan/profiles/gcc-debug   # once per profile
cmake --preset gcc-debug
cmake --build --preset gcc-debug
ctest --preset gcc-debug
```

Before calling a change done, also run the strict presets CI runs:

- `gcc-release`, `gcc-asan`, `clang-debug`, `clang-tsan` (warnings are errors; the
  Clang presets need `-pr:h conan/profiles/clang-debug`, Release needs
  `conan/profiles/gcc-release`);
- `gcc-tsan` under `setarch "$(uname -m)" -R ctest --preset gcc-tsan` (see README);
- the static-analysis gate: `cmake --preset clang-debug` then
  `tools/static-analysis.sh build/clang/Debug` and
  `tools/test-coding-rules.py build/clang/Debug`;
- the hardening check: `tools/check-hardening.py build/Release`, and the same for
  `build/clang/Debug`;
- `arm64-release`, if the Yocto SDK is installed (`platform/yocto/README.md`). CI does not
  run it yet.

Show the commands and their output; "should work" is not done.

## Layout

| Path | What |
|---|---|
| `include/field_device/`, `src/` | the `field_device_core` library: domain types, validation, voltage-sag detector, built-in scenario, binary frame codec |
| `app/` | the `grid-monitor` executable: a thin CLI over the core, JSON Lines output |
| `tests/unit/` | GoogleTest unit tests |
| `tests/coding-rules/` | files with one deliberate mistake each; they prove the coding rules are enforced |
| `tests/fuzz/` | fuzz target of the frame decoder, saved crashes, and a decoder that is broken on purpose to test the fuzzing |
| `tests/integration/` | process tests: golden output, environment independence, imported-symbol scan |
| `cmake/`, `CMakePresets.json`, `conan/profiles/` | build options, presets, Conan host profiles |
| `platform/yocto/` | the pinned Yocto layers and settings of the target SDK, for kas |
| `docs/adr/` | architecture decision records |
| `.clang-tidy`, `tests/.clang-tidy`, `cppcheck-suppressions.txt`, `tools/` | static-analysis configuration and gate |

## Workflow

- One short-lived branch per task (`feat/`, `fix/`, `docs/`, `chore/`, `ci/`,
  `build/`). `main` only accepts pull requests with green CI; enable the local hook
  once per clone: `git config core.hooksPath .githooks`.
- Tests first: a failing test before the code, or before the fix for a bug.
- Atomic commits with conventional messages (`feat:`, `fix:`, `refactor:`, `test:`,
  `docs:`, `build:`, `ci:`, `chore:`). Pull requests are rebase-merged, so each
  commit must build and pass on its own.
- Never push, merge, tag or release; the maintainer does.
- Discuss and record design decisions (an ADR in `docs/adr/`, from
  `docs/adr/template.md`) before implementing them. Its security review is always
  filled in; only the maintainer accepts an ADR.

## Hard rules

- Follow the [secure coding standard](docs/security/coding-standard.md). Check the rules
  marked "review" yourself, and name any deviation in the pull request.
- Never weaken, skip or delete a test, or edit a golden file
  (`tests/integration/*.jsonl`), to make a check pass. A golden-file change must be
  explained in the commit message.
- `grid-monitor` stays deterministic: no clocks, random sources, file, network or
  environment access in its code path. The imported-symbol test enforces this; don't
  remove entries from its deny list to get around it.
- No new dependencies without asking first; register each one in
  `docs/security/dependencies.toml` in the same change (`tools/dependencies.py check`).
  CMake never downloads dependencies or calls Conan.
- No secrets, private keys or certificates in the repository, not even for tests (a test
  makes its own key when it runs). The only public keys are those in
  `docs/security/allowed_signers`; only the maintainer changes that file.
- Disabling a clang-tidy check or adding a cppcheck suppression needs a reason in the
  same file; suppress single findings inline with the check name, never a bare
  `NOLINT`.
- Don't claim protection suitability, standards conformance or production readiness
  in code, docs or messages.
- Keep this file and the repository free of references to anything outside the
  project.
