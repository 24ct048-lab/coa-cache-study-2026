#!/usr/bin/env bash
# =============================================================================
# env.sh — Environment configuration for cache-benchmarks
#
# Usage:
#   source env.sh
#
# Edit the variables below to match your system, then source this file before
# running 'make gem5' or './run_gem5.sh'.
# =============================================================================

# ------------------------------------------------------------------------------
# gem5 source tree root
# This must point to the gem5 repository that has been built for RISC-V.
# The Makefile expects:
#   $GEM5_ROOT/include/gem5/m5ops.h          (m5ops header)
#   $GEM5_ROOT/util/m5/build/riscv/out/libm5.a  (m5 library)
# ------------------------------------------------------------------------------
# Auto-detect: gem5 repo lives inside this project at ./gem5
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export GEM5_ROOT="${GEM5_ROOT:-${SCRIPT_DIR}/gem5}"

# ------------------------------------------------------------------------------
# gem5 executable
# The pre-built RISC-V gem5.opt (or gem5.fast) binary.
# Passed as $1 to run_gem5.sh:
#   ./run_gem5.sh "$GEM5_EXE"
# ------------------------------------------------------------------------------
export GEM5_EXE="${GEM5_EXE:-${GEM5_ROOT}/build/RISCV/gem5.opt}"

# ------------------------------------------------------------------------------
# RISC-V cross-compiler
# Must be a statically-linking RISC-V GCC that targets the same ISA gem5 simulates.
# Common options:
#   riscv64-linux-gnu-gcc          (Ubuntu: apt install gcc-riscv64-linux-gnu)
#   riscv64-unknown-linux-gnu-gcc  (custom toolchain)
# ------------------------------------------------------------------------------
export RISCV_CC="${RISCV_CC:-riscv64-linux-gnu-gcc}"

# ------------------------------------------------------------------------------
# Optional: add gem5 scripts dir to PATH so 'cache_sweep.py' can be found
# Uncomment if your cache_sweep.py sits inside the gem5 configs directory.
# ------------------------------------------------------------------------------
# export PATH="${GEM5_ROOT}/configs:${PATH}"

# ------------------------------------------------------------------------------
# Convenience: add gem5 binary to PATH so 'gem5.opt' is callable directly
# ------------------------------------------------------------------------------
export PATH="$(dirname "${GEM5_EXE}"):${PATH}"

# ------------------------------------------------------------------------------
# Print summary
# ------------------------------------------------------------------------------
echo "=== cache-benchmarks environment ==="
echo "  GEM5_ROOT  : ${GEM5_ROOT}"
echo "  GEM5_EXE   : ${GEM5_EXE}"
echo "  RISCV_CC   : ${RISCV_CC}"
echo ""
echo "Verify gem5 binary:   ls -lh \${GEM5_EXE}"
echo "Verify RISC-V gcc:    \${RISCV_CC} --version"
echo "Build gem5 binaries:  make gem5"
echo "Run sweep:            ./run_gem5.sh \"\${GEM5_EXE}\""
echo "====================================="
