#!/usr/bin/env python3
"""Prove that the tools still catch what the coding standard says they catch.

Each tests/coding-rules/*.cpp.txt holds one deliberate mistake and names the tool and the
check that must report it. A tool update or a configuration change that loses a check
fails here. clean.cpp.txt has no mistake and must pass every tool.

Usage: tools/test-coding-rules.py [build-dir]
  build-dir  a configured preset's folder with warnings as errors (default:
             build/clang/Debug). The compiler and its flags come from there, so the
             project's real flags are tested.

The files end in .txt so that no other tool mistakes them for project code.
"""

import json
import pathlib
import re
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = pathlib.Path(__file__).resolve().parent.parent
RULES = ROOT / "tests" / "coding-rules"
STANDARD = ROOT / "docs" / "security" / "coding-standard.md"
TOOLS = ("compiler", "clang-tidy", "cppcheck")


def project_compile_command(build_dir):
    """The compiler and flags of src/validation.cpp, without its input and output."""
    entries = json.loads((build_dir / "compile_commands.json").read_text())
    entry = next(e for e in entries if e["file"].endswith("/src/validation.cpp"))
    words = shlex.split(entry["command"])
    kept = []
    skip = False
    for word in words:
        if skip:
            skip = False
        elif word in ("-o", "-c"):
            skip = True
        else:
            kept.append(word)
    return kept


def run(tool, path, compile_command):
    """Return (accepted, output) of one tool on one file."""
    compiler, *flags = compile_command
    if tool == "compiler":
        command = [compiler, *flags, "-fsyntax-only", "-x", "c++", str(path)]
    elif tool == "clang-tidy":
        flags = [f for f in flags if f != "-Werror"]
        config = f"--config-file={ROOT / '.clang-tidy'}"
        command = ["clang-tidy", "--quiet", config, str(path), "--", *flags, "-x", "c++"]
    else:
        command = ["cppcheck", "--language=c++", "--std=c++20", "--quiet",
                   "--enable=warning,style,performance,portability",
                   f"--suppressions-list={ROOT / 'cppcheck-suppressions.txt'}",
                   "--error-exitcode=1", "--template=gcc", str(path)]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    return result.returncode == 0, result.stdout + result.stderr


def reports(output, check):
    """True if the output names the check, as in [check], [-Werror,-Wx] or [a,b]."""
    names = {n for group in re.findall(r"\[([^\]\s]+)\]", output) for n in group.split(",")}
    return check in names


def examine(path, compile_command):
    """Return the problem with one file, or None."""
    header = dict(re.findall(r"^// (rule|expect): (.+)$", path.read_text(), re.M))
    if header["expect"] == "none":
        for tool in TOOLS:
            accepted, output = run(tool, path, compile_command)
            if not accepted:
                return f"{tool} rejects the clean file:\n{output}"
        return None
    tool, check = header["expect"].split()
    if tool not in TOOLS:
        return f"unknown tool {tool}"
    accepted, output = run(tool, path, compile_command)
    if accepted:
        return f"{tool} accepts it; expected {check}"
    if not reports(output, check):
        return f"{tool} fails without naming {check}:\n{output}"
    if f"| {header['rule']} |" not in STANDARD.read_text():
        return f"rule {header['rule']} is not in {STANDARD.relative_to(ROOT)}"
    return None


def main():
    build_dir = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/clang/Debug")
    if not (build_dir / "compile_commands.json").is_file():
        print(f"error: {build_dir} is not configured", file=sys.stderr)
        return 2
    compile_command = project_compile_command(build_dir)
    files = sorted(RULES.glob("*.cpp.txt"))
    if not files:
        print(f"error: no files in {RULES}", file=sys.stderr)
        return 2
    with ThreadPoolExecutor() as pool:
        problems = list(pool.map(lambda f: examine(f, compile_command), files))
    for path, problem in zip(files, problems):
        print(f"{'FAIL' if problem else 'ok  '} {path.name}")
        if problem:
            print(f"     {problem}")
    failed = sum(p is not None for p in problems)
    print(f"coding rules: {len(files) - failed} of {len(files)} files as expected")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
