# Compiler hardening

Version 0, 2026-12-13. The compiler and linker options that make a bug harder to exploit.
They answer part of T-04 and T-18 of the [threat model](threat-model.md). They remove no
bug: the [secure coding standard](coding-standard.md), static analysis and sanitizers do
that work.

## 1. Options

The project asks for each option in
[`cmake/ProjectOptions.cmake`](../../cmake/ProjectOptions.cmake), because compiler defaults
differ: Ubuntu's GCC switches on most of them, its Clang few, and another toolchain perhaps
none.

| Option | Protects against | Checked by |
|---|---|---|
| `-fPIE`, `-pie` | Knowing addresses in advance: the program is loaded at a random one | `checksec` |
| `-Wl,-z,relro -Wl,-z,now` | Overwriting the table of library function addresses: it becomes read-only (full RELRO) | `checksec` |
| `-Wl,-z,noexecstack` | Running data on the stack as code | `checksec` |
| no rpath or runpath | Loading a library from an unexpected folder | `checksec` |
| `-fstack-protector-strong` | Overwriting a return address: a value in front of it (canary) is checked before the function returns | `checksec`, build commands |
| `-fstack-clash-protection` | Jumping over the guard page below the stack with a large allocation | build commands |
| `-D_FORTIFY_SOURCE=3` | Overflows in C library calls such as `memcpy`, when the compiler can work out the size. Optimised builds only | build commands |
| `-D_GLIBCXX_ASSERTIONS` | Using a container or `std::span` outside its limits | build commands, unit test |
| `-ftrivial-auto-var-init=zero` | Using or leaking old stack content through an uninitialised variable | build commands |
| `-fcf-protection=full` (x86-64), `-mbranch-protection=standard` (ARM64) | Redirecting jumps and returns, where the processor and operating system support it | build commands |

Zeroed variables do not make rule C-04 of the coding standard optional: zero can still be
the wrong value.

## 2. A detected error stops the program

Most of these checks end the program at once. The alternative is to continue with damaged
memory, which can produce a false measurement or run an attacker's code. The price is
availability: a malformed message that triggers a check can stop a service.

On the device this is acceptable only together with measures that are still planned: a
watchdog and a restart, a health contact that drops when the software stops (T-05), and
parsers in a process separate from the essential functions (T-18).

## 3. How it is enforced

[`tools/check-hardening.py`](../../tools/check-hardening.py) runs in CI on an optimised GCC
build and a Clang Debug build. It reads the finished `grid-monitor` with `checksec`, and the
build commands of every file. Each run first builds an unprotected program and fails if
`checksec`'s report of it would pass. A unit test uses a wrong index and expects the program
to stop.

## 4. Limits

- The libraries from Conan that are compiled separately (today only GoogleTest, which does
  not ship) and the C and C++ runtimes are built with their own options.
- With Clang 18 and the C library of Ubuntu 24.04, `_FORTIFY_SOURCE` does not cover the
  `printf` family; with GCC it does.
- `_GLIBCXX_ASSERTIONS` works only with GNU's C++ library, which both compilers use here.
- Sanitizer builds are not hardened: they find the same mistakes in their own way.
- The check knows the machine it runs on, so a cross-compiled build needs it extended.
- The embedded Linux image and the measurement node's firmware need their own list when they
  exist.

## 5. Review of this document

Review it when a compiler, the C library or the target processor changes, and at least once
a year.

| Version | Date | Change |
|---|---|---|
| 0 | 2026-12-13 | First version: options, how they are checked, and the choice to stop on an error. |
