#!/usr/bin/env python3
"""Third-party dependencies: register check, SBOM and vulnerability scan.

Usage:
  tools/dependencies.py check        compare docs/security/dependencies.toml with what Conan
                                     resolves, with the actions the workflows use and with
                                     the Yocto layers in platform/yocto, and check that the
                                     published SDK was built from these layers
  tools/dependencies.py sbom FILE    write the CycloneDX SBOM of what ships in the device
  tools/dependencies.py licences DIR copy the licence texts of what ships into DIR
  tools/dependencies.py scan         look up known vulnerabilities in OSV (needs a network)

Exit status: 0 no problem, 1 problems found, 2 the command could not do its work.

The scan asks OSV by Git repository and tag, because OSV knows no Conan packages: it
answers "nothing found" for them, and for a tag that does not exist. So the scan first
checks that a library known to be vulnerable is found, and that every tag exists. Only
the public names and versions in the register are sent. No result is not proof that a
dependency has no vulnerability.
"""

import datetime
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
import urllib.error
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
REGISTER = ROOT / "docs" / "security" / "dependencies.toml"
WORKFLOWS = ROOT / ".github" / "workflows"
KAS_FILES = ROOT / "platform" / "yocto"
PROFILE = "conan/profiles/gcc-release"
OSV_URL = "https://api.osv.dev/v1/query"
CANARY = {
    "repository": "https://github.com/openssl/openssl",
    "tag": "openssl-3.0.0",
    "expect": "CVE-2022-0778",
}
REQUIRED = ("name", "source", "ships", "purpose", "licence", "maintained", "watched")


class CannotRun(Exception):
    """The command could not do its work, so it has no result."""


# --- Register ---------------------------------------------------------------------------


def conan_libraries(graph):
    """{name: (version, ships)} of the libraries in `conan graph info --format=json`.

    Tools that Conan uses to build a package (build context) are left out.
    """
    libraries = {}
    for node in graph["graph"]["nodes"].values():
        match = re.match(r"([^/]+)/([^#@]+)", node["ref"])
        if match and node["context"] == "host":
            libraries[match[1]] = (match[2], not node["test"])
    return libraries


def actions_in(workflow):
    """Names of the third-party actions a workflow file uses."""
    used = re.findall(r"^\s*(?:- )?uses:\s*([^@\s]+)@", workflow, re.M)
    return {"/".join(name.split("/")[:2]) for name in used if not name.startswith(".")}


def layers_in(kas_file):
    """{repository: (commit, tag)} in the `repos:` block of a kas file.

    Reads only the plain layout that our files use, to need no YAML library.
    """
    block = re.search(r"^repos:\n((?:[ #].*\n|\n)*)", kas_file, re.M)
    repositories = re.findall(r"^  ([\w-]+):\n((?: {4}.*\n|\n)*)", block[1] if block else "", re.M)
    layers = {}
    for name, body in repositories:
        fields = dict(re.findall(r"^    (commit|tag): *(\S+)", body, re.M))
        layers[name] = (fields.get("commit", ""), fields.get("tag", ""))
    return layers


def layer_problems(entries, layers):
    """Layers that are not fixed to a commit, or have another version in the register."""
    problems = []
    for name, (commit, tag) in layers.items():
        if not re.fullmatch(r"[0-9a-f]{40}", commit):
            problems.append(f"{name}: layer is not fixed to a commit")
        if name in entries:
            version = entries[name].get("version")
            if not version:
                problems.append(f"{name}: field 'version' is missing or empty")
            elif not (tag.endswith(f"-{version}") if tag else commit.startswith(version)):
                problems.append(f"{name}: registered {version}, the kas file has {tag or commit}")
    return problems


def settings_hash(kas_file):
    """SHA-256 of a kas file without comment lines and empty lines."""
    lines = [line for line in kas_file.splitlines() if not re.match(r"\s*(#|$)", line)]
    return hashlib.sha256("".join(f"{line}\n" for line in lines).encode()).hexdigest()


def sdk_problems(register, pin, kas_file):
    """The published SDK is not the one of these layers, or not the registered one."""
    problems = []
    settings = settings_hash(kas_file)
    if pin["settings_sha256"] != settings:
        problems.append(f"sdk.yml has changed since {pin['tag']} was built: publish a new SDK "
                        f"and update sdk-release.toml (settings_sha256 is now {settings})")
    versions = [e.get("version") for e in register["dependency"] if e.get("source") == "yocto-sdk"]
    if not versions:
        problems.append(f"{pin['tag']}: used (yocto-sdk) but not registered")
    problems += [f"registered SDK {version}, sdk-release.toml has {pin['tag']}"
                 for version in versions if pin["tag"] != f"sdk-{version}"]
    return problems


