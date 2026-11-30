#!/usr/bin/env python3
"""Compare explicitly selected, measured benchmarks at a fixed 10% threshold."""

import argparse
from decimal import Decimal, DecimalException
import hashlib
import json
from pathlib import Path
import re
import sys
from urllib.parse import urlparse


THRESHOLD = Decimal("0.10")
ENVIRONMENT_KEYS = ("os", "compiler", "build_type", "architecture")
TIME_FACTORS = {"ns": Decimal("1e-9"), "us": Decimal("1e-6"), "ms": Decimal("1e-3"), "s": Decimal(1)}


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def reject_constant(value):
    raise ValueError(f"nonfinite JSON number: {value}")


def valid_https(value):
    if not isinstance(value, str) or any(char.isspace() for char in value):
        return False
    try:
        url = urlparse(value)
        _ = url.port
        return url.scheme == "https" and bool(url.hostname) and not url.username and not url.password
    except ValueError:
        return False


def load_json(path):
    return json.loads(path.read_text(encoding="utf-8"), parse_float=Decimal, parse_int=Decimal,
                      parse_constant=reject_constant, object_pairs_hook=unique_object)


def read_contract(path):
    contract = load_json(path)
    if not isinstance(contract, dict) or type(contract.get("schema_version")) is not Decimal or contract["schema_version"] != 1:
        raise ValueError("contract requires schema_version 1")
    if set(contract) != {"schema_version", "suites"}:
        raise ValueError("contract only supports schema_version and suites; threshold/policy overrides are unsupported")
    suites = contract.get("suites")
    if not isinstance(suites, dict) or not suites:
        raise ValueError("contract requires nonempty suites")
    for filename, cases in suites.items():
        if Path(filename).name != filename or not filename.endswith(".json") or filename == "provenance.json":
            raise ValueError(f"invalid suite filename: {filename}")
        if not isinstance(cases, dict) or not cases:
            raise ValueError(f"{filename}: expected nonempty benchmark selectors")
        for name, metrics in cases.items():
            if not name or not isinstance(metrics, dict) or not metrics:
                raise ValueError(f"{filename}/{name}: expected nonempty metrics")
            for metric, spec in metrics.items():
                if not metric or not isinstance(spec, dict) or set(spec) != {"direction", "unit"}:
                    raise ValueError(f"{name}/{metric}: expected direction and unit")
                if spec["direction"] not in ("lower", "higher", "required_true"):
                    raise ValueError(f"{name}/{metric}: unsupported direction")
                if spec["unit"] not in ("time", "s", "count/s", "us", "bool"):
                    raise ValueError(f"{name}/{metric}: unsupported unit")
                if (spec["direction"] == "required_true") != (spec["unit"] == "bool"):
                    raise ValueError(f"{name}/{metric}: required_true must use bool unit")
                if spec["unit"] == "time" and metric not in ("cpu_time", "real_time"):
                    raise ValueError(f"{name}/{metric}: time unit is reserved for cpu_time/real_time")
    return suites


def read_suites(directory, suites, side, errors):
    """Read all available measurements even when provenance is unavailable."""
    rows = {}
    context = {}
    for filename, selected in suites.items():
        path = directory / filename
        rows[filename] = {}
        try:
            data = load_json(path)
            if not isinstance(data, dict) or not isinstance(data.get("benchmarks"), list) or not data["benchmarks"]:
                raise ValueError("expected nonempty benchmarks array")
            context[filename] = {"context": data.get("context", {}), "ungated_rows": [], "selected_rows": {}}
            for row in data["benchmarks"]:
                if not isinstance(row, dict) or not isinstance(row.get("name"), str) or not row["name"]:
                    raise ValueError("benchmark row requires a name")
                name = row["name"]
                if name not in selected:
                    context[filename]["ungated_rows"].append(name)
                    continue
                if name in rows[filename]:
                    errors.append(f"{side}/{filename}/{name}: duplicate selected benchmark row")
                else:
                    rows[filename][name] = row
                    context[filename]["selected_rows"][name] = row
            context[filename]["ungated_count"] = len(context[filename]["ungated_rows"])
        except (OSError, ValueError, TypeError) as error:
            errors.append(f"{side}/{filename}: {error}")
    return rows, context


