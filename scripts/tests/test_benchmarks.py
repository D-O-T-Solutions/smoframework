"""Synthetic measurements exercise the comparator, not runtime performance."""

import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "check-benchmarks.py"
SPEC = importlib.util.spec_from_file_location("check_benchmarks", SCRIPT)
CHECK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECK)
ENVIRONMENT = {"os": "fixture-os", "compiler": "fixture-compiler", "build_type": "Release",
               "architecture": "x86_64", "cpu_model": "fixture-cpu", "command": "fixture flags"}
SUITE_NAMES = ("tcp_sessions.json", "udp_targets.json", "gossip.json", "anti_entropy.json")


class ComparisonFixture:
    def __init__(self, root, metric="cpu_time", direction="lower", unit="time", baseline=100, current=100):
        self.root = Path(root)
        self.current = self.root / "current"
        self.baseline = self.root / "baseline"
        self.reports = self.root / "reports"
        self.contract = self.root / "contract.json"
        self.metric = metric
        self.spec = {"direction": direction, "unit": unit}
        self.contract_data = {"schema_version": 1, "suites": {
            filename: {"BM_Fixture": {metric: self.spec}} for filename in SUITE_NAMES}}
        self.write(self.contract, self.contract_data)
        for directory, value in ((self.current, current), (self.baseline, baseline)):
            directory.mkdir()
            for filename in SUITE_NAMES:
                self.write(directory / filename, {"context": {"fixture": True}, "benchmarks": [{
                    "name": "BM_Fixture", "run_type": "iteration", "iterations": 5,
                    "time_unit": "ns", metric: value}]})
            self.provenance(directory)

    @staticmethod
    def write(path, value):
        path.write_text(json.dumps(value), encoding="utf-8")

    def provenance(self, directory):
        provenance = {
            "schema_version": 1, "status": "measured", "source_sha": "a" * 40,
            "run_url": "https://example.com/measured-fixture-run", "environment": ENVIRONMENT,
            "files": {filename: hashlib.sha256((directory / filename).read_bytes()).hexdigest()
                      for filename in SUITE_NAMES if (directory / filename).exists()},
        }
        if directory == self.baseline:
            provenance["review"] = {
                "status": "approved", "reference": "https://example.com/fixture-review",
                "contract_sha256": hashlib.sha256(self.contract.read_bytes()).hexdigest(),
            }
        self.write(directory / "provenance.json", provenance)

    def mutate_row(self, side="current", filename=SUITE_NAMES[0], **changes):
        directory = getattr(self, side)
        path = directory / filename
        data = json.loads(path.read_text(encoding="utf-8"))
        data["benchmarks"][0].update(changes)
        self.write(path, data)
        self.provenance(directory)

    def mutate_provenance(self, side="baseline", **changes):
        path = getattr(self, side) / "provenance.json"
        data = json.loads(path.read_text(encoding="utf-8"))
        data.update(changes)
        self.write(path, data)

    def command(self):
        return [sys.executable, "-B", str(SCRIPT), "--current", str(self.current), "--baseline", str(self.baseline),
                "--contract", str(self.contract), "--report-dir", str(self.reports)]

    def run(self, cli=False):
        if cli:
            result = subprocess.run(self.command(), capture_output=True, text=True)
            code = result.returncode
        else:
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                code = CHECK.main(self.command()[3:])
        summary = json.loads((self.reports / "summary.json").read_text(encoding="utf-8"))
        markdown = (self.reports / "summary.md").read_text(encoding="utf-8")
        return code, summary, markdown


