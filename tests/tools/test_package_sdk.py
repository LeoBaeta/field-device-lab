"""Tests of tools/package-sdk.py with a small made-up Yocto build. No BitBake and no network.

Run: python3 -m unittest discover -s tests/tools
"""

import contextlib
import hashlib
import importlib.util
import io
import json
import pathlib
import subprocess
import tarfile
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parents[2] / "tools" / "package-sdk.py"
spec = importlib.util.spec_from_file_location("package_sdk", TOOL)
sdk = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sdk)

STEM = "poky-toolchain-6.0.5"
UUID = "70dfc9a9-e0bb-5afd-85b0-3b12c9a0a8e8"


def git(folder, *arguments):
    done = subprocess.run(
        ["git", "-C", str(folder), "-c", "user.name=Test", "-c", "user.email=test@example.org",
         "-c", "commit.gpgsign=false", *arguments], check=True, capture_output=True, text=True)
    return done.stdout.strip()


def write(path, content=""):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content)
    return path


class PackageSdk(unittest.TestCase):
    """An SDK of four recipes: a tarball, a Git source, GCC's shared source and a package group."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = pathlib.Path(folder.name)
        self.tmp = self.work / "yocto" / "build" / "tmp"
        self.output = self.work / "out"
        self.sources = self.tmp / "deploy" / "sources"
        self.downloads = []

        deploy = self.tmp / "deploy" / "sdk"
        write(deploy / f"{STEM}.sh", "installer")
        write(deploy / f"{STEM}.testdata.json", "paths of this computer")
        write(deploy / f"{STEM}.target.manifest", "libgcc1 armv8a 15.3\n")
        write(deploy / f"{STEM}.host.manifest",
              "tarlib-dev x86_64 1.0\ngitlib x86_64 2.0\npackagegroup-sdk x86_64 1.0\n")
        self.recipe("tarlib", "1.0", "tarlib-dev")
        self.recipe("gitlib", "2.0", "gitlib")
        self.recipe("libgcc", "15.3", "libgcc1")
        self.recipe("packagegroup-sdk", "1.0", "packagegroup-sdk")

        self.tarball = write(self.folder("tarlib-1.0") / "tarlib-1.0.tar.gz", "tarlib source")
        self.download("tarlib", "https://example.org/tarlib-1.0.tar.gz", self.tarball)
        self.git_archive = write(self.folder("gitlib-2.0") / "gitlib-2.0-r0.tar.xz", "git source")
        write(self.folder("gitlib-2.0") / "fix.patch", "patch")
        write(self.folder("gitlib-2.0") / "series", "fix.patch -p1\n")
        write(self.folder("gitlib-2.0") / "gitlib-2.0-r0-recipe.tar.xz", "recipe")
        self.gcc = write(self.folder("gcc-source-15.3-15.3") / "gcc-15.3.tar.xz", "gcc source")

        self.upstream = self.work / "upstream"
        write(self.upstream / "main.c", "int main;\n")
        git(self.work, "init", "-q", str(self.upstream))
        git(self.upstream, "add", ".")
        git(self.upstream, "commit", "-qm", "upstream")
        self.commit = git(self.upstream, "rev-parse", "HEAD")
        self.download("gitlib", f"git+https://example.org/gitlib.git@{self.commit}")

        layer = self.work / "yocto" / "core"
        write(layer / "recipe.bb", "recipe")
        git(self.work, "init", "-q", str(layer))
        git(layer, "add", ".")
        git(layer, "commit", "-qm", "layer")
        self.layer = layer
        self.kas = write(self.work / "sdk.yml", "repos:\n  core:\n    commit: "
                         f"{git(layer, 'rev-parse', 'HEAD')}\n")

    def folder(self, name):
        return self.sources / "x86_64" / f"{name}-r0"

    def recipe(self, name, version, package):
        write(self.tmp / "pkgdata" / "machine" / "runtime-reverse" / package,
              f"PN: {name}\nPV: {version}\nPR: r0\n")
        licences = self.tmp / "deploy" / "licenses" / "x86_64" / name
        write(licences / "COPYING", f"licence of {name}")
        write(licences / "recipeinfo", "LICENSE: MIT")  # BitBake always writes this one

    def download(self, recipe, url, file=None):
        entry = {"spdxId": f"http://spdx.org/spdxdocs/{recipe}-{UUID}/abc/source/1",
                 "software_downloadLocation": url, "name": url.rsplit("/", 1)[1]}
        if file:
            digest = hashlib.sha256(file.read_bytes()).hexdigest()
            entry["verifiedUsing"] = [{"algorithm": "sha256", "hashValue": digest}]
        self.downloads.append(entry)

    def shallow_download(self):
        """What BitBake keeps when it gets a Git source as a shallow archive."""
        folder = self.work / "yocto" / "build" / "downloads"
        folder.mkdir(parents=True)
        name = f"gitshallow_example.org.gitlib.git_{self.commit[:7]}-1_main.tar.gz"
        subprocess.run(["tar", "-czf", folder / name, "-C", self.upstream, ".git"], check=True)

    def run_tool(self):
        write(self.tmp / "deploy" / "sdk" / f"{STEM}.spdx.json",
              json.dumps({"@graph": self.downloads}))
        messages = io.StringIO()
        with contextlib.redirect_stderr(messages), contextlib.redirect_stdout(messages):
            status = sdk.main([str(self.work / "yocto"), str(self.output)], self.kas)
        return status, messages.getvalue()

    def assert_fails(self, *words):
        status, messages = self.run_tool()
        self.assertEqual(status, 1, messages)
        for word in words:
            self.assertIn(word, messages)
        self.assertFalse(self.output.exists())

    def names_in(self, archive):
        with tarfile.open(self.output / archive) as tar:
            return tar.getnames()

    # --- Complete ---

    def test_packs_everything_with_checksums(self):
        status, messages = self.run_tool()
        self.assertEqual(status, 0, messages)
        self.assertEqual(
            sorted(path.name for path in self.output.iterdir()),
            ["SHA256SUMS", f"{STEM}-licences.tar.xz", f"{STEM}-sources.tar",
             f"{STEM}.host.manifest", f"{STEM}.sh", f"{STEM}.spdx.json",
             f"{STEM}.target.manifest"])
        subprocess.run(["sha256sum", "--check", "--quiet", "SHA256SUMS"],
                       cwd=self.output, check=True)
        names = "\n".join(self.names_in(f"{STEM}-sources.tar"))
        for wanted in ("tarlib-1.0.tar.gz", "fix.patch", "gcc-15.3.tar.xz", "layers/core.tar.xz",
                       "layers/sdk.yml"):
            self.assertIn(wanted, names)
        self.assertIn("COPYING", "\n".join(self.names_in(f"{STEM}-licences.tar.xz")))

    def test_same_input_gives_the_same_files(self):
        self.run_tool()
        first = (self.output / "SHA256SUMS").read_text()
        self.output = self.work / "again"
        self.run_tool()
        self.assertEqual(first, (self.output / "SHA256SUMS").read_text())

    # --- The case that archiver skips without a warning ---

    def test_adds_a_git_source_from_its_shallow_archive(self):
        self.git_archive.unlink()
        self.shallow_download()
        status, messages = self.run_tool()
        self.assertEqual(status, 0, messages)
        self.assertIn("gitlib", messages)
        with tarfile.open(self.output / f"{STEM}-sources.tar") as tar:
            name = next(n for n in tar.getnames() if n.endswith("gitlib-2.0-r0.tar.xz"))
            with tarfile.open(fileobj=tar.extractfile(name)) as inner:
                self.assertIn("gitlib-2.0-r0/main.c", inner.getnames())
        self.assertFalse(self.git_archive.exists(), "the build folder must not change")

    def test_shallow_archive_of_another_commit_is_not_used(self):
        self.git_archive.unlink()
        self.shallow_download()
        self.downloads[-1]["software_downloadLocation"] = (
            "git+https://example.org/gitlib.git@" + self.commit[:7] + "0" * 33)
        self.assert_fails("gitlib")

    # --- Something is missing ---

    def test_missing_git_source(self):
        self.git_archive.unlink()
        self.assert_fails("gitlib", "https://example.org/gitlib.git")

    def test_missing_second_source_of_a_recipe(self):
        self.download("tarlib", "https://example.org/tests.tar.gz", self.gcc)
        self.assert_fails("tarlib", "tests.tar.gz")

    def test_changed_source(self):
        self.tarball.write_text("something else")
        self.assert_fails("tarlib-1.0.tar.gz")

    def test_missing_folder(self):
        self.tarball.unlink()
        self.tarball.parent.rmdir()
        self.assert_fails("tarlib")

    def test_missing_shared_source(self):
        self.gcc.unlink()
        self.assert_fails("libgcc", "gcc-source")

    def test_missing_patch(self):
        (self.folder("gitlib-2.0") / "fix.patch").unlink()
        self.assert_fails("fix.patch")

    def test_recipe_without_a_listed_download_needs_an_archive(self):
        self.downloads = [d for d in self.downloads if "tarlib" not in d["spdxId"]]
        self.assertEqual(self.run_tool()[0], 0)
        self.output = self.work / "again"
        self.tarball.unlink()
        self.assert_fails("tarlib")

    def test_package_of_an_unknown_recipe(self):
        write(self.tmp / "deploy" / "sdk" / f"{STEM}.host.manifest", "surprise x86_64 1.0\n")
        self.assert_fails("surprise")

    def test_missing_licence(self):
        (self.tmp / "deploy" / "licenses" / "x86_64" / "tarlib" / "COPYING").unlink()
        self.assert_fails("tarlib", "licence")

    def test_layer_at_another_commit(self):
        write(self.layer / "recipe.bb", "changed")
        git(self.layer, "commit", "-qam", "another")
        self.assert_fails("core")

    def test_layer_with_local_changes(self):
        write(self.layer / "recipe.bb", "changed")
        self.assert_fails("core")

    # --- Cannot run ---

    def test_does_not_overwrite(self):
        self.output.mkdir()
        self.assertEqual(self.run_tool()[0], 2)

    def test_no_installer(self):
        (self.tmp / "deploy" / "sdk" / f"{STEM}.sh").unlink()
        self.assertEqual(self.run_tool()[0], 2)


if __name__ == "__main__":
    unittest.main()