def read_provenance(directory, suites, side, contract_hash, errors):
    try:
        provenance = load_json(directory / "provenance.json")
        if not isinstance(provenance, dict) or type(provenance.get("schema_version")) is not Decimal or provenance["schema_version"] != 1:
            raise ValueError("provenance requires schema_version 1")
        if provenance.get("status") != "measured":
            reason = provenance.get("reason", "No measured provenance is available")
            raise ValueError(f"provenance status is {provenance.get('status')!r}: {reason}")
        if not isinstance(provenance.get("source_sha"), str) or not re.fullmatch(r"[0-9a-fA-F]{40}", provenance["source_sha"]):
            raise ValueError("provenance requires a 40-hex source_sha")
        if not valid_https(provenance.get("run_url")):
            raise ValueError("provenance requires a valid https run_url")
        environment = provenance.get("environment")
        if not isinstance(environment, dict) or any(
            not isinstance(environment.get(key), str) or not environment[key].strip() for key in ENVIRONMENT_KEYS
        ):
            raise ValueError("provenance requires nonempty environment: " + ", ".join(ENVIRONMENT_KEYS))
        files = provenance.get("files")
        if not isinstance(files, dict) or set(files) != set(suites):
            raise ValueError("provenance files must match all contracted suite filenames")
        for filename, expected in files.items():
            if not isinstance(expected, str) or not re.fullmatch(r"[0-9a-fA-F]{64}", expected):
                raise ValueError(f"{filename}: invalid SHA-256")
            actual = hashlib.sha256((directory / filename).read_bytes()).hexdigest()
            if actual != expected.lower():
                raise ValueError(f"{filename}: provenance SHA-256 mismatch")
        if side == "baseline":
            review = provenance.get("review")
            if not isinstance(review, dict) or review.get("status") != "approved":
                raise ValueError("baseline requires recorded approved review")
            if not valid_https(review.get("reference")):
                raise ValueError("baseline review requires a valid https reference")
            if review.get("contract_sha256") != contract_hash:
                raise ValueError("baseline review contract_sha256 does not match the exact contract bytes")
        return provenance
    except (OSError, ValueError, TypeError, AttributeError) as error:
        errors.append(f"{side}/provenance: {error}")
        return None


def measurement(row, metric, spec, side):
    if row is None:
        raise ValueError(f"{side}: missing benchmark")
    if row.get("error_occurred") or row.get("error_message") or row.get("skipped"):
        raise ValueError(f"{side}: failed/skipped benchmark")
    if row.get("run_type", "iteration") != "iteration" or "aggregate_name" in row:
        raise ValueError(f"{side}: aggregate benchmark rows are unsupported")
    if row.get("repetitions", 1) != 1 or row.get("repetition_index", 0) != 0:
        raise ValueError(f"{side}: repeated benchmark rows are unsupported")
    iterations = row.get("iterations")
    if isinstance(iterations, bool) or not isinstance(iterations, Decimal) or iterations <= 0:
        raise ValueError(f"{side}: benchmark requires positive iterations")
    if metric not in row:
        raise ValueError(f"{side}: missing metric {metric}")
    value = row[metric]
    if isinstance(value, bool) or not isinstance(value, Decimal) or not value.is_finite():
        raise ValueError(f"{side}: {metric} must be a finite numeric value")
    if spec["direction"] == "required_true":
        if value not in (0, 1) or (side == "baseline" and value != 1):
            raise ValueError(f"{side}: {metric} requires baseline numeric 1 and current numeric 0 or 1")
    elif value < 0 or (side == "baseline" and value == 0):
        raise ValueError(f"{side}: {metric} requires baseline > 0 and current >= 0")
    if spec["unit"] == "time":
        unit = row.get("time_unit")
        if not isinstance(unit, str) or unit not in TIME_FACTORS:
            raise ValueError(f"{side}: unsupported/missing time_unit {unit!r}")
        return value * TIME_FACTORS[unit]
    if spec["unit"] == "us":
        return value * TIME_FACTORS["us"]
    return value


def compare(suites, baseline, current, trusted):
    records = []
    for filename, cases in suites.items():
        for name, metrics in cases.items():
            for metric, spec in metrics.items():
                record = {"suite": filename, "benchmark": name, "metric": metric, **spec,
                          "normalized_unit": "s" if spec["unit"] in ("time", "us") else spec["unit"],
                          "status": "INVALID", "errors": []}
                values = {}
                for side, rows in (("baseline", baseline), ("current", current)):
                    try:
                        values[side] = measurement(rows.get(filename, {}).get(name), metric, spec, side)
                        record[side] = str(values[side])
                    except (ValueError, DecimalException) as error:
                        record["errors"].append(str(error))
                if not record["errors"]:
                    if not trusted:
                        record["status"] = "UNVERIFIED"
                    else:
                        try:
                            if spec["direction"] == "required_true":
                                passed = values["current"] == 1
                                record["requirement"] = "current must equal numeric 1; 10% does not apply to flags"
                            elif spec["direction"] == "lower":
                                regression = (values["current"] - values["baseline"]) / values["baseline"]
                                passed = values["current"] <= values["baseline"] * (1 + THRESHOLD)
                                record["regression_percent"] = str(regression * 100)
                            else:
                                regression = (values["baseline"] - values["current"]) / values["baseline"]
                                passed = values["current"] >= values["baseline"] * (1 - THRESHOLD)
                                record["regression_percent"] = str(regression * 100)
                            record["status"] = "PASS" if passed else "REGRESSION"
                        except DecimalException as error:
                            record["errors"].append(f"comparison arithmetic is not representable: {error}")
                records.append(record)
    return records


