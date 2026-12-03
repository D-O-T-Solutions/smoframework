"""Scope validation and failure propagation; fixtures do not test SMO behavior."""

import argparse
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("run_ctest", ROOT / "scripts" / "run-ctest.py")
RUNNER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RUNNER)
MANIFEST = json.loads(RUNNER.MANIFEST.read_text(encoding="utf-8"))


def entry(name, labels):
    return {"name": name, "properties": [{"name": "LABELS", "value": labels}]}


def inventory(profile="platform", upstream=True):
    tests = [entry(name, ["smo", "extra-label"]) for name in MANIFEST["profiles"][profile]["required_smo"]]
    if upstream:
        tests.append(entry("dependency-check", ["upstream"]))
    return {"tests": tests}


class InventoryTests(unittest.TestCase):
    def validate(self, data, profile="platform"):
        return RUNNER.validate_inventory(data, MANIFEST["profiles"][profile], MANIFEST["retired_names"])

    def test_manifest_has_required_runtime_and_platform_inventory(self):
        self.assertEqual(len(MANIFEST["profiles"]["runtime"]["required_smo"]), 42)
        self.assertEqual(len(MANIFEST["profiles"]["platform"]["required_smo"]), 2)

    def test_additional_scoped_test_and_extra_labels_are_allowed(self):
        data = inventory()
        data["tests"].append(entry("new-project-check", ["smo", "unit"]))
        self.assertIn("new-project-check", self.validate(data)["smo"])

    def test_empty_inventory_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "zero SMO"):
            self.validate({"tests": []})

    def test_missing_inventory_array_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "tests array"):
            self.validate({})

    def test_unlabeled_unknown_and_both_scopes_are_rejected(self):
        for labels in ([], ["vendor"], ["smo", "upstream"]):
            with self.subTest(labels=labels):
                data = inventory()
                data["tests"].append(entry("bad-scope", labels))
                with self.assertRaisesRegex(ValueError, "exactly one scope label"):
                    self.validate(data)

    def test_missing_required_name_is_rejected(self):
        data = inventory()
        data["tests"].pop(0)
        with self.assertRaisesRegex(ValueError, "missing required SMO.*platform_clipboard"):
            self.validate(data)

    def test_required_project_test_mislabeled_as_upstream_is_rejected(self):
        data = inventory()
        data["tests"][0] = entry("platform_clipboard", ["upstream"])
        with self.assertRaisesRegex(ValueError, "missing required SMO.*platform_clipboard"):
            self.validate(data)

    def test_each_retired_name_is_rejected_even_when_scoped(self):
        for name in MANIFEST["retired_names"]:
            with self.subTest(name=name):
                data = inventory()
                data["tests"].append(entry(name, ["smo"]))
                with self.assertRaisesRegex(ValueError, "retired placeholder"):
                    self.validate(data)

    def test_duplicate_names_are_rejected(self):
        data = inventory()
        data["tests"].append(data["tests"][0])
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.validate(data)

    def test_invalid_label_representation_is_rejected(self):
        data = inventory()
        data["tests"][0]["properties"][0]["value"] = "smo"
        with self.assertRaisesRegex(ValueError, "LABELS must be an array"):
            self.validate(data)

    def test_runtime_requires_upstream_but_platform_allows_empty_upstream(self):
        self.assertEqual(self.validate(inventory(upstream=False))["upstream"], [])
        with self.assertRaisesRegex(ValueError, "zero upstream"):
            self.validate(inventory("runtime", upstream=False), "runtime")


