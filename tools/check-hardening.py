#!/usr/bin/env python3
"""Check that a build has the protections of docs/security/compiler-hardening.md.

Usage: tools/check-hardening.py [build-dir]     (default: build/Release)

Two checks, because neither sees everything:
  - checksec reads the finished grid-monitor. One protected file is enough for it to report
    a stack canary, some options leave no trace it knows, and its fortify_source depends
    on which library functions the program happens to call.
  - the compile commands show that every file was built with every option.

Each run first builds a program without protections and makes sure that checksec's report
of it is refused, so a check that stopped working cannot pass.

Exit status: 0 protected, 1 something is missing, 2 the check could not do its work.
"""

import json
import pathlib
import re
import shlex
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
PROGRAM = "grid-monitor"

# What checksec must report.
EXPECTED = {
    "relro": "full",
    "canary": "yes",
    "nx": "yes",
    "pie": "yes",
    "rpath": "no",
    "runpath": "no",
}
SWITCHED_OFF = re.compile(
    r"-fno-stack-protector|-fno-stack-clash-protection|-fcf-protection=(?!full)\S+"
    r"|-mbranch-protection=none|-ftrivial-auto-var-init=(?!zero)\S+|-fno-pi[ce]"
    r"|-U_GLIBCXX_ASSERTIONS", re.I)
WEAK_FLAGS = ("-O2", "-U_FORTIFY_SOURCE", "-fno-stack-protector", "-fno-pie", "-no-pie",
              "-Wl,-z,norelro", "-Wl,-z,lazy", "-Wl,-z,execstack",
              "-Wl,--enable-new-dtags", "-Wl,-rpath,/nowhere")


class CannotCheck(Exception):
    """The check could not do its work, so it has no result."""


def expected_flags(optimised, machine):
    flags = ["-fstack-protector-strong", "-fstack-clash-protection",
             "-ftrivial-auto-var-init=zero", "-D_GLIBCXX_ASSERTIONS"]
    if optimised:
        flags.append("-D_FORTIFY_SOURCE=3")
    if machine in ("x86_64", "AMD64"):
        flags.append("-fcf-protection=full")
    elif machine in ("aarch64", "arm64"):
        flags.append("-mbranch-protection=standard")
    return flags


def compiler_of(command):
    """The compiler in a compile command, with its sysroot if it is a cross compiler."""
    words = shlex.split(command)
    return words[:1] + [word for word in words[1:] if word.startswith("--sysroot=")]


def machine_of(target):
    """The processor in what `-dumpmachine` prints, for example aarch64-poky-linux."""
    return target.strip().split("-")[0]


def binary_problems(report):
    """Protections that a checksec report does not confirm."""
    return [f"{name}: expected {wanted}, found {report.get(name, 'nothing')}"
            for name, wanted in EXPECTED.items()
            if report.get(name) != wanted]


def command_problems(entries, optimised, machine):
    """Files built without an option, or with one that switches a protection off."""
    if not entries:
        return ["no compile commands: nothing was checked"]
    problems = []
    for entry in entries:
        words = shlex.split(entry["command"])
        problems += [f"{entry['file']}: built without {flag}"
                     for flag in expected_flags(optimised, machine) if flag not in words]
        problems += [f"{entry['file']}: built with {word}"
                     for word in words if SWITCHED_OFF.fullmatch(word)]
        # -U before -D is how the project asks for it, so here the last one counts.
        fortify = [word for word in words if re.match(r"-[DU]_FORTIFY_SOURCE", word)]
        if optimised and fortify and fortify[-1] != "-D_FORTIFY_SOURCE=3":
            problems.append(f"{entry['file']}: {fortify[-1]} comes last")
    return problems


def checksec(program):
    result = subprocess.run(["checksec", "--format=json", f"--file={program}"],
                            capture_output=True, text=True, check=False)
    try:
        (report,) = json.loads(result.stdout).values()
    except (ValueError, AttributeError) as error:
        raise CannotCheck(f"no report from checksec: {result.stdout}{result.stderr}") from error
    return report


def missed_in_weak_program(compiler):
    """Protections that are not reported missing in a program built without them."""
    with tempfile.TemporaryDirectory() as folder:
        source = pathlib.Path(folder) / "weak.cpp"
        program = pathlib.Path(folder) / "weak"
        source.write_text("#include <cstdio>\n#include <cstring>\n"
                          "int main(int, char** argv) {\n"
                          "    char text[64];\n    std::strcpy(text, argv[0]);\n"
                          "    std::puts(text);\n}\n")
        subprocess.run([*compiler, *WEAK_FLAGS, source, "-o", program], check=True,
                       capture_output=True)
        report = checksec(program)
    found = {problem.split(":")[0] for problem in binary_problems(report)}
    # The weak program has a runpath; an rpath is the older form of the same thing.
    return set(EXPECTED) - found - {"rpath"}


def cache_value(build_dir, name):
    match = re.search(rf"^{name}:\w+=(.*)$", (build_dir / "CMakeCache.txt").read_text(), re.M)
    return match[1] if match else ""


def main():
    if len(sys.argv) > 2 or sys.argv[1:2] in (["-h"], ["--help"]):
        print(__doc__, file=sys.stderr)
        return 2
    build_dir = (ROOT / (sys.argv[1] if len(sys.argv) == 2 else "build/Release")).resolve()
    try:
        entries = json.loads((build_dir / "compile_commands.json").read_text())
        optimised = cache_value(build_dir, "CMAKE_BUILD_TYPE") != "Debug"
        compiler = compiler_of(entries[0]["command"]) if entries else ["c++"]
        # Not this computer's processor: a cross build is for another one.
        machine = machine_of(subprocess.run([*compiler, "-dumpmachine"], check=True,
                                            capture_output=True, text=True).stdout)
        missed = missed_in_weak_program(compiler)
        if missed:
            raise CannotCheck("an unprotected program passed for: " + ", ".join(sorted(missed)))
        problems = [f"{PROGRAM}: {p}"
                    for p in binary_problems(checksec(build_dir / PROGRAM))]
        problems += command_problems(entries, optimised, machine)
    except (CannotCheck, OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        print(f"error: {type(error).__name__}: {error}", file=sys.stderr)
        return 2
    for problem in problems:
        print(f"problem: {problem}")
    print(f"{build_dir.name}: {len(problems)} problem(s), {len(entries)} files"
          + ("" if optimised else "; _FORTIFY_SOURCE not expected in a Debug build"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