def register_problems(register, libraries, actions, layers=None):
    """Differences between the register and what the project really uses."""
    problems = []
    entries = {}
    layers = layers or {}
    for entry in register["dependency"]:
        name = entry.get("name", "(no name)")
        if name in entries:
            problems.append(f"{name}: registered twice")
        entries[name] = entry
        problems += [f"{name}: field '{field}' is missing or empty"
                     for field in REQUIRED if entry.get(field) in (None, "")]
        if entry.get("source") == "conan":
            for field in ("version", "repository", "tag"):
                if not entry.get(field):
                    problems.append(f"{name}: field '{field}' is missing or empty")
        if entry.get("tag") and entry.get("version", "") not in entry["tag"]:
            problems.append(f"{name}: tag {entry['tag']} is not version {entry['version']}")

    for source, used in (("conan", set(libraries)), ("github-action", actions),
                         ("yocto-layer", set(layers))):
        registered = {n for n, e in entries.items() if e.get("source") == source}
        problems += [f"{n}: used ({source}) but not registered" for n in sorted(used - registered)]
        problems += [f"{n}: registered ({source}) but not used" for n in sorted(registered - used)]

    problems += layer_problems(entries, layers)
    for name, (version, ships) in libraries.items():
        entry = entries.get(name)
        if entry is None:
            continue
        if entry.get("version") != version:
            problems.append(f"{name}: registered {entry.get('version')}, Conan uses {version}")
        if entry.get("ships") != ships:
            problems.append(f"{name}: ships = {entry.get('ships')} in the register, {ships} in Conan")
    return problems


# --- Vulnerability scan -----------------------------------------------------------------


