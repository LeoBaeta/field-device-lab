"""Tests of tools/dependencies.py. No network and no Conan: both are replaced.

Run: python3 -m unittest discover -s tests/tools
"""

import copy
import datetime
import pathlib
import sys
import unittest
import unittest.mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools"))
import dependencies as deps  # noqa: E402

TODAY = datetime.date(2026, 12, 13)

REGISTER = {
    "dependency": [
        {"name": "jsonlib", "source": "conan", "version": "3.12.0", "ships": True,
         "purpose": "output", "licence": "MIT", "maintained": "yes, checked 2026-12-13",
         "watched": "scan", "repository": "https://example.org/jsonlib", "tag": "v3.12.0"},
        {"name": "testlib", "source": "conan", "version": "1.17.0", "ships": False,
         "purpose": "tests", "licence": "BSD-3-Clause", "maintained": "yes, checked 2026-12-13",
         "watched": "scan", "repository": "https://example.org/testlib", "tag": "v1.17.0"},
        {"name": "actions/checkout", "source": "github-action", "ships": False,
         "purpose": "CI", "licence": "MIT", "maintained": "yes, checked 2026-12-13",
         "watched": "Dependabot"},
    ],
    "accepted": [],
}
CONAN = {"jsonlib": ("3.12.0", True), "testlib": ("1.17.0", False)}
ACTIONS = {"actions/checkout"}
COMMIT = "0123456789abcdef0123456789abcdef01234567"
KAS = f"""
repos:
  # a comment
  core:
    url: https://example.org/core.git
    tag: yocto-6.0.5
    commit: {COMMIT}
    layers:
      meta:
  extra:
    url: https://example.org/extra
    branch: wrynose
    commit: {COMMIT}

local_conf_header:
  disk: |
    INHERIT += "rm_work"
"""


def changed(index, **fields):
    register = copy.deepcopy(REGISTER)
    register["dependency"][index].update(fields)
    return register


class RegisterTest(unittest.TestCase):
    def problems(self, register=REGISTER, conan=CONAN, actions=ACTIONS):
        return "\n".join(deps.register_problems(register, conan, actions))

    def test_matching_register_has_no_problems(self):
        self.assertEqual(self.problems(), "")

    def test_layers_are_read_from_the_kas_file(self):
        self.assertEqual(deps.layers_in(KAS),
                         {"core": (COMMIT, "yocto-6.0.5"), "extra": (COMMIT, "")})

    def layer_problems(self, layers, **fields):
        register = copy.deepcopy(REGISTER)
        register["dependency"].append({**REGISTER["dependency"][2], "name": "core",
                                       "source": "yocto-layer", "version": "6.0.5", **fields})
        return "\n".join(deps.register_problems(register, CONAN, ACTIONS, layers))

    def test_registered_layer_has_no_problems(self):
        self.assertEqual(self.layer_problems({"core": (COMMIT, "yocto-6.0.5")}), "")
        self.assertEqual(self.layer_problems({"core": (COMMIT, "")}, version=COMMIT[:12]), "")

    def test_layer_problems_are_reported(self):
        pinned = {"core": (COMMIT, "yocto-6.0.5")}
        self.assertIn("extra: used", self.layer_problems({**pinned, "extra": (COMMIT, "")}))
        self.assertIn("core: registered (yocto-layer) but not used", self.layer_problems({}))
        self.assertIn("6.0.4", self.layer_problems(pinned, version="6.0.4"))
        self.assertIn("version", self.layer_problems(pinned, version=""))

    def test_layer_without_a_full_commit_is_reported(self):
        for commit in ("", "wrynose", COMMIT[:12]):
            self.assertIn("not fixed to a commit",
                          self.layer_problems({"core": (commit, "yocto-6.0.5")}))

    def test_unregistered_library_is_reported(self):
        self.assertIn("newlib", self.problems(conan={**CONAN, "newlib": ("1.0", True)}))

    def test_library_no_longer_used_is_reported(self):
        self.assertIn("testlib", self.problems(conan={"jsonlib": ("3.12.0", True)}))

    def test_other_version_is_reported(self):
        self.assertIn("3.13.0", self.problems(conan={**CONAN, "jsonlib": ("3.13.0", True)}))

    def test_test_library_that_starts_to_ship_is_reported(self):
        self.assertIn("ships", self.problems(conan={**CONAN, "testlib": ("1.17.0", True)}))

    def test_unregistered_action_is_reported(self):
        self.assertIn("other/action", self.problems(actions=ACTIONS | {"other/action"}))

    def test_missing_field_is_reported(self):
        self.assertIn("licence", self.problems(changed(0, licence="")))

    def test_library_without_tag_is_reported(self):
        register = copy.deepcopy(REGISTER)
        del register["dependency"][0]["tag"]
        self.assertIn("tag", self.problems(register))

    def test_tag_of_another_version_is_reported(self):
        self.assertIn("v3.11.0", self.problems(changed(0, tag="v3.11.0")))

    def test_duplicate_entry_is_reported(self):
        register = copy.deepcopy(REGISTER)
        register["dependency"].append(register["dependency"][0])
        self.assertIn("twice", self.problems(register))