class BenchmarkTests(unittest.TestCase):
    def test_real_cli_reads_four_raw_files_and_hashed_measured_provenance(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root)
            code, summary, markdown = fixture.run(cli=True)
            self.assertEqual(code, 0)
            self.assertEqual(summary["status"], "PASS")
            self.assertEqual(len(summary["comparisons"]), 4)
            self.assertIn("Threshold: 10%", markdown)

    def test_fixed_threshold_exact_boundaries_and_just_over(self):
        for direction, base, current, expected in (
            ("lower", 100, 110, 0), ("lower", 100, 110.0001, 1),
            ("higher", 100, 90, 0), ("higher", 100, 89.9999, 1), ("lower", .5, .55, 0),
        ):
            with self.subTest(direction=direction, current=current), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root, direction=direction, baseline=base, current=current)
                code, _, _ = fixture.run()
                self.assertEqual(code, expected)

    def test_elapsed_seconds_increase_is_a_regression(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root, metric="elapsed_seconds", unit="s", baseline=25, current=30)
            code, summary, _ = fixture.run()
            self.assertEqual(code, 1)
            self.assertEqual(summary["comparisons"][0]["regression_percent"], "20.0")

    def test_normalize_supported_google_time_units(self):
        for unit, value in (("ns", 1000), ("us", 1), ("ms", .001), ("s", .000001)):
            with self.subTest(unit=unit), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root, baseline=1000)
                fixture.mutate_row(time_unit=unit, cpu_time=value)
                code, summary, _ = fixture.run()
                self.assertEqual(code, 0)
                self.assertEqual(summary["comparisons"][0]["regression_percent"], "0")
                self.assertEqual(summary["comparisons"][0]["normalized_unit"], "s")

    def test_custom_microseconds_are_reported_in_seconds(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root, metric="p99_latency_us", unit="us", baseline=10, current=11)
            code, summary, _ = fixture.run()
            self.assertEqual(code, 0)
            self.assertEqual(summary["comparisons"][0]["current"], "0.000011")

    def test_required_true_distinguishes_measured_failure_from_invalid_baseline(self):
        for side, value, expected in (("current", 0, 1), ("baseline", 0, 2), ("current", True, 2), ("current", 2, 2)):
            with self.subTest(side=side, value=value), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root, metric="target_met", direction="required_true", unit="bool", baseline=1, current=1)
                self.assertEqual(fixture.run()[0], 0)
                fixture.mutate_row(side=side, target_met=value)
                code, summary, _ = fixture.run()
                self.assertEqual(code, expected)
                if side == "current" and value == 0:
                    self.assertEqual(summary["comparisons"][0]["status"], "REGRESSION")
                    self.assertNotIn("regression_percent", summary["comparisons"][0])

    def test_invalid_numeric_measurements_are_rejected(self):
        for value in (float("nan"), float("inf"), float("-inf"), True, "100", None, -1):
            with self.subTest(value=value), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                fixture.mutate_row(cpu_time=value)
                self.assertEqual(fixture.run()[0], 2)
        with tempfile.TemporaryDirectory() as root:
            self.assertEqual(ComparisonFixture(root, baseline=0).run()[0], 2)

    def test_missing_unknown_units_and_ambiguous_or_failed_rows_are_rejected(self):
        for changes in ({"time_unit": "minutes"}, {"time_unit": None}, {"iterations": 0},
                        {"error_occurred": True}, {"skipped": True}, {"error_message": "failed"},
                        {"run_type": "aggregate"}, {"aggregate_name": "mean"},
                        {"repetitions": 2}, {"repetition_index": 1}):
            with self.subTest(changes=changes), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                fixture.mutate_row(**changes)
                self.assertEqual(fixture.run()[0], 2)

    def test_missing_files_cases_metrics_and_empty_inventory_fail_closed(self):
        for mode in ("file", "case", "metric", "empty", "malformed"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                path = fixture.current / SUITE_NAMES[0]
                data = json.loads(path.read_text(encoding="utf-8"))
                if mode == "file":
                    path.unlink()
                else:
                    if mode == "case":
                        data["benchmarks"][0]["name"] = "renamed-case"
                    elif mode == "metric":
                        del data["benchmarks"][0]["cpu_time"]
                    elif mode == "empty":
                        data["benchmarks"] = []
                    else:
                        data["benchmarks"] = {}
                    fixture.write(path, data)
                fixture.provenance(fixture.current)
                self.assertEqual(fixture.run()[0], 2)

    def test_duplicate_keys_and_selected_row_names_are_rejected(self):
        for mode in ("key", "row"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                path = fixture.current / SUITE_NAMES[0]
                if mode == "key":
                    path.write_text('{"benchmarks": [], "benchmarks": []}', encoding="utf-8")
                else:
                    data = json.loads(path.read_text(encoding="utf-8"))
                    data["benchmarks"].append(data["benchmarks"][0])
                    fixture.write(path, data)
                fixture.provenance(fixture.current)
                self.assertEqual(fixture.run()[0], 2)

    def test_unavailable_baseline_keeps_current_context_and_all_metric_diagnostics(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root)
            (fixture.baseline / "provenance.json").unlink()
            fixture.mutate_row(cpu_time=120)
            path = fixture.current / SUITE_NAMES[1]
            data = json.loads(path.read_text(encoding="utf-8"))
            del data["benchmarks"][0]["cpu_time"]
            fixture.write(path, data)
            fixture.provenance(fixture.current)
            code, summary, markdown = fixture.run()
            self.assertEqual(code, 2)
            self.assertEqual(summary["status"], "INVALID/UNAVAILABLE")
            self.assertEqual(len(summary["comparisons"]), 4)
            self.assertIn("missing metric cpu_time", str(summary))
            self.assertIn("selected_rows", summary["context"]["current"][SUITE_NAMES[0]])
            self.assertIn("INVALID/UNAVAILABLE", markdown)
            self.assertNotIn("regression detected", markdown.lower())
            self.assertEqual(summary["comparisons"][0]["status"], "UNVERIFIED")
            self.assertIn("current", summary["comparisons"][0])
            self.assertTrue(all("regression_percent" not in row for row in summary["comparisons"]))
            self.assertNotIn("| PASS", markdown)
            self.assertNotIn("| REGRESSION", markdown)

    def test_provenance_and_hash_errors_are_rejected(self):
        changes = ({"schema_version": 2}, {"schema_version": True}, {"status": "unavailable"},
                   {"source_sha": "invented"}, {"run_url": "http://example.com/run"},
                   {"run_url": ["https://example.com/run"]}, {"run_url": "https://example.com/white space"},
                   {"run_url": "https://example.com:invalid-port/run"},
                   {"environment": {}}, {"files": {}}, {"files": {name: "0" * 64 for name in SUITE_NAMES}})
        for change in changes:
            with self.subTest(change=change), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                fixture.mutate_provenance(**change)
                code, summary, markdown = fixture.run()
                self.assertEqual(code, 2)
                self.assertTrue(all(row["status"] == "UNVERIFIED" for row in summary["comparisons"]))
                self.assertTrue(all("regression_percent" not in row for row in summary["comparisons"]))
                self.assertNotIn("| PASS", markdown)

    def test_entire_environment_dictionary_must_match(self):
        for environment in ({**ENVIRONMENT, "cpu_model": "different-cpu"},
                            {key: value for key, value in ENVIRONMENT.items() if key != "cpu_model"},
                            {**ENVIRONMENT, "extra_timing_flag": "different"}):
            with self.subTest(environment=environment), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                fixture.mutate_provenance(side="current", environment=environment)
                code, summary, _ = fixture.run()
                self.assertEqual(code, 2)
                self.assertIn("environment mismatch", str(summary))
                self.assertTrue(all(row["status"] == "UNVERIFIED" for row in summary["comparisons"]))

    def test_baseline_requires_recorded_review_for_exact_contract(self):
        for review in (None, {"status": "pending"},
                       {"status": "approved", "reference": "https://example.com/review", "contract_sha256": "0" * 64},
                       {"status": "approved", "reference": "http://example.com/review", "contract_sha256": "0" * 64}):
            with self.subTest(review=review), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                fixture.mutate_provenance(review=review)
                code, summary, markdown = fixture.run()
                self.assertEqual(code, 2)
                self.assertIn("baseline", str(summary["errors"]))
                self.assertTrue(all(row["status"] == "UNVERIFIED" for row in summary["comparisons"]))
                self.assertNotIn("| PASS", markdown)
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root)
            # A fresh capture has all measurements and hashes, but no review.
            (fixture.baseline / "provenance.json").write_bytes((fixture.current / "provenance.json").read_bytes())
            self.assertEqual(fixture.run()[0], 2)
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root)
            # Even a semantics-preserving contract-byte change requires review.
            with fixture.contract.open("a", encoding="utf-8") as output:
                output.write("\n")
            self.assertEqual(fixture.run()[0], 2)

    def test_reports_keep_signed_improvements_and_unrounded_fail_decisions(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root, current=80)
            fixture.mutate_row(filename=SUITE_NAMES[1], cpu_time=110.001)
            code, summary, markdown = fixture.run()
            self.assertEqual(code, 1)
            self.assertIn("-20.00%", markdown)
            self.assertIn("+10.00% | REGRESSION", markdown)
            self.assertEqual(summary["comparisons"][1]["status"], "REGRESSION")

    def test_extra_rows_are_explicitly_ungated(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root)
            path = fixture.current / SUITE_NAMES[0]
            data = json.loads(path.read_text(encoding="utf-8"))
            data["benchmarks"].append({"name": "BM_Extra", "iterations": 1, "cpu_time": 10})
            fixture.write(path, data)
            fixture.provenance(fixture.current)
            code, summary, markdown = fixture.run()
            self.assertEqual(code, 0)
            self.assertEqual(summary["context"]["current"][SUITE_NAMES[0]]["ungated_count"], 1)
            self.assertIn("BM_Extra", markdown)

    def test_invalid_contract_still_writes_both_reports(self):
        for change in ({"schema_version": 2}, {"schema_version": True}, {"suites": {}}, {"threshold": .99}):
            with self.subTest(change=change), tempfile.TemporaryDirectory() as root:
                fixture = ComparisonFixture(root)
                fixture.contract_data.update(change)
                fixture.write(fixture.contract, fixture.contract_data)
                code, summary, _ = fixture.run()
                self.assertEqual(code, 2)
                self.assertEqual(summary["status"], "INVALID/UNAVAILABLE")

    def test_finite_extreme_decimal_arithmetic_writes_invalid_reports(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root, metric="elapsed_seconds", unit="s")
            for directory, replacement in ((fixture.baseline, "1e-999999"), (fixture.current, "1e999999")):
                path = directory / SUITE_NAMES[0]
                raw = path.read_text(encoding="utf-8").replace('"elapsed_seconds": 100', '"elapsed_seconds": ' + replacement)
                path.write_text(raw, encoding="utf-8")
                fixture.provenance(directory)
            code, summary, _ = fixture.run(cli=True)
            self.assertEqual(code, 2)
            self.assertEqual(summary["comparisons"][0]["status"], "INVALID")
            self.assertIn("comparison arithmetic", str(summary))

    def test_report_io_failure_returns_invalid(self):
        with tempfile.TemporaryDirectory() as root:
            fixture = ComparisonFixture(root)
            fixture.reports.write_text("not a directory", encoding="utf-8")
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(CHECK.main(fixture.command()[3:]), 2)


if __name__ == "__main__":
    unittest.main()
