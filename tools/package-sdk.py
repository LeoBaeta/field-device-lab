#!/usr/bin/env python3
"""Put the files of an SDK release together, and check that no source code is missing.

Usage: tools/package-sdk.py [YOCTO_DIR] [OUTPUT_DIR]
                            (default: build/yocto build/sdk-release)

YOCTO_DIR is the KAS_WORK_DIR of a finished build with platform/yocto/sdk-sources.yml.
The build folder is only read. OUTPUT_DIR gets the installer, its package lists and SPDX
file, the licence texts, the source code with the layers, and SHA256SUMS.

Exit status: 0 complete, 1 something is missing, 2 the command could not do its work.

Why the check: Yocto's `archiver` class skips a source without a warning when BitBake
downloaded it as a shallow Git archive. This script takes such a source from the download
folder. The SPDX file names the downloads of most recipes, and each one has to be there; the
others are covered by the rules below. This is a technical check, not legal advice.
"""

import fnmatch
import hashlib
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from dependencies import layers_in  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
KAS_FILE = ROOT / "platform" / "yocto" / "sdk.yml"

# Recipes that are built from the source of another recipe.
SHARED = {
    "gcc-runtime": "gcc-source-*",
    "libgcc": "gcc-source-*",
    "gcc-cross-canadian-*": "gcc-source-*",
    "nativesdk-gcc-runtime": "gcc-source-*",
    "nativesdk-libgcc": "gcc-source-*",
    "glibc-locale": "glibc-[0-9]*",
    "nativesdk-glibc-locale": "nativesdk-glibc-[0-9]*",
    "nativesdk-llvm": "llvm-project-source-*",
}
# Recipes whose packages contain only files that the recipe itself writes, or no files.
NO_SOURCE = ("packagegroup-*", "nativesdk-packagegroup-*", "meta-environment-*",
             "*-sdk-provides-dummy")
# Recipes whose source is single files, stored in the layer.
SINGLE_FILES = ("nativesdk-makedevs", "nativesdk-qemu-helper")

ARCHIVE = re.compile(r"\.(tar(\.\w+)?|tgz|tbz2?|txz|zip)$")
GITHUB_FILE_LIMIT = 2 * 1024**3


class CannotRun(Exception):
    """The command could not do its work, so it has no result."""


def run(*command, **options):
    return subprocess.run([str(part) for part in command], check=True, **options)