class RunnerTests(unittest.TestCase):
    def run_fixture(self, temp, codes=(0, 0), junit=True, data=None):
        calls = []

        def fake_run(command, **kwargs):
            calls.append((command, kwargs))
            if "--show-only=json-v1" in command:
                return subprocess.CompletedProcess(command, 0, json.dumps(data if data is not None else inventory()), "")
            if "--help" in command:
                return subprocess.CompletedProcess(command, 0, "--output-junit" if junit else "CTest 3.20 help", "")
            scope = command[command.index("--label-regex") + 1]
            code = codes[0 if scope == "^smo$" else 1]
            if "--output-junit" in command:
                Path(command[command.index("--output-junit") + 1]).write_text("<testsuite/>\n", encoding="utf-8")
            return subprocess.CompletedProcess(command, code, f"fixture {scope}: exit {code}\n")

        args = argparse.Namespace(build_dir=temp, report_dir=None, profile="platform", config="Release")
        with mock.patch.object(RUNNER.subprocess, "run", side_effect=fake_run):
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                code = RUNNER.run(args)
        report_dir = Path(temp) / "ctest-reports"
        summary = json.loads((report_dir / "summary.json").read_text(encoding="utf-8"))
        return code, calls, summary, report_dir

    def test_failure_in_either_bucket_fails_and_both_buckets_run(self):
        for codes in ((1, 0), (0, 8), (1, 8), (0, 0)):
            with self.subTest(codes=codes), tempfile.TemporaryDirectory() as temp:
                code, calls, summary, report_dir = self.run_fixture(temp, codes)
                self.assertEqual(code, int(any(codes)))
                executed = [command for command, _ in calls if "--label-regex" in command]
                self.assertEqual([c[c.index("--label-regex") + 1] for c in executed], ["^smo$", "^upstream$"])
                for command, kwargs in calls:
                    self.assertNotIn("env", kwargs, "Runner must inherit the sanitizer/runtime environment")
                    if "--help" not in command:
                        self.assertIn("Release", command)
                self.assertEqual(summary["scopes"]["smo"]["exit_code"], codes[0])
                self.assertEqual(summary["scopes"]["upstream"]["exit_code"], codes[1])
                self.assertTrue((report_dir / "smo.xml").exists())
                self.assertTrue((report_dir / "upstream.xml").exists())
                self.assertIn("^smo$", (report_dir / "smo.log").read_text(encoding="utf-8"))

    def test_older_ctest_still_runs_both_scopes_and_writes_logs(self):
        with tempfile.TemporaryDirectory() as temp:
            code, calls, summary, report_dir = self.run_fixture(temp, junit=False)
            self.assertEqual(code, 0)
            self.assertFalse(summary["junit_available"])
            for scope in RUNNER.SCOPES:
                self.assertEqual(summary["scopes"][scope]["junit_status"], "unavailable_in_this_ctest")
                self.assertTrue((report_dir / f"{scope}.log").exists())
                self.assertFalse((report_dir / f"{scope}.xml").exists())
            for command, _ in calls:
                self.assertNotIn("--output-junit", command)

    def test_invalid_inventory_executes_no_tests_and_removes_stale_reports(self):
        with tempfile.TemporaryDirectory() as temp:
            report_dir = Path(temp) / "ctest-reports"
            report_dir.mkdir()
            (report_dir / "smo.xml").write_text("stale", encoding="utf-8")
            code, calls, summary, _ = self.run_fixture(temp, data={"tests": []})
            self.assertEqual(code, 1)
            self.assertEqual(len(calls), 1)
            self.assertFalse(summary["inventory_valid"])
            self.assertFalse((report_dir / "smo.xml").exists())
            self.assertEqual(json.loads((report_dir / "inventory.json").read_text(encoding="utf-8")), {"tests": []})

    def test_platform_empty_upstream_is_reported_as_skipped(self):
        with tempfile.TemporaryDirectory() as temp:
            code, calls, summary, _ = self.run_fixture(temp, data=inventory(upstream=False))
            self.assertEqual(code, 0)
            self.assertEqual(len([c for c, _ in calls if "--label-regex" in c]), 1)
            self.assertEqual(summary["scopes"]["upstream"]["count"], 0)
            self.assertEqual(summary["scopes"]["upstream"]["status"], "skipped_empty_allowed_by_profile")