def osv_post(query):
    request = urllib.request.Request(OSV_URL, json.dumps(query).encode(),
                                     {"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=60) as response:
        return json.load(response)


def osv_vulnerabilities(repository, tag, post=osv_post):
    """Every OSV entry for one tag of one Git repository."""
    query = {"version": tag, "package": {"name": repository, "ecosystem": "GIT"}}
    found = []
    while True:
        answer = post(query)
        found += answer.get("vulns", [])
        if not answer.get("next_page_token"):
            return found
        query = {**query, "page_token": answer["next_page_token"]}


def git_tag_exists(repository, tag):
    result = subprocess.run(
        ["git", "ls-remote", "--exit-code", "--tags", repository, f"refs/tags/{tag}"],
        capture_output=True, text=True, check=False, timeout=60,
        env={**os.environ, "GIT_TERMINAL_PROMPT": "0"})
    if result.returncode not in (0, 2):  # 2: the repository answered, without this tag
        raise CannotRun(f"git ls-remote {repository}: {result.stderr.strip()}")
    return result.returncode == 0


def scan_problems(register, vulnerabilities, tag_exists, today):
    """Vulnerabilities that nobody accepted, and reasons not to trust the scan."""
    problems = []
    known = vulnerabilities(CANARY["repository"], CANARY["tag"])
    if CANARY["expect"] not in {i for v in known for i in (v["id"], *v.get("aliases", []))}:
        problems.append(f"the scan itself does not work: {CANARY['expect']} was not found in "
                        f"{CANARY['repository']} {CANARY['tag']}")

    accepted = register.get("accepted", [])
    used = set()
    scanned = [e for e in register["dependency"] if e.get("tag")]
    if not scanned:
        problems.append("nothing to scan: no dependency has a tag")
    for entry in scanned:
        name, tag = entry["name"], entry["tag"]
        if not tag_exists(entry["repository"], tag):
            problems.append(f"{name}: tag {tag} does not exist in {entry['repository']}")
            continue
        for vulnerability in vulnerabilities(entry["repository"], tag):
            ids = {vulnerability["id"], *vulnerability.get("aliases", [])}
            matches = [i for i, a in enumerate(accepted)
                       if a["dependency"] == name and a["id"] in ids]
            used.update(matches)
            if not matches:
                summary = vulnerability.get("summary", "")
                problems.append(f"{name} {tag}: {', '.join(sorted(ids))} {summary}".rstrip())

    for index, entry in enumerate(accepted):
        label = f"accepted {entry['id']} for {entry['dependency']}"
        if not entry.get("reason"):
            problems.append(f"{label}: no reason given")
        if entry["review_by"] < today:
            problems.append(f"{label}: review was due on {entry['review_by']}")
        if index not in used:
            problems.append(f"{label}: no longer found, remove it")
    return problems


# --- Commands ---------------------------------------------------------------------------


def run_conan(*arguments):
    result = subprocess.run(["conan", *arguments], cwd=ROOT, capture_output=True, text=True,
                            check=False)
    if result.returncode != 0:
        raise CannotRun(f"conan {arguments[0]} failed:\n{result.stderr}")
    return result.stdout


def resolved_libraries():
    graph = run_conan("graph", "info", ".", f"-pr:h={PROFILE}", "--format=json")
    return conan_libraries(json.loads(graph))


def check(register):
    actions = set()
    for workflow in WORKFLOWS.glob("*.yml"):
        actions |= actions_in(workflow.read_text())
    layers = {}
    for kas_file in KAS_FILES.glob("*.yml"):
        layers |= layers_in(kas_file.read_text())
    if not layers:
        raise CannotRun(f"no Yocto layers found in {KAS_FILES}")
    pin = tomllib.loads((KAS_FILES / "sdk-release.toml").read_text())
    return (register_problems(register, resolved_libraries(), actions, layers)
            + sdk_problems(register, pin, (KAS_FILES / "sdk.yml").read_text()))


def deploy(folder):
    """Let conan/sbom_deployer.py write into folder.

    The empty user_presets setting keeps Conan from adding the temporary folder to
    CMakeUserPresets.json, which would break every CMake preset once it is deleted.
    """
    run_conan("install", ".", f"-pr:h={PROFILE}", "--build=missing",
              "--conf=tools.cmake.cmaketoolchain:user_presets=",
              f"--output-folder={folder}/build", "--deployer=conan/sbom_deployer.py",
              f"--deployer-folder={folder}")


def licence_problems(register, found):
    """Shipped libraries without a licence text; most licences ask for a copy."""
    return [f"{e['name']}: no licence text found" for e in register["dependency"]
            if e["ships"] and e["source"] == "conan" and e["name"] not in found]


def write_licences(register, target):
    with tempfile.TemporaryDirectory() as folder:
        deploy(folder)
        source = pathlib.Path(folder) / "licences"
        source.mkdir(exist_ok=True)
        shutil.copytree(source, target, dirs_exist_ok=True)
    found = {path.name for path in target.iterdir() if any(path.iterdir())}
    return licence_problems(register, found)


def write_sbom(register, target):
    """Write the SBOM and compare its components with the register."""
    version = subprocess.run(["git", "describe", "--tags", "--always", "--dirty"], cwd=ROOT,
                             capture_output=True, text=True, check=True).stdout.strip()
    with tempfile.TemporaryDirectory() as folder:
        deploy(folder)
        sbom = json.loads((pathlib.Path(folder) / "sbom.cdx.json").read_text())
    sbom["metadata"]["component"]["version"] = version
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(sbom, indent=2) + "\n")

    listed = {(c["name"], c["version"]) for c in sbom["components"]}
    ships = {(e["name"], e["version"]) for e in register["dependency"]
             if e["ships"] and e["source"] == "conan"}
    return [f"{n} {v}: in only one of SBOM and register" for n, v in sorted(listed ^ ships)]


def main():
    command = sys.argv[1:]
    try:
        register = tomllib.loads(REGISTER.read_text())
        if command == ["check"]:
            problems = check(register)
        elif command == ["scan"]:
            today = datetime.datetime.now(datetime.timezone.utc).date()
            problems = scan_problems(register, osv_vulnerabilities, git_tag_exists, today)
        elif len(command) == 2 and command[0] == "sbom":
            problems = write_sbom(register, pathlib.Path(command[1]))
        elif len(command) == 2 and command[0] == "licences":
            problems = write_licences(register, pathlib.Path(command[1]))
        else:
            print(__doc__, file=sys.stderr)
            return 2
    except (CannotRun, OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        print(f"error: {type(error).__name__}: {error}", file=sys.stderr)
        return 2
    for problem in problems:
        print(f"problem: {problem}")
    print(f"{command[0]}: {len(problems)} problem(s), "
          f"{len(register['dependency'])} dependencies registered")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
