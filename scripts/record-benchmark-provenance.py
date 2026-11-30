"""Capture raw benchmark provenance; this does not approve a performance baseline."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import sys
from urllib.parse import urlsplit


RESULT_FILES = ("tcp_sessions.json", "udp_targets.json", "gossip.json", "anti_entropy.json")
BUILD_FIELDS = (
    "source_sha", "compiler", "build_type", "architecture", "pqc",
    "benchmark_library", "compiler_flags",
)
MEASUREMENT_NOTE = (
    "Measured means raw benchmark output was captured, not that these measurements "
    "are a valid or approved baseline. Benchmark measurement and workload defects "
    "remain open under TST-01."
)


def read_json(path):
    try:
        raw = path.read_bytes()
        value = json.loads(raw)
    except (OSError, ValueError, UnicodeError) as exc:
        raise ValueError(f"Cannot read JSON {path}: {exc}") from exc
    if not isinstance(value, dict):
        raise ValueError(f"{path}: expected a JSON object")
    return raw, value


def architecture_key(value):
    value = value.strip().lower()
    return {"amd64": "x86_64", "x64": "x86_64", "arm64": "aarch64"}.get(value, value)


def cpu_model():
    if platform.system() == "Linux":
        try:
            for line in Path("/proc/cpuinfo").read_text(encoding="utf-8").splitlines():
                key, separator, value = line.partition(":")
                if separator and key.strip() == "model name" and value.strip():
                    return value.strip()
        except OSError as exc:
            raise ValueError(f"Cannot capture CPU model from /proc/cpuinfo: {exc}") from exc
        raise ValueError("Cannot capture CPU model: /proc/cpuinfo has no model name")
    model = platform.processor().strip()
    if not model:
        raise ValueError("Cannot capture CPU model: platform.processor() is empty")
    return model


def capture(results, build_info, source_sha, run_url):
    if not re.fullmatch(r"[0-9a-fA-F]{40}", source_sha):
        raise ValueError("source SHA must contain exactly 40 hexadecimal characters")
    parsed_url = urlsplit(run_url)
    if (parsed_url.scheme != "https" or not parsed_url.hostname
            or parsed_url.username or parsed_url.password
            or any(character.isspace() for character in run_url)):
        raise ValueError("run URL must be an HTTPS URL without credentials or whitespace")

    _, build = read_json(Path(build_info))
    for field in BUILD_FIELDS:
        if not isinstance(build.get(field), str) or not build[field].strip():
            raise ValueError(f"build-info field {field} must be a nonempty string")
    if build["source_sha"].lower() != source_sha.lower():
        raise ValueError("build-info source_sha does not match requested source SHA")

    machine = platform.machine().strip()
    if not machine or architecture_key(machine) != architecture_key(build["architecture"]):
        raise ValueError("build-info architecture does not match capture architecture")
    num_cpus = os.cpu_count()
    if not isinstance(num_cpus, int) or num_cpus <= 0:
        raise ValueError("Cannot capture a positive environment CPU count")

    contexts = {}
    hashes = {}
    common_context = None
    for filename in RESULT_FILES:
        raw, data = read_json(Path(results) / filename)
        context = data.get("context")
        if not isinstance(context, dict) or not context:
            raise ValueError(f"{filename}: missing or empty benchmark context")
        benchmarks = data.get("benchmarks")
        if (not isinstance(benchmarks, list) or not benchmarks
                or any(not isinstance(row, dict) or not row for row in benchmarks)):
            raise ValueError(f"{filename}: expected nonempty benchmarks array of objects")
        context_cpus = context.get("num_cpus")
        library_build = context.get("library_build_type")
        if (type(context_cpus) is not int or context_cpus <= 0
                or not isinstance(library_build, str) or not library_build.strip()):
            raise ValueError(f"{filename}: context requires num_cpus and library_build_type")
        signature = (context_cpus, library_build)
        if common_context is not None and signature != common_context:
            raise ValueError(f"{filename}: mixed benchmark context across raw files")
        common_context = signature
        if context_cpus != num_cpus:
            raise ValueError(f"{filename}: context CPU count does not match capture environment")
        contexts[filename] = context
        hashes[filename] = hashlib.sha256(raw).hexdigest()

    return {
        "schema_version": 1,
        "status": "measured",
        "note": MEASUREMENT_NOTE,
        "source_sha": source_sha.lower(),
        "run_url": run_url,
        "environment": {
            "os": platform.platform(),
            "kernel": platform.release(),
            "architecture": machine,
            "cpu_model": cpu_model(),
            "num_cpus": num_cpus,
            "compiler": build["compiler"],
            "build_type": build["build_type"],
            "pqc": build["pqc"],
            "benchmark_library": build["benchmark_library"],
            "compiler_flags": build["compiler_flags"],
            "runner_image": {key: os.environ[key] for key in ("ImageOS", "ImageVersion") if key in os.environ},
            "benchmark_options": {"min_time": "2s", "repetitions": 1},
        },
        "files": hashes,
        "contexts": contexts,
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", required=True, type=Path)
    parser.add_argument("--build-info", required=True, type=Path)
    parser.add_argument("--source-sha", required=True)
    parser.add_argument("--run-url", required=True)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args(argv)
    try:
        input_paths = {args.build_info.resolve()}
        input_paths.update((args.results / filename).resolve() for filename in RESULT_FILES)
        if args.output.resolve() in input_paths:
            raise ValueError("output must not overwrite a raw result or build-info input")
        result = capture(args.results, args.build_info, args.source_sha, args.run_url)
        # Validate every input before creating or replacing the output.
        args.output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    except (ValueError, OSError) as exc:
        print(f"Benchmark provenance capture failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
