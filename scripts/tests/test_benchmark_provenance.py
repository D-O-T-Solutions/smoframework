"""Validate capture integrity with synthetic raw files, not benchmark baselines."""

import hashlib
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("benchmark_provenance", ROOT / "scripts" / "record-benchmark-provenance.py")
PROVENANCE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PROVENANCE)
SHA = "abcdef01" * 5
RUN_URL = "https://github.com/example/project/actions/runs/123"
DEFAULT_TMP_ROOT = (
    Path("D:/LIB/smoframework/tmp") if os.name == "nt"
    else Path(tempfile.gettempdir()) / "smoframework" / "tmp"
)
TMP_ROOT = Path(os.environ.get("SMO_TEST_TMPDIR", str(DEFAULT_TMP_ROOT)))


class ProvenanceTests(unittest.TestCase):
    def setUp(self):
        TMP_ROOT.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(prefix="provenance-", dir=TMP_ROOT)
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.build_path = self.directory / "build-info.json"
        self.build = {
            "source_sha": SHA, "compiler": "g++ 11", "build_type": "Release",
            "architecture": "x86_64", "pqc": "ON",
            "benchmark_library": "google/benchmark v1.8.3", "compiler_flags": "-O3 -DNDEBUG",
        }
        self.write_build()
        for filename in PROVENANCE.RESULT_FILES:
            self.write_raw(filename)
        patcher = mock.patch.object(PROVENANCE, "cpu_model", return_value="Fixture CPU")
        patcher.start()
        self.addCleanup(patcher.stop)
        for name, value in (("machine", "x86_64"), ("platform", "Fixture OS"), ("release", "Fixture Kernel")):
            patcher = mock.patch.object(PROVENANCE.platform, name, return_value=value)
            patcher.start()
            self.addCleanup(patcher.stop)
        patcher = mock.patch.object(PROVENANCE.os, "cpu_count", return_value=4)
        patcher.start()
        self.addCleanup(patcher.stop)

    def write_build(self):
        self.build_path.write_text(json.dumps(self.build), encoding="utf-8")

    def write_raw(self, filename, **changes):
        value = {
            "context": {"num_cpus": 4, "library_build_type": "release", "executable": filename},
            "benchmarks": [{"name": "fixture-only", "cpu_time": 123.0, "time_unit": "ns"}],
        }
        value.update(changes)
        (self.directory / filename).write_text(json.dumps(value) + "\n", encoding="utf-8")

    def capture(self, **changes):
        arguments = dict(results=self.directory, build_info=self.build_path, source_sha=SHA, run_url=RUN_URL)
        arguments.update(changes)
        return PROVENANCE.capture(**arguments)

    def test_hashes_contexts_and_measurement_limits_are_preserved(self):
        with mock.patch.dict(os.environ, {"ImageOS": "ubuntu22", "ImageVersion": "fixture-version"}):
            result = self.capture()
        self.assertEqual(result["status"], "measured")
        self.assertEqual(result["schema_version"], 1)
        self.assertEqual(result["source_sha"], SHA)
        self.assertEqual(result["run_url"], RUN_URL)
        self.assertIn("not", result["note"])
        self.assertIn("TST-01", result["note"])
        for filename in PROVENANCE.RESULT_FILES:
            raw = (self.directory / filename).read_bytes()
            self.assertEqual(result["files"][filename], hashlib.sha256(raw).hexdigest())
            self.assertEqual(result["contexts"][filename], json.loads(raw)["context"])
        environment = result["environment"]
        self.assertEqual(environment["runner_image"], {"ImageOS": "ubuntu22", "ImageVersion": "fixture-version"})
        self.assertEqual(environment["benchmark_options"], {"min_time": "2s", "repetitions": 1})
        self.assertEqual(environment["cpu_model"], "Fixture CPU")
        self.assertEqual(environment["compiler_flags"], self.build["compiler_flags"])

    def test_missing_raw_file_fails(self):
        (self.directory / PROVENANCE.RESULT_FILES[-1]).unlink()
        with self.assertRaisesRegex(ValueError, "Cannot read JSON"):
            self.capture()

    def test_missing_empty_and_wrong_type_build_fields_fail(self):
        for field in PROVENANCE.BUILD_FIELDS:
            for value in (None, "", "  ", []):
                with self.subTest(field=field, value=value):
                    previous = self.build.pop(field)
                    if value is not None:
                        self.build[field] = value
                    try:
                        self.write_build()
                        with self.assertRaisesRegex(ValueError, field):
                            self.capture()
                    finally:
                        self.build[field] = previous
        self.write_build()

    def test_mixed_source_fails(self):
        self.build["source_sha"] = "0" * 40
        self.write_build()
        with self.assertRaisesRegex(ValueError, "source_sha does not match"):
            self.capture()

    def test_invalid_source_and_non_https_url_fail(self):
        for sha in ("", "abc", "g" * 40, "0" * 41):
            with self.subTest(sha=sha), self.assertRaisesRegex(ValueError, "40 hexadecimal"):
                self.capture(source_sha=sha)
        for url in ("http://example.com", "https:///path", "https://user:pass@example.com", "https://example.com/a b"):
            with self.subTest(url=url), self.assertRaisesRegex(ValueError, "HTTPS URL"):
                self.capture(run_url=url)

    def test_mixed_context_and_environment_cpu_count_fail(self):
        self.write_raw("gossip.json", context={"num_cpus": 4, "library_build_type": "debug"})
        with self.assertRaisesRegex(ValueError, "mixed benchmark context"):
            self.capture()
        self.write_raw("gossip.json")
        self.write_raw("tcp_sessions.json", context={"num_cpus": 8, "library_build_type": "release"})
        with self.assertRaisesRegex(ValueError, "CPU count does not match"):
            self.capture()

    def test_architecture_mismatch_fails_and_common_alias_is_accepted(self):
        self.build["architecture"] = "arm64"
        self.write_build()
        with self.assertRaisesRegex(ValueError, "architecture"):
            self.capture()
        self.build["architecture"] = "AMD64"
        self.write_build()
        self.assertEqual(self.capture()["environment"]["architecture"], "x86_64")

    def test_invalid_raw_structure_fails(self):
        for changes in ({"context": {}}, {"context": []}, {"benchmarks": []}, {"benchmarks": [None]},
                        {"context": {"num_cpus": True, "library_build_type": "release"}},
                        {"context": {"num_cpus": 4}}):
            with self.subTest(changes=changes):
                self.write_raw("tcp_sessions.json", **changes)
                with self.assertRaises(ValueError):
                    self.capture()

    def test_malformed_json_fails(self):
        (self.directory / "tcp_sessions.json").write_text("{broken JSON", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "Cannot read JSON"):
            self.capture()

    def test_unavailable_cpu_count_or_model_fails(self):
        with mock.patch.object(PROVENANCE.os, "cpu_count", return_value=None):
            with self.assertRaisesRegex(ValueError, "CPU count"):
                self.capture()
        with mock.patch.object(PROVENANCE, "cpu_model", side_effect=ValueError("CPU model unavailable")):
            with self.assertRaisesRegex(ValueError, "CPU model unavailable"):
                self.capture()

    def test_cli_cannot_overwrite_inputs(self):
        for output in (self.build_path, self.directory / "tcp_sessions.json"):
            original = output.read_bytes()
            arguments = ["--results", str(self.directory), "--build-info", str(self.build_path),
                         "--source-sha", SHA, "--run-url", RUN_URL, "--output", str(output)]
            with self.subTest(output=output), mock.patch("sys.stderr"):
                self.assertEqual(PROVENANCE.main(arguments), 1)
                self.assertEqual(output.read_bytes(), original)

    def test_cli_writes_output_only_after_validation(self):
        output = self.directory / "provenance.json"
        arguments = ["--results", str(self.directory), "--build-info", str(self.build_path),
                     "--source-sha", SHA, "--run-url", RUN_URL, "--output", str(output)]
        self.assertEqual(PROVENANCE.main(arguments), 0)
        expected = output.read_bytes()
        self.assertEqual(json.loads(expected)["status"], "measured")
        (self.directory / "gossip.json").unlink()
        with mock.patch("sys.stderr"):
            self.assertEqual(PROVENANCE.main(arguments), 1)
        self.assertEqual(output.read_bytes(), expected)


class CpuModelTests(unittest.TestCase):
    def test_linux_model_is_read_and_missing_model_fails(self):
        with mock.patch.object(PROVENANCE.platform, "system", return_value="Linux"):
            with mock.patch.object(Path, "read_text", return_value="processor : 0\nmodel name : Fixture Linux CPU\n"):
                self.assertEqual(PROVENANCE.cpu_model(), "Fixture Linux CPU")
            with mock.patch.object(Path, "read_text", return_value="processor : 0\n"):
                with self.assertRaisesRegex(ValueError, "CPU model"):
                    PROVENANCE.cpu_model()

    def test_other_platform_requires_processor_model(self):
        with mock.patch.object(PROVENANCE.platform, "system", return_value="Windows"):
            with mock.patch.object(PROVENANCE.platform, "processor", return_value="Fixture Windows CPU"):
                self.assertEqual(PROVENANCE.cpu_model(), "Fixture Windows CPU")
            with mock.patch.object(PROVENANCE.platform, "processor", return_value=""):
                with self.assertRaisesRegex(ValueError, "CPU model"):
                    PROVENANCE.cpu_model()


if __name__ == "__main__":
    unittest.main()
