# Benchmark evidence and regression checks

[TST-01](../project/quality-audit.md) covers three distinct problems: comparator
correctness, workload/measurement validity, and a measured reference baseline.
Repairing the comparator alone does not close the other two.
Source commits and CI results are recorded in
[benchmark CI evidence](../project/ci-status.md#benchmark-analysis-integrity-tst-01).

## Fixed comparison policy

The threshold remains **10%**. `scripts/check-benchmarks.py` has no threshold
override. It reads explicit selectors, direction and units from
`bench/regression-contract.json` and requires every selected file, case and metric
on both sides. Extra rows are listed as ungated rather than silently presented
as compared. Missing or ambiguous measurements cannot produce a passing gate.

- Lower-is-better: a value up to `baseline × 1.10` passes.
- Higher-is-better: a value down to `baseline × 0.90` passes.
- Binary targets have an explicit `required_true` policy, without a 10% allowance.
- Standard `cpu_time`/`real_time` values use each JSON row's `time_unit` and are
  normalized to seconds. Custom metric units are declared in the contract.

Decimal comparisons decide status before formatting percentages. Console, JSON
and Markdown use the same structured decisions. A slightly greater than 10%
regression remains failed even if its displayed percentage rounds to 10%.

| Exit | Meaning |
| --- | --- |
| `0` | Valid comparable evidence; every contracted measurement passes |
| `1` | Valid comparable evidence contains a regression or a failed required target |
| `2` | Evidence unavailable/invalid; no trustworthy performance conclusion |

The final workflow summary propagates failure or incompleteness from analysis,
build, capture and comparison. It reuses the original report rather than
recomputing decisions from formatted text.

## Current baseline is unavailable

The old workflow described its constants as invented “reasonable baselines”.
They have been removed from the active comparison. Their history remains in Git;
they are not measurements. `bench/baseline/provenance.json` explicitly records
that no reviewed measured baseline exists. This keeps the performance gate
non-passing until the missing evidence is established.

The existing 12 intended benchmark selectors and 18 metrics are retained in the
contract so missing capabilities stay visible. Six selectors do not match actual
registrations. Renaming them to superficially similar allocations/simulations
would change what is measured. The standard item-rate field is
`items_per_second`; the old requirement uses the nonexistent `items_per_sec`.
Resolve these discrepancies through reviewed workload contracts, not aliases
chosen to make current output pass.

## Capture and baseline review

CI archives the four raw JSON files plus `provenance.json`. Capture records
source/run, compiler configuration and benchmark compile options, OS/kernel,
architecture, CPU model/count, runner image, command options, raw contexts and
file hashes. `status: measured` means data was captured; it does not approve its
workload or establish statistically reliable performance.

An accepted baseline requires the four original raw files and provenance with
matching SHA-256 hashes. Current and baseline environment dictionaries must match
exactly. The baseline additionally requires a manual review record:

```json
{
  "review": {
    "status": "approved",
    "reference": "https://github.com/diofteso/smoframework/commit/REVIEW_COMMIT",
    "contract_sha256": "SHA256_OF_THE_EXACT_REVIEWED_CONTRACT_FILE"
  }
}
```

This is a recorded review predicate, not external proof that a review occurred.
Review must establish successful intended operations, units/clocks/counters,
workload identity/scale, repeatability and variance, source/configuration, raw
artifact provenance and an independently chosen reference revision. The recorder
does not emit an approval record. Never promote the current result into its own
baseline or refresh a baseline simply because a comparison fails. A changed
contract requires renewed review. Matching metadata alone cannot eliminate
noise on shared hosted runners.

## Known workload blockers

The bounded source review and captured run at `c3f1cf3` establish these limits:

| Area | Observed measurement | Still needed |
| --- | --- | --- |
| Timing | Sources call `SetIterationTime`, but registrations do not select manual or real-time measurement; sustained rates use the default CPU-time denominator | Choose the intended clock, correctly accumulate counters across iterations, and test rate calculation against elapsed wall time |
| TCP/UDP | Several names imply sessions, latency, packets or hole punching while bodies allocate buffers, generate random latency samples or increment simulated counters | Specify component/simulation scope; verify actual operations before claiming network capacity |
| Gossip | Message assembly allocates fixed buffers; delta processing counts attempts without checking handler calls; receive counts are simulated | Exercise and count the intended successful engine path |
| Scale | Mock node IDs repeat every 256 values; membership updates replace identical IDs | Verify distinct membership cardinality for each advertised workload size |
| Anti-entropy | Local simulation ticks increment a counter; the end-to-end case loops that counter to 10,000 rather than synchronizing nodes | A real convergence workload and state/outcome checks before a synchronization performance claim |
| Units | `throughput_mbps` divides byte counts by one million, producing decimal MB/s rather than Mbit/s | Correct declared units and validate dimensions |

No workload algorithm or counter is repaired by the comparator change. The
workflow now labels these captures as legacy workloads. The previously supplied
`BENCHMARK_ITERATIONS` environment variable was not read; the command now states
the existing one-repetition behavior explicitly. This is not a repeatability or
statistical baseline policy.

See Google Benchmark's [versioned guide](https://github.com/google/benchmark/blob/v1.8.3/docs/user_guide.md)
for JSON output, custom rate counters, clocks, manual timing and repetitions.

## Reproduce analysis

From the repository root with Python 3.8+:

```sh
python3 -B -m unittest discover -s scripts/tests -p 'test_benchmark*.py' -v
python3 scripts/check-benchmarks.py --current /path/to/downloaded-results --baseline bench/baseline --contract bench/regression-contract.json --report-dir /path/to/report
```

The second command currently returns `2`, not a performance PASS or measured
regression. `summary.json` and `summary.md` preserve selected measurements,
missing-input diagnostics, provenance status and ungated rows. Synthetic unit
fixtures validate analysis behavior; their numbers are not project baselines.

On this Windows workstation, use `python` and directories under `D:/LIB` for
downloads, reports and temporary files. Linux CI runs the benchmark binaries;
the Python analysis/capture checks also run on Windows. This does not add native
Windows support to the benchmark workloads or full runtime.