class SdkReleaseTest(unittest.TestCase):
    """The SDK in CI has to be the one built from the layers in sdk.yml."""

    def problems(self, kas=KAS, version="6.0.5-1", **fields):
        pin = {"tag": "sdk-6.0.5-1", "settings_sha256": deps.settings_hash(KAS), **fields}
        register = copy.deepcopy(REGISTER)
        register["dependency"].append({**REGISTER["dependency"][2], "name": "sdk",
                                       "source": "yocto-sdk", "version": version})
        return "\n".join(deps.sdk_problems(register, pin, kas))

    def test_sdk_of_these_settings_has_no_problems(self):
        self.assertEqual(self.problems(), "")

    def test_changed_layer_needs_a_new_sdk(self):
        self.assertIn("new SDK", self.problems(KAS.replace(COMMIT, COMMIT[::-1])))

    def test_changed_setting_needs_a_new_sdk(self):
        self.assertIn("new SDK", self.problems(KAS.replace("rm_work", "other")))

    def test_comments_and_empty_lines_do_not_matter(self):
        self.assertEqual(self.problems(KAS.replace("# a comment", "# another\n\n    # one")), "")

    def test_other_version_in_the_register_is_reported(self):
        self.assertIn("6.0.5-2", self.problems(version="6.0.5-2"))

    def test_sdk_that_is_not_registered_is_reported(self):
        pin = {"tag": "sdk-6.0.5-1", "settings_sha256": deps.settings_hash(KAS)}
        self.assertIn("not registered", "\n".join(deps.sdk_problems(REGISTER, pin, KAS)))


class ScanTest(unittest.TestCase):
    def scan(self, register=REGISTER, found=None, canary=True, tag_exists=lambda *_: True):
        answers = {deps.CANARY["repository"]: [{"id": deps.CANARY["expect"]}] if canary else []}
        answers.update(found or {})
        return "\n".join(deps.scan_problems(
            register, lambda repository, tag: answers.get(repository, []), tag_exists, TODAY))

    def accepted(self, **fields):
        entry = {"dependency": "jsonlib", "id": "CVE-1", "reason": "not reachable",
                 "review_by": datetime.date(2027, 1, 1), **fields}
        return {**REGISTER, "accepted": [entry]}

    HOLE = {"https://example.org/jsonlib": [{"id": "GHSA-x", "aliases": ["CVE-1"]}]}

    def test_no_findings(self):
        self.assertEqual(self.scan(), "")

    def test_finding_is_reported(self):
        self.assertIn("GHSA-x", self.scan(found=self.HOLE))

    def test_finding_in_test_library_is_reported(self):
        self.assertIn("CVE-9", self.scan(found={"https://example.org/testlib": [{"id": "CVE-9"}]}))

    def test_silent_database_is_reported(self):
        self.assertIn("scan itself", self.scan(canary=False))

    def test_tag_that_does_not_exist_is_reported(self):
        self.assertIn("v3.12.0", self.scan(tag_exists=lambda _, tag: tag != "v3.12.0"))

    def test_accepted_finding_passes_by_alias(self):
        self.assertEqual(self.scan(self.accepted(), self.HOLE), "")

    def test_accepted_finding_past_its_review_date_is_reported(self):
        late = self.accepted(review_by=datetime.date(2026, 12, 12))
        self.assertIn("review", self.scan(late, self.HOLE))

    def test_accepted_finding_without_reason_is_reported(self):
        self.assertIn("reason", self.scan(self.accepted(reason=""), self.HOLE))

    def test_acceptance_covers_only_its_dependency(self):
        hole = {"https://example.org/testlib": [{"id": "CVE-1"}]}
        self.assertIn("testlib", self.scan(self.accepted(), hole))

    def test_acceptance_that_is_no_longer_needed_is_reported(self):
        self.assertIn("no longer", self.scan(self.accepted()))

    def test_nothing_to_scan_is_reported(self):
        self.assertIn("nothing", self.scan({"dependency": [], "accepted": []}))


class LicenceTest(unittest.TestCase):
    def test_every_shipped_library_has_a_licence_text(self):
        self.assertEqual(deps.licence_problems(REGISTER, {"jsonlib"}), [])

    def test_shipped_library_without_licence_text_is_reported(self):
        self.assertIn("jsonlib", "".join(deps.licence_problems(REGISTER, set())))


class DeployTest(unittest.TestCase):
    def test_user_presets_are_left_alone(self):
        # Conan would add the temporary folder to CMakeUserPresets.json; once the folder is
        # deleted, every CMake preset command fails.
        with unittest.mock.patch.object(deps, "run_conan") as run_conan:
            deps.deploy("/tmp/example")
        self.assertIn("--conf=tools.cmake.cmaketoolchain:user_presets=",
                      run_conan.call_args.args)


class ReadingTest(unittest.TestCase):
    def test_conan_graph(self):
        def node(ref, context="host", test=False):
            return {"ref": ref, "context": context, "test": test}
        graph = {"graph": {"nodes": {
            "0": node("None"), "1": node("jsonlib/3.12.0#abc"),
            "2": node("testlib/1.17.0#def", test=True), "3": node("cmake/4.4.0#1", "build", True)}}}
        self.assertEqual(deps.conan_libraries(graph), CONAN)

    def test_actions_in_a_workflow(self):
        text = ("      - uses: actions/checkout@0123 # v1\n"
                "        uses: github/codeql-action/init@4567\n"
                "      - uses: ./local\n      # uses: not/this@1\n")
        self.assertEqual(deps.actions_in(text), {"actions/checkout", "github/codeql-action"})

    def test_all_pages_of_an_answer_are_read(self):
        pages = [{"vulns": [{"id": "A"}], "next_page_token": "t"}, {"vulns": [{"id": "B"}]}]
        asked = []

        def post(query):
            asked.append(query)
            return pages[len(asked) - 1]
        found = deps.osv_vulnerabilities("https://example.org/x", "v1", post)
        self.assertEqual([v["id"] for v in found], ["A", "B"])
        self.assertEqual(asked[1]["page_token"], "t")


if __name__ == "__main__":
    unittest.main()
