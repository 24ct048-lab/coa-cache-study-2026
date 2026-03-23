#!/usr/bin/env bash
# =============================================================================
# run_gem5.sh — Cache associativity sweep (TimingSimpleCPU, L1-only)
#
# Usage:
#   ./run_gem5.sh <gem5_exe>
#
# Example:
#   source env.sh
#   ./run_gem5.sh "$GEM5_EXE"
#
# This script runs all 8 benchmark binaries across 5 L1D associativity values
# (1, 2, 4, 8, 16-way) for a total of 40 gem5 simulations.
#
# Prerequisites:
#   - gem5 built for RISC-V (gem5.opt)
#   - RISC-V binaries in gem5/ directory (run 'make gem5' first)
#   - cache_sweep.py in the same directory as this script
# =============================================================================

set -euo pipefail

# ---------------------------------------------------------------------------
# Arguments
# ---------------------------------------------------------------------------
GEM5_EXE="${1:?Usage: $0 <gem5_exe>}"
CPU_TYPE="TimingSimpleCPU"       # fixed — not a CLI parameter
RESULTS_ROOT="results"
CONFIG_SCRIPT="$(dirname "$0")/cache_sweep.py"
BIN_DIR="$(dirname "$0")/bin"
LOG_FILE="${RESULTS_ROOT}/sweep_$(date +%Y%m%d_%H%M%S).log"

# ---------------------------------------------------------------------------
# Sweep dimensions
# ---------------------------------------------------------------------------
ASSOC_VALUES=(1 2 4 8 16)
BENCHMARKS=(
    seq_bench
    stride_1
    stride_4
    stride_16
    stride_64
    stride_2048
    ptr_chase_seq
    ptr_chase_shuffle
)

TOTAL=$(( ${#BENCHMARKS[@]} * ${#ASSOC_VALUES[@]} ))
COUNT=0

# ---------------------------------------------------------------------------
# Pre-flight checks
# ---------------------------------------------------------------------------
if [[ ! -x "$GEM5_EXE" ]]; then
    echo "[ERROR] gem5 executable not found or not executable: $GEM5_EXE"
    exit 1
fi

if [[ ! -f "$CONFIG_SCRIPT" ]]; then
    echo "[ERROR] Config script not found: $CONFIG_SCRIPT"
    exit 1
fi

# ---------------------------------------------------------------------------
# Sweep
# ---------------------------------------------------------------------------
mkdir -p "$RESULTS_ROOT"
echo "[$(date)] Starting sweep: CPU=$CPU_TYPE, runs=$TOTAL" | tee "$LOG_FILE"
echo "[$(date)] gem5=$GEM5_EXE" | tee -a "$LOG_FILE"
echo "[$(date)] config=$CONFIG_SCRIPT" | tee -a "$LOG_FILE"
echo "" | tee -a "$LOG_FILE"

for bench in "${BENCHMARKS[@]}"; do
    BINARY="$BIN_DIR/$bench"
    if [[ ! -x "$BINARY" ]]; then
        echo "  [SKIP] $bench — binary not found at $BINARY" | tee -a "$LOG_FILE"
        continue
    fi

    for assoc in "${ASSOC_VALUES[@]}"; do
        COUNT=$(( COUNT + 1 ))
        OUTDIR="$RESULTS_ROOT/$bench/${assoc}way"
        mkdir -p "$OUTDIR"

        echo "[${COUNT}/${TOTAL}] bench=$bench assoc=${assoc} cpu=$CPU_TYPE" | tee -a "$LOG_FILE"

        set +e
        "$GEM5_EXE" \
            --outdir="$OUTDIR" \
            "$CONFIG_SCRIPT" \
            --binary      "$BINARY" \
            --l1d-assoc   "$assoc" \
            --l1d-size    "32kB"   \
            --clock       "3GHz"   \
            >> "$OUTDIR/stdout.txt" 2>&1
        STATUS=$?
        set -e
        if [[ $STATUS -ne 0 ]]; then
            echo "  [WARN] gem5 exited $STATUS for $bench assoc=$assoc" | tee -a "$LOG_FILE"
        else
            echo "  [OK]  stats → $OUTDIR/stats.txt" | tee -a "$LOG_FILE"
        fi
    done
done

echo "" | tee -a "$LOG_FILE"
echo "===== Sweep complete ($COUNT/$TOTAL runs) =====" | tee -a "$LOG_FILE"
echo "Log saved: $LOG_FILE" | tee -a "$LOG_FILE"
echo "Next step:" | tee -a "$LOG_FILE"
echo "  python3 parse_results.py --results-dir $RESULTS_ROOT --output summary.csv" | tee -a "$LOG_FILE"