def sha256(path):
    with open(path, "rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


# --- What is in the SDK -----------------------------------------------------------------


def recipes_of(packages, pkgdata):
    """({recipe: name of its source folder}, [packages without a known recipe])."""
    recipes, unknown = {}, []
    for package in sorted(packages):
        files = list(pkgdata.glob(f"*/runtime-reverse/{package}"))
        if not files:
            unknown.append(package)
        for file in files:
            fields = dict(re.findall(r"^(PN|PE|PV|PR): (\S+)", file.read_text(), re.M))
            epoch = f"{fields['PE']}_" if "PE" in fields else ""
            recipes[fields["PN"]] = f"{fields['PN']}-{epoch}{fields['PV']}-{fields['PR']}"
    return recipes, unknown


def downloads_in(spdx):
    """{recipe: [(URL, SHA-256 or None)]} of the source downloads in an SPDX 3 file."""
    downloads = {}
    for item in spdx["@graph"]:
        url = item.get("software_downloadLocation")
        recipe = re.search(r"/spdxdocs/(.+)-[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}/",
                           item.get("spdxId", ""))
        if url and recipe:
            hashes = [entry["hashValue"] for entry in item.get("verifiedUsing", [])
                      if entry.get("algorithm") == "sha256"]
            downloads.setdefault(recipe[1], []).append((url, hashes[0] if hashes else None))
    return downloads


# --- Sources ----------------------------------------------------------------------------


def archives_in(folder):
    return [path for path in folder.iterdir()
            if ARCHIVE.search(path.name) and not path.name.endswith("-recipe.tar.xz")
            ] if folder.is_dir() else []


def add_shallow_source(url, folder, downloads):
    """Make the archive of a Git source that was downloaded as a shallow archive."""
    commit = url.rsplit("@", 1)[1]
    for shallow in downloads.glob(f"gitshallow_*_{commit[:7]}-*.tar.gz"):
        with tempfile.TemporaryDirectory() as work:
            run("tar", "--extract", "--no-same-owner", "--file", shallow, "--directory", work)
            repository = pathlib.Path(work) / ".git"
            if subprocess.run(["git", "--git-dir", repository, "cat-file", "-e", commit],
                              capture_output=True).returncode:
                continue
            archive_commit(repository, commit, folder.name, folder / f"{folder.name}.tar.xz")
            print(f"added from the download folder: {folder.name} ({commit})")
            return True
    return False


def archive_commit(repository, commit, name, target):
    """`git archive` of a commit, packed with xz. The same commit gives the same file."""
    with open(target, "wb") as output:
        make = subprocess.Popen(["git", "--git-dir", repository, "archive", f"--prefix={name}/",
                                 commit], stdout=subprocess.PIPE)
        run("xz", "--threads=4", stdin=make.stdout, stdout=output)
        make.stdout.close()
        if make.wait():
            raise CannotRun(f"git archive failed for {name}")


def source_problems(recipe, folder_name, listed, sources, downloads):
    """What is missing for one recipe. `sources` is the copy, so archives can be added."""
    if any(fnmatch.fnmatchcase(recipe, pattern) for pattern in NO_SOURCE):
        return []
    for pattern, shared in SHARED.items():
        if fnmatch.fnmatchcase(recipe, pattern):
            found = any(archives_in(folder) for folder in sources.glob(f"*/{shared}"))
            return [] if found else [f"{recipe}: no archive in the shared source {shared}"]

    folders = list(sources.glob(f"*/{folder_name}"))
    if not folders:
        return [f"{recipe}: no folder {folder_name} in the saved sources"]
    folder = folders[0]
    if recipe in SINGLE_FILES:
        return [] if any(folder.iterdir()) else [f"{recipe}: the source folder is empty"]
    if not listed:
        return [] if archives_in(folder) else [f"{recipe}: no source archive"]

    problems = []
    saved = {sha256(path) for path in folder.iterdir()}
    problems += [f"{recipe}: {url} is missing or has another SHA-256"
                 for url, digest in listed if digest and digest not in saved]
    # The archive of a Git source has no published hash. Count what no hash explains.
    hashes = {digest for _, digest in listed}
    from_git = [path for path in archives_in(folder) if sha256(path) not in hashes]
    git_urls = [url for url, digest in listed if not digest]
    if len(from_git) < len(git_urls):
        if not (len(git_urls) == 1 and add_shallow_source(git_urls[0], folder, downloads)):
            problems.append(f"{recipe}: {len(from_git)} archives for " + ", ".join(git_urls))
    return problems


def patch_problems(sources):
    """Patches that a `series` file names and that are not there."""
    return [f"{series.parent.name}: patch {line.split()[0]} is missing"
            for series in sorted(sources.glob("*/*/series*"))
            for line in series.read_text().splitlines()
            if line.strip() and not (series.parent / line.split()[0]).exists()]


def drop_incomplete(sources, needed):
    """Leave out recipes that are not in the SDK and have patches but no source."""
    for series in sorted(sources.glob("*/*/series")):
        if series.parent.name not in needed and not archives_in(series.parent):
            print(f"left out, not in the SDK: {series.parent.name}")
            shutil.rmtree(series.parent)


def add_layers(layers, yocto, target):
    """Pack each layer at the commit of the kas file. Returns the problems."""
    problems = []
    target.mkdir()
    for name, (commit, _) in layers.items():
        def git(*arguments, folder=yocto / name):
            return subprocess.run(["git", "-C", folder, *arguments], capture_output=True,
                                  text=True, check=True).stdout.strip()
        if git("rev-parse", "HEAD") != commit:
            problems.append(f"layer {name}: not at the commit in the kas file")
        elif git("status", "--porcelain"):
            problems.append(f"layer {name}: has local changes")
        else:
            archive_commit(yocto / name / ".git", commit, name, target / f"{name}.tar.xz")
    return problems


# --- Release files ----------------------------------------------------------------------


def pack(folder, target, *options):
    """No user, time or file order, so that the same files give the same archive."""
    run("tar", "--create", "--file", target, "--sort=name", "--owner=0", "--group=0",
        "--numeric-owner", "--mode=go+rX,go-w", "--mtime=@0", *options,
        "--directory", folder.parent, folder.name)


def package(yocto, output, kas_file, work):
    tmp = yocto / "build" / "tmp"
    deploy = tmp / "deploy"
    installers = list((deploy / "sdk").glob("*.sh"))
    if len(installers) != 1:
        raise CannotRun(f"expected one installer in {deploy / 'sdk'}, found {len(installers)}")
    if output.exists():
        raise CannotRun(f"{output} already exists")
    if not (deploy / "sources").is_dir():
        raise CannotRun("no saved sources: build with platform/yocto/sdk-sources.yml")
    installer = installers[0]
    stem = installer.name.removesuffix(".sh")
    beside = [installer.with_name(stem + end)
              for end in (".host.manifest", ".target.manifest", ".spdx.json")]

    packages = {line.split()[0] for manifest in beside[:2]
                for line in manifest.read_text().splitlines() if line.strip()}
    recipes, unknown = recipes_of(packages, tmp / "pkgdata")
    downloads = downloads_in(json.loads(beside[2].read_text()))
    problems = [f"{name}: package of an unknown recipe" for name in unknown]

    sources = work / f"{stem}-sources"
    shutil.copytree(deploy / "sources", sources)
    drop_incomplete(sources, set(recipes.values()))
    for recipe, folder_name in recipes.items():
        problems += source_problems(recipe, folder_name, downloads.get(recipe, []), sources,
                                    yocto / "build" / "downloads")
        texts = (deploy / "licenses").glob(f"*/{recipe}/*")
        if not any(path.is_file() and path.name != "recipeinfo" for path in texts):
            problems.append(f"{recipe}: no licence text")
    problems += patch_problems(sources)
    layers = layers_in(kas_file.read_text())
    if not layers:
        raise CannotRun(f"no layers in {kas_file}")
    problems += add_layers(layers, yocto, sources / "layers")
    if problems:
        return problems, len(packages), len(recipes)
    for file in kas_file.parent.glob("*.yml"):
        shutil.copy(file, sources / "layers")

    release = work / "release"
    release.mkdir()
    for file in (installer, *beside):
        shutil.copy(file, release)
    licences = work / f"{stem}-licences"
    shutil.copytree(deploy / "licenses", licences)
    pack(licences, release / f"{licences.name}.tar.xz", "--xz")
    pack(sources, release / f"{sources.name}.tar")
    for file in release.iterdir():
        if file.stat().st_size >= GITHUB_FILE_LIMIT:
            raise CannotRun(f"{file.name} is too large for a GitHub release (2 GiB)")
    sums = [f"{sha256(file)}  {file.name}\n" for file in sorted(release.iterdir())]
    (release / "SHA256SUMS").write_text("".join(sums))
    shutil.move(release, output)
    return [], len(packages), len(recipes)


def main(arguments, kas_file=KAS_FILE):
    if len(arguments) > 2 or any(argument.startswith("-") for argument in arguments):
        print(__doc__, file=sys.stderr)
        return 2
    yocto = pathlib.Path(arguments[0] if arguments else ROOT / "build" / "yocto").resolve()
    output = pathlib.Path(arguments[1] if len(arguments) > 1
                          else ROOT / "build" / "sdk-release").resolve()
    try:
        output.parent.mkdir(parents=True, exist_ok=True)
        # Next to the output: the sources are too large for a /tmp in memory.
        with tempfile.TemporaryDirectory(dir=output.parent, prefix=".package-sdk-") as work:
            problems, packages, recipes = package(yocto, output, kas_file, pathlib.Path(work))
    except (CannotRun, OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    for problem in problems:
        print(f"MISSING {problem}", file=sys.stderr)
    print(f"{packages} packages from {recipes} recipes: {len(problems)} problem(s)")
    if problems:
        print("nothing written", file=sys.stderr)
        return 1
    print((output / "SHA256SUMS").read_text(), end="")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
