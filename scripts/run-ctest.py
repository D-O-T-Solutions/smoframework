#!/usr/bin/env python3
"""Validate CTest scope membership, then run every nonempty scope separately.

Counts describe CTest entries, not individual assertions or behavior coverage.
Labels identify ownership only; new tests still need human behavior review.
"""

import argparse
import json
from pathlib import Path
import subprocess
import sys


SCOPES = ("smo", "upstream")
MANIFEST = Path(__file__).resolve().parents[1] / "tests" / "ctest-scopes.json"


def validate_inventory(inventory, profile, retired_names):
    """Return names per scope, rejecting omissions and ambiguous membership."""
    if not isinstance(inventory, dict) or not isinstance(inventory.get("tests"), list):
        raise ValueError("CTest inventory must contain a tests array")
    buckets = {scope: [] for scope in SCOPES}
    seen = set()
    errors = []
    for test in inventory["tests"]:
        if not isinstance(test, dict) or not isinstance(test.get("name"), str) or not test["name"]:
            errors.append("CTest entry has no valid name")
            continue
        name = test["name"]
        if name in seen:
            errors.append(f"duplicate CTest entry: {name}")
        seen.add(name)
        if name in retired_names:
            errors.append(f"retired placeholder is registered: {name}")
        properties = test.get("properties", [])
        if not isinstance(properties, list):
            errors.append(f"{name}: properties must be an array")
            continue
        labels = []
        for prop in properties:
            if isinstance(prop, dict) and prop.get("name") == "LABELS":
                value = prop.get("value")
                if not isinstance(value, list) or not all(isinstance(label, str) for label in value):
                    errors.append(f"{name}: LABELS must be an array of strings")
                else:
                    labels.extend(value)
        scopes = set(labels).intersection(SCOPES)
        if len(scopes) != 1:
            errors.append(f"{name}: expected exactly one scope label (smo or upstream); got {sorted(scopes)}")
            continue
        buckets[scopes.pop()].append(name)
    if not buckets["smo"]:
        errors.append("inventory has zero SMO CTest entries")
    missing = set(profile["required_smo"]) - set(buckets["smo"])
    if missing:
        errors.append("missing required SMO CTest entries: " + ", ".join(sorted(missing)))
    if profile["require_upstream"] and not buckets["upstream"]:
        errors.append("runtime inventory has zero upstream CTest entries")
    if errors:
        raise ValueError("\n".join(errors))
    return buckets


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def run(args):
    build_dir = Path(args.build_dir).resolve()
    report_dir = Path(args.report_dir).resolve() if args.report_dir else build_dir / "ctest-reports"
    report_dir.mkdir(parents=True, exist_ok=True)
    # Clear this runner's old reports so invalid inventory cannot appear to pass
    # by retaining XML from a previous invocation.
    for filename in ("inventory.json", "summary.json", "smo.xml", "upstream.xml", "smo.log", "upstream.log"):
        (report_dir / filename).unlink(missing_ok=True)
    summary = {
        "profile": args.profile,
        "count_unit": "CTest entries, not individual assertions",
        "inventory_valid": False,
        "scopes": {},
    }
    ctest = ["ctest", "--test-dir", str(build_dir)]
    if args.config:
        ctest += ["--build-config", args.config]
    try:
        manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
        profile = manifest["profiles"][args.profile]
        result = subprocess.run(ctest + ["--show-only=json-v1"], capture_output=True, text=True)
        # Preserve the exact inventory, including invalid output, for diagnosis.
        (report_dir / "inventory.json").write_text(result.stdout, encoding="utf-8")
        if result.returncode:
            raise ValueError(f"CTest inventory failed ({result.returncode}): {result.stderr.strip()}")
        buckets = validate_inventory(json.loads(result.stdout), profile, manifest["retired_names"])
        help_result = subprocess.run(["ctest", "--help"], capture_output=True, text=True)
        if help_result.returncode:
            raise ValueError(f"CTest capability check failed ({help_result.returncode})")
        junit_available = "--output-junit" in help_result.stdout
    except (OSError, ValueError, KeyError, TypeError) as error:
        summary["error"] = str(error)
        summary["status"] = "inventory_rejected"
        write_json(report_dir / "summary.json", summary)
        print(f"CTest inventory rejected: {error}", file=sys.stderr)
        return 1

    summary["inventory_valid"] = True
    summary["junit_available"] = junit_available
    failed = False
    for scope in SCOPES:
        count = len(buckets[scope])
        entry = {"count": count, "names": buckets[scope]}
        summary["scopes"][scope] = entry
        print(f"{scope}: {count} CTest entries (not individual assertions)", flush=True)
        if not count:
            entry["status"] = "skipped_empty_allowed_by_profile"
            entry["junit_status"] = "not_run"
            (report_dir / f"{scope}.log").write_text("No entries; this profile permits an empty scope.\n", encoding="utf-8")
            continue
        command = ctest + [
            "--label-regex", f"^{scope}$", "--no-tests=error", "--output-on-failure",
        ]
        if junit_available:
            command += ["--output-junit", str(report_dir / f"{scope}.xml")]
        entry["junit_status"] = "requested" if junit_available else "unavailable_in_this_ctest"
        try:
            # Inherit the full environment, including sanitizer and CTest settings.
            result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            (report_dir / f"{scope}.log").write_text(result.stdout, encoding="utf-8")
            print(result.stdout, end="", flush=True)
            entry["exit_code"] = result.returncode
            entry["status"] = "passed" if result.returncode == 0 else "failed"
            failed = failed or result.returncode != 0
        except OSError as error:
            entry["status"] = "failed"
            entry["error"] = str(error)
            (report_dir / f"{scope}.log").write_text(str(error) + "\n", encoding="utf-8")
            failed = True
    summary["status"] = "failed" if failed else "passed"
    write_json(report_dir / "summary.json", summary)
    return 1 if failed else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--profile", choices=("runtime", "platform"), default="runtime")
    parser.add_argument("--config")
    parser.add_argument("--report-dir", help="Default: BUILD_DIR/ctest-reports")
    return run(parser.parse_args(argv))


if __name__ == "__main__":
    sys.exit(main())
