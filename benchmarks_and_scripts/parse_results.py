#!/usr/bin/env python3
"""
parse_results.py — Extract gem5 simulation statistics into a summary CSV

Study: Effect of L1D cache associativity on pipeline performance
       (gem5 RISC-V, TimingSimpleCPU, L1-only)

Usage:
    python3 parse_results.py --results-dir results --output summary.csv [--verbose]

Expected directory structure:
    results/<benchmark>/<N>way/stats.txt

Output CSV columns:
    benchmark, cpu_type, assoc, cpi, ipc, dcache_miss_rate, dcache_mpki,
    dcache_misses, dcache_accesses, insts, sim_seconds, idle_cycles
"""

import os
import re
import csv
import argparse
import sys


# =============================================================================
# Stat patterns — regex to extract values from gem5 stats.txt
#
# NOTE: If these patterns return None, your gem5 version may use different
# stat key names. Run:
#   grep "cpi\|ipc\|dcache\|committedInsts\|simSeconds\|idleCycles" \
#        results/seq_bench/1way/stats.txt | head -30
# and adjust the patterns below accordingly.
# =============================================================================
STAT_PATTERNS = {
    "cpi":              re.compile(r"system\.cpu\.cpi\s+([\d.]+)"),
    "ipc":              re.compile(r"system\.cpu\.ipc\s+([\d.]+)"),
    "dcache_miss_rate": re.compile(r"system\.cpu\.dcache\.demandMissRate::total\s+([\d.]+)"),
    "dcache_misses":    re.compile(r"system\.cpu\.dcache\.demandMisses::total\s+(\d+)"),
    "dcache_accesses":  re.compile(r"system\.cpu\.dcache\.demandAccesses::total\s+(\d+)"),
    "insts":            re.compile(r"simInsts\s+(\d+)"),
    "sim_seconds":      re.compile(r"simSeconds\s+([\d.]+)"),
    "idle_cycles":      re.compile(r"system\.cpu\.idleCycles\s+(\d+)"),
}

# CSV column order
FIELDNAMES = [
    "benchmark",
    "cpu_type",
    "assoc",
    "cpi",
    "ipc",
    "dcache_miss_rate",
    "dcache_mpki",
    "dcache_misses",
    "dcache_accesses",
    "insts",
    "sim_seconds",
    "idle_cycles",
]


def parse_stats(stats_path, verbose=False):
    """Parse a single stats.txt file and return a dict of extracted values."""
    results = {}
    with open(stats_path, "r") as f:
        text = f.read()

    for key, pattern in STAT_PATTERNS.items():
        m = pattern.search(text)
        if m:
            # Use float for all values; integer stats will still be correct
            results[key] = float(m.group(1))
        else:
            results[key] = None
            if verbose:
                print(f"  [WARN] Stat '{key}' not found in {stats_path}",
                      file=sys.stderr)

    # Derive MPKI (Misses Per Kilo-Instruction) if not directly in stats
    if results["dcache_misses"] is not None and results["insts"] is not None:
        if results["insts"] > 0:
            results["dcache_mpki"] = (
                results["dcache_misses"] / (results["insts"] / 1000.0)
            )
        else:
            results["dcache_mpki"] = None
    else:
        results["dcache_mpki"] = None

    return results


def collect_results(results_dir, verbose=False):
    """Walk the results directory and collect stats from all runs."""
    rows = []

    if not os.path.isdir(results_dir):
        print(f"[ERROR] Results directory not found: {results_dir}",
              file=sys.stderr)
        sys.exit(1)

    for bench in sorted(os.listdir(results_dir)):
        bench_dir = os.path.join(results_dir, bench)
        if not os.path.isdir(bench_dir):
            continue

        for way_dir in sorted(os.listdir(bench_dir)):
            m = re.match(r"^(\d+)way$", way_dir)
            if not m:
                continue

            assoc = int(m.group(1))
            stats_path = os.path.join(bench_dir, way_dir, "stats.txt")

            if not os.path.exists(stats_path):
                print(f"[WARN] Missing: {stats_path}", file=sys.stderr)
                continue

            if verbose:
                print(f"  Parsing: {stats_path}")

            row = {
                "benchmark": bench,
                "cpu_type": "TimingSimpleCPU",
                "assoc": assoc,
            }
            row.update(parse_stats(stats_path, verbose=verbose))
            rows.append(row)

    # Sort for readability: by benchmark name, then by associativity
    rows.sort(key=lambda r: (r["benchmark"], r["assoc"]))
    return rows


def write_csv(rows, output_path):
    """Write collected results to a CSV file."""
    with open(output_path, "w", newline="") as f:
        writer = csv.DictWriter(
            f,
            fieldnames=FIELDNAMES,
            extrasaction="ignore",
        )
        writer.writeheader()
        writer.writerows(rows)
    print(f"Written {len(rows)} rows → {output_path}")


def main():
    parser = argparse.ArgumentParser(
        description="Parse gem5 stats.txt files into a summary CSV"
    )
    parser.add_argument(
        "--results-dir", default="results",
        help="Root directory containing results/<bench>/<N>way/stats.txt "
             "(default: results)",
    )
    parser.add_argument(
        "--output", default="summary.csv",
        help="Output CSV file path (default: summary.csv)",
    )
    parser.add_argument(
        "--verbose", action="store_true",
        help="Print detailed parsing information",
    )
    args = parser.parse_args()

    print(f"[parse_results.py] Scanning: {args.results_dir}")
    rows = collect_results(args.results_dir, verbose=args.verbose)

    if not rows:
        print("[WARN] No stats.txt files found! "
              "Did you run the sweep first?", file=sys.stderr)

    write_csv(rows, args.output)

    # Summary
    benchmarks = set(r["benchmark"] for r in rows)
    assocs = sorted(set(r["assoc"] for r in rows))
    print(f"  Benchmarks: {len(benchmarks)} | "
          f"Assoc values: {assocs} | "
          f"Total rows: {len(rows)}")


if __name__ == "__main__":
    main()
