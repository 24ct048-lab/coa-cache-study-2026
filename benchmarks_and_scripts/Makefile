# =============================================================================
# Makefile — Cache Associativity Microbenchmarks
#
# Targets
# -------
#   make all          Build all native (host) binaries
#   make smoke        Build + run native binaries (sanity check, no gem5)
#   make gem5         Build all RISC-V binaries for gem5 (output → bin/)
#   make clean        Remove all built binaries
#
# Environment
# -----------
#   Source env.sh before running 'make gem5':
#     source env.sh
#   This sets:
#     GEM5_ROOT   — path to gem5 source tree (for m5ops headers + libm5)
#     RISCV_CC    — RISC-V cross-compiler (default: riscv64-linux-gnu-gcc)
#
# Benchmark variants built
# ------------------------
#   Native  : seq_bench, stride_1, stride_4, stride_16, stride_64, stride_2048
#             ptr_chase_seq, ptr_chase_shuffle
#   gem5    : bin/seq_bench, bin/stride_1, bin/stride_4, bin/stride_16,
#             bin/stride_64, bin/stride_2048,
#             bin/ptr_chase_seq, bin/ptr_chase_shuffle
# =============================================================================

# ----------------------------------------------------------------------------
# Toolchain — native (host)
# ----------------------------------------------------------------------------
CC       := gcc
CFLAGS   := -O2 -std=c11 -Wall -Wextra

# ----------------------------------------------------------------------------
# RISC-V cross-compiler for gem5 binaries
# Override via: make gem5 RISCV_CC=riscv64-unknown-linux-gnu-gcc
# ----------------------------------------------------------------------------
RISCV_CC ?= riscv64-linux-gnu-gcc

# ----------------------------------------------------------------------------
# gem5 paths (set via env.sh; fail fast if not set when building gem5 target)
# ----------------------------------------------------------------------------
GEM5_ROOT ?=
M5_INC     = $(GEM5_ROOT)/include
M5_LIB_DIR = $(GEM5_ROOT)/util/m5/build/riscv/out
M5_LIB     = $(M5_LIB_DIR)/libm5.a

# Flags for RISC-V gem5 binaries
RISCV_CFLAGS := -O2 -std=c11 -static -DGEM5 \
                -I$(M5_INC)
RISCV_LFLAGS := -L$(M5_LIB_DIR) -lm5

# ----------------------------------------------------------------------------
# Output directory for gem5 binaries (must match BIN_DIR in run_gem5.sh)
# ----------------------------------------------------------------------------
GEM5_BIN_DIR := bin

# Stride values to build
STRIDES := 1 4 16 64 2048

# ============================================================================
# Native targets
# ============================================================================

NATIVE_BINS := seq_bench \
               stride_1 stride_4 stride_16 stride_64 stride_2048 \
               ptr_chase_seq ptr_chase_shuffle

.PHONY: all
all: $(NATIVE_BINS)

seq_bench: seq_bench.c common.h
	$(CC) $(CFLAGS) -o $@ seq_bench.c

stride_1: stride_bench.c common.h
	$(CC) $(CFLAGS) -DSTRIDE=1 -o $@ stride_bench.c

stride_4: stride_bench.c common.h
	$(CC) $(CFLAGS) -DSTRIDE=4 -o $@ stride_bench.c

stride_16: stride_bench.c common.h
	$(CC) $(CFLAGS) -DSTRIDE=16 -o $@ stride_bench.c

stride_64: stride_bench.c common.h
	$(CC) $(CFLAGS) -DSTRIDE=64 -o $@ stride_bench.c

stride_2048: stride_bench.c common.h
	$(CC) $(CFLAGS) -DSTRIDE=2048 -o $@ stride_bench.c

ptr_chase_seq: ptr_chase.c common.h
	$(CC) $(CFLAGS) -DCHAIN_MODE=0 -o $@ ptr_chase.c

ptr_chase_shuffle: ptr_chase.c common.h
	$(CC) $(CFLAGS) -DCHAIN_MODE=1 -o $@ ptr_chase.c

# ============================================================================
# Smoke-test: build native + run each binary, check exit codes
# ============================================================================
.PHONY: smoke
smoke: all
	@echo "=== Smoke Test ==="
	@for b in $(NATIVE_BINS); do \
	    echo -n "  Running $$b ... "; \
	    ./$$b > /dev/null 2>&1 && echo "OK" || echo "FAILED (exit $$?)"; \
	done
	@echo "=== Smoke Test Complete ==="

# ============================================================================
# gem5 / RISC-V targets
# ============================================================================

# Guard: ensure GEM5_ROOT is set
.PHONY: _check_gem5_root
_check_gem5_root:
	@if [ -z "$(GEM5_ROOT)" ]; then \
	    echo "ERROR: GEM5_ROOT is not set. Run: source env.sh"; \
	    exit 1; \
	fi
	@if [ ! -f "$(M5_LIB)" ]; then \
	    echo "ERROR: libm5.a not found at $(M5_LIB)"; \
	    echo "Build it with: cd $(GEM5_ROOT) && scons build/RISCV/out/m5 --build-profile=perf"; \
	    exit 1; \
	fi

GEM5_BINS := $(GEM5_BIN_DIR)/seq_bench \
             $(GEM5_BIN_DIR)/stride_1  \
             $(GEM5_BIN_DIR)/stride_4  \
             $(GEM5_BIN_DIR)/stride_16 \
             $(GEM5_BIN_DIR)/stride_64 \
             $(GEM5_BIN_DIR)/stride_2048 \
             $(GEM5_BIN_DIR)/ptr_chase_seq \
             $(GEM5_BIN_DIR)/ptr_chase_shuffle

.PHONY: gem5
gem5: _check_gem5_root $(GEM5_BINS)
	@echo "=== gem5 binaries built in $(GEM5_BIN_DIR)/ ==="
	@ls -lh $(GEM5_BIN_DIR)/

$(GEM5_BIN_DIR):
	mkdir -p $(GEM5_BIN_DIR)

$(GEM5_BIN_DIR)/seq_bench: seq_bench.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -o $@ seq_bench.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/stride_1: stride_bench.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DSTRIDE=1 -o $@ stride_bench.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/stride_4: stride_bench.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DSTRIDE=4 -o $@ stride_bench.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/stride_16: stride_bench.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DSTRIDE=16 -o $@ stride_bench.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/stride_64: stride_bench.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DSTRIDE=64 -o $@ stride_bench.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/stride_2048: stride_bench.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DSTRIDE=2048 -o $@ stride_bench.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/ptr_chase_seq: ptr_chase.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DCHAIN_MODE=0 -o $@ ptr_chase.c $(RISCV_LFLAGS)

$(GEM5_BIN_DIR)/ptr_chase_shuffle: ptr_chase.c common.h | $(GEM5_BIN_DIR)
	$(RISCV_CC) $(RISCV_CFLAGS) -DCHAIN_MODE=1 -o $@ ptr_chase.c $(RISCV_LFLAGS)

# ============================================================================
# Clean
# ============================================================================
.PHONY: clean
clean:
	rm -f $(NATIVE_BINS)
	rm -f $(GEM5_BINS)
	@echo "Cleaned."

.PHONY: clean-all
clean-all: clean
	rm -rf $(GEM5_BIN_DIR)
	@echo "Removed gem5/ directory."