@unittest.skipUnless(shutil.which("cmake") and shutil.which("ctest"), "CMake/CTest not installed")
class CTestIntegrationTests(unittest.TestCase):
    def test_existing_nested_dependency_needs_recursive_labels_and_failure_propagates(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            source.mkdir()
            (source / "project-tests").mkdir()
            (source / "dependency").mkdir()
            (source / "CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.20)\nproject(scope_fixture NONE)\nenable_testing()\n'
                'add_subdirectory(project-tests)\nadd_subdirectory(dependency)\n'
                f'include("{(ROOT / "cmake" / "TestScopes.cmake").as_posix()}")\n'
                'if(RECURSIVE_UPSTREAM_LABELS)\n'
                '  smo_label_upstream_tests("${CMAKE_CURRENT_SOURCE_DIR}/dependency")\n'
                'else()\n'
                '  set_property(DIRECTORY dependency APPEND PROPERTY LABELS upstream)\n'
                'endif()\n', encoding="utf-8")
            (source / "project-tests" / "CMakeLists.txt").write_text(
                'set_property(DIRECTORY PROPERTY LABELS smo)\nadd_subdirectory(nested)\n', encoding="utf-8")
            nested = source / "project-tests" / "nested"
            nested.mkdir()
            (nested / "CMakeLists.txt").write_text(
                'add_test(NAME platform_clipboard COMMAND "${CMAKE_COMMAND}" -E true)\n'
                'add_test(NAME platform_line_editor COMMAND "${CMAKE_COMMAND}" -E true)\n', encoding="utf-8")
            (source / "dependency" / "CMakeLists.txt").write_text(
                'add_test(NAME dependency-root-check COMMAND "${CMAKE_COMMAND}" -E true)\n'
                'add_subdirectory(nested)\n', encoding="utf-8")
            dependency_nested = source / "dependency" / "nested"
            dependency_nested.mkdir()
            (dependency_nested / "CMakeLists.txt").write_text('add_subdirectory(deeper)\n', encoding="utf-8")
            dependency_deeper = dependency_nested / "deeper"
            dependency_deeper.mkdir()
            (dependency_deeper / "CMakeLists.txt").write_text(
                'add_test(NAME dependency-check COMMAND "${CMAKE_COMMAND}" -E false)\n', encoding="utf-8")
            build = root / "build"
            configure_command = ["cmake", "-S", str(source), "-B", str(build)]
            if shutil.which("ninja"):
                configure_command += ["-G", "Ninja"]
            configured = subprocess.run(configure_command, capture_output=True, text=True)
            self.assertEqual(configured.returncode, 0, configured.stdout + configured.stderr)
            report_dir = root / "reports"
            runner_command = [
                os.sys.executable, "-B", str(ROOT / "scripts" / "run-ctest.py"), "--build-dir", str(build),
                "--profile", "platform", "--report-dir", str(report_dir),
            ]
            # Reproduce the dependency-root-only strategy: descendants already
            # processed by add_subdirectory do not inherit a later root label.
            rejected = subprocess.run(runner_command, capture_output=True, text=True)
            self.assertEqual(rejected.returncode, 1, rejected.stdout + rejected.stderr)
            old_summary = json.loads((report_dir / "summary.json").read_text(encoding="utf-8"))
            self.assertFalse(old_summary["inventory_valid"])
            self.assertIn("dependency-check: expected exactly one scope label", old_summary["error"])
            self.assertFalse((report_dir / "smo.log").exists(), "Invalid inventory must execute no tests")
            old_inventory = json.loads((report_dir / "inventory.json").read_text(encoding="utf-8"))
            root_check = next(test for test in old_inventory["tests"] if test["name"] == "dependency-root-check")
            self.assertIn({"name": "LABELS", "value": ["upstream"]}, root_check["properties"])

            # The compatible repair visits every already-configured directory;
            # no TEST/DIRECTORY property API introduced in CMake 3.28 is used.
            configured = subprocess.run(
                configure_command + ["-DRECURSIVE_UPSTREAM_LABELS=ON"], capture_output=True, text=True)
            self.assertEqual(configured.returncode, 0, configured.stdout + configured.stderr)
            result = subprocess.run(runner_command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
            summary = json.loads((report_dir / "summary.json").read_text(encoding="utf-8"))
            self.assertTrue(summary["inventory_valid"])
            self.assertEqual(summary["scopes"]["smo"]["count"], 2)
            self.assertEqual(summary["scopes"]["smo"]["status"], "passed")
            self.assertEqual(summary["scopes"]["upstream"]["count"], 2)
            self.assertEqual(summary["scopes"]["upstream"]["status"], "failed")
            for scope in RUNNER.SCOPES:
                self.assertTrue((report_dir / f"{scope}.log").exists())
                if summary["junit_available"]:
                    self.assertTrue((report_dir / f"{scope}.xml").exists())


if __name__ == "__main__":
    unittest.main()
