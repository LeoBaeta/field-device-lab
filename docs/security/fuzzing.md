# Fuzzing

Version 0.1, 2026-12-23. How the code that reads bytes from outside is tested with inputs that
nobody thought of, and what came out. Part of the answer to T-04 of the
[threat model](threat-model.md) and of CR 3.5 in the
[requirements list](62443-4-2-mapping.md).

A fuzzer runs a program many thousands of times a second with changed inputs. It keeps the
inputs that reach new code and continues from them.

## 1. What is fuzzed

| Code | Target | What counts as a failure |
|---|---|---|
| `decode()`, the messages of the internal link ([ADR 0009](../adr/0009-encode-measurement-frames-in-a-small-binary-format.md)) | [`frame_decoder_target.cpp`](../../tests/fuzz/frame_decoder_target.cpp) | a report of AddressSanitizer or UndefinedBehaviorSanitizer; an exception; a message accepted above the maximum size; encoding the decoded frame does not give the same bytes |

The target also passes each decoded frame to `validate()`. The last rule finds wrong results
that damage no memory.

## 2. How to run it

```bash
sudo apt install afl++ libclang-rt-17-dev
conan install . --build=missing -pr:h conan/profiles/clang-debug
tools/fuzz.sh 60        # minutes
```

The results go to `out/`. A crash is repeated with `frame-decoder-replay FILE`, which needs
no fuzzer. The same targets build with Clang's libFuzzer: preset `clang-fuzz`.

Fuzzing does not run in CI yet. CI does replay the starting inputs and all
[saved crashes](../../tests/fuzz/crashes) in every build.

## 3. Does the fuzzing work?

"Nothing found" is worth something only if a bug would have been found. So
[`weak_decoder.cpp`](../../tests/fuzz/weak_decoder.cpp) is **broken on purpose**: it copies an
identifier into a buffer of 128 bytes and trusts the length in the message, which can be 255.
Every run has to find this bug first, or it stops with an error. The weak decoder is built
only for fuzzing and is part of no library, program or release.

This check was needed from the start. Ubuntu's crash reporter holds a crashed program for
more than a second, so AFL++ counted the first crashes as timeouts and reported none. The
script now lets the sanitizers end the program in a way AFL++ recognises.

What finds the deliberate bug (2026-12-18; CodeQL 2026-12-22):

| Tool | Finds it |
|---|---|
| Warnings of GCC 13 and Clang 18 | no |
| clang-tidy 18, with the project's checks | no |
| cppcheck, with the project's settings | no |
| CodeQL 2.27.7, GitHub's default setup | no, although it scanned the file |
| AFL++ or libFuzzer with AddressSanitizer | yes, within seconds |

The static tools are still useful for other mistakes, but they do not prove that a length is
checked. That is why rule C-09 of the [coding standard](coding-standard.md) is also a point
for review and tests.

## 4. Results

| Date | Code | Time | Inputs | Result |
|---|---|---|---|---|
| 2026-12-18 | `decode()`, message version 1 | 1 hour on 4 cores | 330 million | nothing found |
| 2026-12-22 | the same | 8 hours on 4 cores | 2.0 billion | nothing found |

The inputs of the first run reach every line of `decode()` except the answer to an empty message,
which a unit test covers. The second run reached no more code than the first (410 edges in
both), and its last new input came after less than 3 hours. More time with this target is
unlikely to find more, until the decoder or the format changes.

The weak decoder's bug is staged and is not counted as a result.

## 5. When something is found

1. Save the input in [`tests/fuzz/crashes/`](../../tests/fuzz/crashes) with a name that says
   what is wrong, and see `frame-decoder.replays-saved-inputs` fail. Add a unit test for the
   rule that was broken.
2. Fix the bug. The saved input stays, so the bug cannot come back unnoticed.
3. If a published release has the bug, follow [vulnerability handling](vulnerability-handling.md)
   first: nothing about it is public until the advisory is.

## 6. Limits

- No finding is not proof that there is no bug.
- The decoder keeps no state, so one message at a time is enough. Code that remembers earlier
  messages needs another kind of target.
- The fuzzed build is for x86-64 and is not the optimised one that ships.

## 7. Review

This document changes when a parser is added, when the format changes, and after each long
run.

| Version | Date | Change |
|---|---|---|
| 0 | 2026-12-18 | First version: the frame decoder. |
| 0.1 | 2026-12-23 | Result of the 8-hour run. CodeQL does not find the deliberate bug either. |
