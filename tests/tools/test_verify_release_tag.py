"""Tests of tools/verify-release-tag.sh, with keys and a repository made for each run.

Run: python3 -m unittest discover -s tests/tools
"""

import os
import pathlib
import subprocess
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parents[2] / "tools" / "verify-release-tag.sh"
SIGNERS = "docs/security/allowed_signers"


class VerifyReleaseTagTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = pathlib.Path(folder.name)
        self.repo = self.folder / "repo"
        self.repo.mkdir()
        # The machine's own Git settings must not influence the result.
        self.environment = {**os.environ, "GIT_CONFIG_GLOBAL": "/dev/null",
                            "GIT_CONFIG_SYSTEM": "/dev/null"}
        for name in ("maintainer", "other"):
            subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-C", "test",
                            "-f", self.folder / name], check=True)
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "test")
        self.git("config", "user.email", "test@example.org")
        self.git("config", "gpg.format", "ssh")
        self.allow("maintainer")
        self.commit("first")
        self.publish_main()

    def git(self, *arguments):
        subprocess.run(["git", *arguments], cwd=self.repo, env=self.environment, check=True,
                       capture_output=True)

    def allow(self, key):
        path = self.repo / SIGNERS
        path.parent.mkdir(parents=True, exist_ok=True)
        public = (self.folder / f"{key}.pub").read_text()
        path.write_text(f'# comment\nmaintainer namespaces="git" {public}')

    def commit(self, message):
        self.git("add", "--all")
        self.git("commit", "-q", "--allow-empty", "-m", message)

    def publish_main(self):
        self.git("update-ref", "refs/remotes/origin/main", "refs/heads/main")

    def sign(self, tag, key="maintainer"):
        self.git("-c", f"user.signingkey={self.folder / key}.pub", "tag", "-s", tag, "-m", tag)

    def verify(self, tag):
        result = subprocess.run([TOOL, tag], cwd=self.repo, env=self.environment,
                                capture_output=True, text=True, check=False)
        return result.returncode, result.stdout + result.stderr

    def assert_refused(self, tag, reason):
        status, output = self.verify(tag)
        self.assertEqual(status, 1, output)
        self.assertIn(reason, output)

    def test_tag_signed_by_the_maintainer_is_accepted(self):
        self.sign("v1.2.3")
        status, output = self.verify("v1.2.3")
        self.assertEqual(status, 0, output)

    def test_signed_sdk_tag_is_accepted(self):
        self.sign("sdk-6.0.5-1")
        status, output = self.verify("sdk-6.0.5-1")
        self.assertEqual(status, 0, output)

    def test_sdk_tag_signed_by_another_key_is_refused(self):
        self.sign("sdk-6.0.5-1", "other")
        self.assert_refused("sdk-6.0.5-1", "signature")

    def test_annotated_tag_without_signature_is_refused(self):
        self.git("tag", "-a", "v1.2.3", "-m", "v1.2.3")
        self.assert_refused("v1.2.3", "signature")

    def test_lightweight_tag_is_refused(self):
        self.git("tag", "v1.2.3")
        self.assert_refused("v1.2.3", "annotated")

    def test_tag_signed_by_another_key_is_refused(self):
        self.sign("v1.2.3", "other")
        self.assert_refused("v1.2.3", "signature")

    def test_commit_that_is_not_on_main_is_refused(self):
        self.commit("not merged")
        self.sign("v1.2.3")
        self.assert_refused("v1.2.3", "main")

    def test_key_added_only_in_the_tagged_commit_is_refused(self):
        self.allow("other")
        self.commit("let another key in")
        self.sign("v1.2.3", "other")
        self.assert_refused("v1.2.3", "signature")

    def test_signed_tag_under_another_name_is_refused(self):
        self.sign("v1.2.3")
        self.git("update-ref", "refs/tags/v9.9.9", "refs/tags/v1.2.3")
        self.assert_refused("v9.9.9", "name")

    def test_name_that_is_not_a_version_is_refused(self):
        self.assert_refused("latest", "version")
        self.assert_refused("--help", "version")
        for name in ("sdk-6.0.5", "sdk-6.0.5-", "sdk-latest", "v1.2.3-1", "xsdk-6.0.5-1"):
            self.assert_refused(name, "version")

    def test_tag_that_does_not_exist_is_refused(self):
        self.assert_refused("v1.2.3", "annotated")


if __name__ == "__main__":
    unittest.main()
