"""Tests of tools/check-hardening.py. No compiler and no checksec are needed.

Run: python3 -m unittest discover -s tests/tools
"""

import importlib.util
import pathlib
import unittest

TOOL = pathlib.Path(__file__).resolve().parents[2] / "tools" / "check-hardening.py"
spec = importlib.util.spec_from_file_location("check_hardening", TOOL)
hardening = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hardening)

GOOD = {"relro": "full", "canary": "yes", "nx": "yes", "pie": "yes", "rpath": "no",
        "runpath": "no", "fortify_source": "yes", "symbols": "yes"}


class BinaryTest(unittest.TestCase):
    def problems(self, **changes):
        return hardening.binary_problems({**GOOD, **changes})

    def test_protected_binary_has_no_problems(self):
        self.assertEqual(self.problems(), [])

    def test_each_missing_protection_is_reported(self):
        bad = {"relro": "partial", "canary": "no", "nx": "no", "pie": "no", "rpath": "yes",
               "runpath": "yes"}
        for name, value in bad.items():
            with self.subTest(name):
                found = self.problems(**{name: value})
                self.assertEqual(len(found), 1)
                self.assertIn(name, found[0])

    def test_value_missing_from_the_report_is_a_problem(self):
        report = {k: v for k, v in GOOD.items() if k != "canary"}
        self.assertEqual(len(hardening.binary_problems(report)), 1)

    def test_fortify_is_judged_by_the_compile_commands_only(self):
        self.assertEqual(self.problems(fortify_source="no"), [])


class CompileCommandTest(unittest.TestCase):
    def problems(self, remove=None, add="", optimised=True, machine="x86_64"):
        flags = [f for f in hardening.expected_flags(optimised, machine) if f != remove]
        entry = {"file": "/p/src/a.cpp", "command": f"g++ {' '.join(flags)} {add} -c a.cpp"}
        return hardening.command_problems([entry], optimised, machine)

    def test_all_flags_present(self):
        self.assertEqual(self.problems(), [])

    def test_each_missing_flag_is_reported_with_its_file(self):
        for flag in hardening.expected_flags(True, "x86_64"):
            with self.subTest(flag):
                found = self.problems(remove=flag)
                self.assertEqual(len(found), 1)
                self.assertIn(flag, found[0])
                self.assertIn("a.cpp", found[0])

    def test_flag_that_switches_a_protection_off_is_reported(self):
        for flag in ("-fno-stack-protector", "-U_GLIBCXX_ASSERTIONS", "-fcf-protection=none"):
            with self.subTest(flag):
                self.assertIn(flag, "".join(self.problems(add=flag)))

    def test_fortify_is_not_expected_without_optimisation(self):
        self.assertNotIn("FORTIFY", " ".join(hardening.expected_flags(False, "x86_64")))

    def test_later_fortify_option_wins_and_is_reported(self):
        for flag in ("-U_FORTIFY_SOURCE", "-D_FORTIFY_SOURCE=1"):
            with self.subTest(flag):
                self.assertIn(flag, "".join(self.problems(add=flag)))

    def test_branch_protection_flag_depends_on_the_processor(self):
        self.assertIn("-mbranch-protection=standard", hardening.expected_flags(True, "aarch64"))
        self.assertNotIn("-fcf-protection=full", hardening.expected_flags(True, "aarch64"))

    def test_processor_is_the_one_the_compiler_builds_for(self):
        self.assertEqual(hardening.machine_of("aarch64-poky-linux\n"), "aarch64")
        self.assertEqual(hardening.machine_of("x86_64-linux-gnu\n"), "x86_64")

    def test_cross_compiler_keeps_its_sysroot(self):
        command = "/sdk/aarch64-poky-linux-g++ -O2 --sysroot=/sdk/target -c a.cpp"
        self.assertEqual(hardening.compiler_of(command),
                         ["/sdk/aarch64-poky-linux-g++", "--sysroot=/sdk/target"])
        self.assertEqual(hardening.compiler_of("/usr/bin/c++ -O3 -c a.cpp"), ["/usr/bin/c++"])

    def test_nothing_compiled_is_a_problem(self):
        self.assertEqual(len(hardening.command_problems([], True, "x86_64")), 1)


if __name__ == "__main__":
    unittest.main()