def markdown(summary):
    def cell(value):
        return str(value).replace("|", "\\|").replace("\n", " ")

    lines = ["# Benchmark comparison", "", f"**Status: {summary['status']}**", "",
             "Threshold: 10%. Positive percentages mean regression; negative percentages mean improvement.",
             "Values below use the listed normalized units. Provenance metadata does not prove workload fidelity.",
             "UNVERIFIED rows have no comparison decision because provenance, review, or environment validation failed.",
             "required_true flags require current numeric 1; a measured 0 fails without a percentage threshold.", ""]
    lines += ["- " + cell(error) for error in summary["errors"]]
    lines += ["", "| Suite | Benchmark | Metric | Unit | Baseline | Current | Regression | Status |",
              "|---|---|---|---|---|---|---|---|"]
    for record in summary["comparisons"]:
        percent = record.get("regression_percent")
        display_percent = f"{Decimal(percent):+.2f}%" if percent is not None else "unavailable"
        status = record["status"]
        if record["errors"]:
            status += ": " + "; ".join(record["errors"])
        if record.get("requirement"):
            status += ": " + record["requirement"]
        values = [record["suite"], record["benchmark"], record["metric"], record["normalized_unit"],
                  record.get("baseline", "unavailable"), record.get("current", "unavailable"), display_percent, status]
        lines.append("| " + " | ".join(cell(value) for value in values) + " |")
    lines += ["", "## Ungated benchmark rows", ""]
    for side in ("baseline", "current"):
        for filename, context in summary["context"].get(side, {}).items():
            names = context["ungated_rows"]
            lines.append(f"- {side}/{cell(filename)}: {len(names)} ungated rows" +
                         (" — " + ", ".join(cell(name) for name in names) if names else ""))
    return "\n".join(lines) + "\n"


def run(args):
    summary = {"schema_version": 1, "threshold": str(THRESHOLD), "status": "INVALID/UNAVAILABLE",
               "errors": [], "comparisons": [], "context": {}, "provenance": {}}
    errors = summary["errors"]
    try:
        suites = read_contract(Path(args.contract))
        contract_hash = hashlib.sha256(Path(args.contract).read_bytes()).hexdigest()
        current, summary["context"]["current"] = read_suites(Path(args.current), suites, "current", errors)
        baseline, summary["context"]["baseline"] = read_suites(Path(args.baseline), suites, "baseline", errors)
        for side in ("baseline", "current"):
            summary["provenance"][side] = read_provenance(Path(getattr(args, side)), suites, side, contract_hash, errors)
        base_provenance = summary["provenance"]["baseline"]
        current_provenance = summary["provenance"]["current"]
        if base_provenance and current_provenance:
            if base_provenance["environment"] != current_provenance["environment"]:
                errors.append("environment mismatch: complete environment dictionaries must match")
        summary["comparisons"] = compare(suites, baseline, current, trusted=not errors)
    except (OSError, ValueError, TypeError, DecimalException) as error:
        errors.append(f"contract: {error}")
    invalid = bool(errors) or any(row["status"] == "INVALID" for row in summary["comparisons"])
    regression = any(row["status"] == "REGRESSION" for row in summary["comparisons"])
    code = 2 if invalid else 1 if regression else 0
    if not invalid:
        summary["status"] = "REGRESSION" if regression else "PASS"
    try:
        reports = Path(args.report_dir)
        reports.mkdir(parents=True, exist_ok=True)
        (reports / "summary.json").write_text(json.dumps(summary, indent=2, default=str) + "\n", encoding="utf-8")
        (reports / "summary.md").write_text(markdown(summary), encoding="utf-8")
    except (OSError, ValueError) as error:
        print(f"INVALID/UNAVAILABLE: report output failed: {error}", file=sys.stderr)
        return 2
    print(f"{summary['status']}: {len(summary['comparisons'])} selected metric comparisons; threshold 10%")
    return code


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("current", "baseline", "contract", "report-dir"):
        parser.add_argument("--" + name, required=True)
    return run(parser.parse_args(argv))


if __name__ == "__main__":
    sys.exit(main())
