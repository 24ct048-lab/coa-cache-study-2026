# Cache Associativity Microbenchmarks

**Study:** Effect of L1D cache associativity on pipeline performance, simulated
in gem5 with `TimingSimpleCPU` and a **single-level (L1-only)** cache hierarchy.

---

## File Overview

| File | Purpose |
|------|---------|
| `common.h` | Shared constants, array sizing, m5ops wrappers, ROI macros |
| `seq_bench.c` | Sequential-access benchmark |
| `stride_bench.c` | Fixed-stride access (compile-time `STRIDE=N`) |
| `ptr_chase.c` | Pointer-chasing benchmark (sequential or shuffled chain) |
| `Makefile` | Builds all variants — native smoke-test + RISC-V gem5 |
| `env.sh` | Environment variables template (`GEM5_ROOT`, `GEM5_EXE`, `RISCV_CC`) |
| `cache_sweep.py` | gem5 Python config script — sweeps L1D associativity |
| `run_gem5.sh` | Bash driver — runs all 40 simulations |
| `parse_results.py` | Extracts CPI, MPKI, miss-rate from `stats.txt` files into CSV |
| `automate_script_design.md` | Complete design spec for the three scripts above |
| `agent-context.md` | Full session context for resuming work |
| `log.md` | Running project log and implementation checklist |

---

## Quick Start: Running the Experiment

To run the cache associativity microbenchmarks and generate the visual dashboard from scratch, follow these steps:

1. **Set up the environment:**
   ```bash
   source env.sh
   ```

2. **Compile the benchmark binaries:**
   *(Only needed if you've modified the `.c` files or the `Makefile`)*
   ```bash
   make gem5
   ```

3. **Run the gem5 simulations:**
   *(Executes 40 simulations and saves output to `results/`)*
   ```bash
   ./run_gem5.sh "$GEM5_EXE"
   ```

4. **Parse the statistics:**
   *(Extracts metrics into `summary.csv`)*
   ```bash
   python3 parse_results.py --results-dir results --output summary.csv
   ```

5. **Generate the dashboard:**
   *(Creates `results_dashboard.html` with interactive graphs)*
   ```bash
   python3 plot_results.py
   ```

Open `results_dashboard.html` in your web browser to view the final results.

---

## Working-Set Design

| Parameter | Value | Rationale |
|-----------|-------|-----------|
| L1 cache size | 32 KB | gem5 default |
| Array size | 256 KB (65,536 ints) | 8× L1 — guaranteed eviction pressure |
| Cache line | 64 bytes (16 ints) | Standard |
| Conflict stride | 2048 elements | Maps every access to the same 128 sets |
| L2 cache | **None** | Maximises associativity signal — every L1 miss hits DRAM |

All benchmarks share the same total ROI access count (**13,107,200 loads**),
making CPI and MPKI directly comparable across variants.

---

## Benchmarks

### 1. Sequential — `seq_bench.c`

```c
for (int pass = 0; pass < COMPUTE_PASSES; pass++)
    for (int i = 0; i < ARRAY_SIZE; i++)
        local_sum += A[i];
```

Best-case baseline. Hardware prefetchers saturate this pattern; CPI reflects the
memory-bandwidth limit, not conflict misses.

---

### 2. Fixed Stride — `stride_bench.c`

```c
for (int i = 0; i < PASS_ELEMS; i++)
    local_sum += A[i * STRIDE];
```

Five variants with different cache behaviours:

| Variant | Stride (elems) | Stride (bytes) | Effect |
|---------|---------------|----------------|--------|
| `stride_1` | 1 | 4 B | Sequential (sanity check) |
| `stride_4` | 4 | 16 B | Sub-line stride |
| `stride_16` | 16 | 64 B | One element per cache line |
| `stride_64` | 64 | 256 B | 4 lines skipped per access |
| `stride_2048` | 2048 | 8 KB | **Conflict stride** — maximally stresses associativity |

`ADJUSTED_PASSES = COMPUTE_PASSES × STRIDE` normalises all variants to the
same total access count (13,107,200 loads).

The conflict stride (2048) is the key discriminator:
- **1-way:** every access is a conflict miss
- **4-way:** up to 4 lines coexist — partial relief
- **8-way+:** all 32 conflicting lines fit → no conflict misses

---

### 3. Pointer Chasing — `ptr_chase.c`

```c
volatile long idx = 0;
for (long i = 0; i < PTR_ITERS; i++)
    idx = A[idx];
```

Each load address depends on the previous result — **no prefetcher can predict
this**. CPI directly reflects cache miss latency with no ILP overlap.

| Variant | Chain order | Spatial locality | Purpose |
|---------|-------------|-----------------|---------|
| `ptr_chase_seq` | Sequential (A[0]→A[1]→…) | High | Pointer-chase baseline |
| `ptr_chase_shuffle` | Fisher-Yates (seed=42) | None | Worst-case conflict miss |

ROI: `PTR_ITERS = ARRAY_SIZE × 100 = 6,553,600` dependent loads.

---

## ROI Structure

Every benchmark follows the same three-phase structure:

```
[ Init array ]          ← outside gem5 stats window
[ Warm-up (10 passes) ] ← primes TLB, branch predictor, cache steady-state
  m5_reset_stats()      ← zero all counters
[ Compute ROI ]         ← MEASURED region
  m5_dump_stats()       ← write stats.txt
[ Print result ]        ← outside gem5 stats window
```

Without `-DGEM5`, the `ROI_BEGIN()` / `ROI_END()` macros are no-ops, enabling
native smoke-testing on any host.

---

## Build

### 1. Set up environment

Edit `env.sh` with your actual paths, then source it:

```bash
# env.sh — set these:
export GEM5_ROOT="/path/to/gem5"          # RISC-V build
export GEM5_EXE="${GEM5_ROOT}/build/RISCV/gem5.opt"
export RISCV_CC="riscv64-linux-gnu-gcc"

source env.sh
```

### 2. Native smoke-test (no gem5 required)

```bash
make all      # build all 8 native binaries
make smoke    # build + run all, check exit codes
```

### 3. RISC-V gem5 binaries

```bash
make gem5     # cross-compiles all 8 binaries → gem5/
```

This requires:
- `riscv64-linux-gnu-gcc` (or equivalent cross-compiler)
- `libm5.a` built for RISC-V: `scons build/RISCV/out/m5` in `$GEM5_ROOT`
- m5ops headers at `$GEM5_ROOT/include/gem5/m5ops.h`

### Manual single-file build

```bash
# Native
gcc -O2 -std=c11 seq_bench.c -o seq_bench
gcc -O2 -std=c11 -DSTRIDE=2048 stride_bench.c -o stride_2048
gcc -O2 -std=c11 -DCHAIN_MODE=1 ptr_chase.c -o ptr_chase_shuffle

# RISC-V gem5
riscv64-linux-gnu-gcc -O2 -std=c11 -static -DGEM5 \
    -I${GEM5_ROOT}/include \
    seq_bench.c -o gem5/seq_bench \
    -L${GEM5_ROOT}/util/m5/build/riscv/out -lm5
```

---

## Running the Sweep

```bash
# 40 runs: 8 benchmarks × 5 associativity values (1, 2, 4, 8, 16-way)
chmod +x run_gem5.sh
./run_gem5.sh "$GEM5_EXE"
```

Results are saved to `results/<benchmark>/<N>way/stats.txt`.

### Parsing results

```bash
python3 parse_results.py --results-dir results --output summary.csv
```

Output CSV columns:

| Column | Description |
|--------|-------------|
| `benchmark` | Binary name (e.g. `stride_2048`) |
| `assoc` | L1D associativity (1/2/4/8/16) |
| `cpi` | Cycles per instruction |
| `ipc` | Instructions per cycle |
| `dcache_miss_rate` | L1D demand miss rate (0–1) |
| `dcache_mpki` | Misses per kilo-instruction |
| `dcache_misses` | Raw miss count |
| `dcache_accesses` | Raw access count |
| `insts` | Committed instructions |
| `sim_seconds` | Simulated wall-clock time |
| `idle_cycles` | Stall cycles |

---

## Parameter Sweep Matrix

| Dimension | Value(s) |
|-----------|----------|
| Benchmarks | 8 (seq, stride×5, ptr_chase×2) |
| L1D associativity (swept) | 1, 2, 4, 8, 16 |
| CPU model (fixed) | TimingSimpleCPU |
| L2 cache | None |
| L1D size | 32 kB |
| Clock | 3 GHz |
| **Total simulation runs** | **40** |

---

## Expected Results

| Benchmark | CPI trend vs increasing associativity |
|-----------|--------------------------------------|
| `seq_bench` / `stride_1` | Flat — prefetcher always wins |
| `stride_4`, `stride_16` | Modest improvement |
| `stride_64` | Noticeable improvement to ~4-way |
| `stride_2048` | **Steep drop** — 1-way saturated with conflicts, 8-way+ is clean |
| `ptr_chase_seq` | Moderate; latency-bound not conflict-bound |
| `ptr_chase_shuffle` | Always high CPI — latency-bound, assoc has little effect |

---

## Observed Results & Analysis

> **Key Insight:** The predictions above assumed conflict misses would dominate for
> large-stride accesses. In practice, **capacity misses dominate** because the
> 256 KB working set is 8× the 32 KB L1D — regardless of associativity, the
> cache simply cannot hold enough of the working set.

### Prediction vs Actual Comparison

| Benchmark | Predicted | Actual | Match? | Explanation |
|-----------|-----------|--------|--------|-------------|
| `seq_bench` | Flat | Flat (CPI: 4.42) | ✅ | Sequential access has high spatial locality; miss rate 6.3% constant |
| `stride_1` | Flat | Flat (CPI: 4.42) | ✅ | Equivalent to sequential — validates the sanity check |
| `stride_4` | Modest improvement | **Flat** (CPI: 10.72) | ❌ | Miss rate 25.0% constant — capacity misses, not conflict misses |
| `stride_16` | Modest improvement | **Flat** (CPI: 35.94–35.98) | ❌ | 100.0% miss rate — one element per cache line, entire working set misses |
| `stride_64` | Improvement to ~4-way | **Flat** (CPI: 35.52–35.71) | ❌ | 99.8% miss rate — skips 4 lines per access, no reuse |
| `stride_2048` | **Steep drop** | **Flat** (CPI: 43.30) | ❌ | 94.1% miss rate constant — capacity-dominated, not conflict-dominated |
| `ptr_chase_seq` | Moderate | **Slight** (CPI: 4.06→4.01) | ✅ | Sequential chain has spatial locality; 1.2% speedup 1→16 way |
| `ptr_chase_shuffle` | High CPI, flat | Flat (CPI: 24.54–24.61) | ✅ | Random chain: latency-bound, no spatial locality |

### Why Stride Benchmarks Are Associativity-Insensitive

The `CONFLICT_STRIDE = 2048` was computed for a **4-way, 32 KB cache** (128 sets):
conflict stride = L1_SIZE / (assoc × line_bytes) × elems_per_line

However, the stride value is fixed at compile time while associativity changes at
runtime. More importantly, with **stride ≥ 16** (one cache-line spacing or more),
every single access touches a unique cache line. Since the array (4096 unique lines)
far exceeds the cache capacity (512 lines at 32 KB), these are **capacity misses**
that no amount of associativity can fix.

For the conflict stride to become visible, the working set would need to be
**equal to or smaller than** the cache size, so that only the set-mapping collisions
would cause evictions. This is a known subtlety documented in Hill & Smith (1989).

### Metrics Summary (from `summary.csv`)

| Category | Benchmarks | CPI Range | Miss Rate | MPKI |
|----------|-----------|-----------|-----------|------|
| Sequential | seq_bench, stride_1 | 4.42 | 6.3% | 15.6 |
| Sub-line stride | stride_4 | 10.72 | 25.0% | 62.5 |
| Cache-line stride | stride_16, stride_64 | 35.52–35.98 | 99.8–100.0% | 249.6–250.0 |
| Conflict stride | stride_2048 | 43.30 | 94.1% | 237.0 |
| Ptr chase (seq) | ptr_chase_seq | 4.01–4.06 | 2.1–2.2% | 8.9–9.5 |
| Ptr chase (random) | ptr_chase_shuffle | 24.54–24.61 | 29.3% | 125.4–125.7 |

---

## Methodological Compliance

| Requirement | Status |
|-------------|--------|
| Deterministic instruction stream | ✅ Fixed loop counts, no `random()` in ROI |
| Working set > L1 (256 KB vs 32 KB) | ✅ 8× L1 |
| Single dominant access pattern per benchmark | ✅ No pattern mixing |
| Warm-up before ROI | ✅ `WARMUP_PASSES = 10` |
| ROI instrumented with m5ops | ✅ `m5_reset_stats` / `m5_dump_stats` |
| `volatile` sink prevents DCE | ✅ `g_sink` / `g_idx_sink` |
| No malloc/I/O/function calls in compute loop | ✅ |
| Power-of-two strides | ✅ 1, 4, 16, 64 |
| Conflict stride included | ✅ stride = 2048 |
| Normalised access counts across stride variants | ✅ `ADJUSTED_PASSES` |
| Dependent load chain in pointer chase | ✅ `idx = A[idx]` |
| No branch inside pointer-chase loop | ✅ |
| Fixed shuffled-chain seed (reproducible) | ✅ seed = 42, LCG |
| Compile with `-O2` | ✅ |
| Static RISC-V binary (no kernel noise) | ✅ `-static` flag |

---

## References

### Foundational Cache Architecture

1. **M. D. Hill and A. J. Smith**, "Evaluating Associativity in CPU Caches,"
   *IEEE Transactions on Computers*, vol. 38, no. 12, pp. 1612–1630, Dec. 1989.
   — *Seminal work on cache associativity evaluation. Introduces conflict vs
   capacity miss taxonomy and establishes the sweep methodology used in this study.*

2. **N. P. Jouppi**, "Improving Direct-Mapped Cache Performance by the Addition of
   a Small Fully-Associative Cache and Prefetch Buffers,"
   *Proc. 17th International Symposium on Computer Architecture (ISCA)*, 1990.
   — *Analyzes conflict miss patterns in direct-mapped caches and the benefit of
   added associativity. Directly relevant to `stride_2048` benchmark design.*

3. **M. D. Hill**, "A Case for Direct-Mapped Caches,"
   *IEEE Computer*, vol. 21, no. 12, pp. 25–40, Dec. 1988.
   — *Argues that direct-mapped caches can be competitive due to faster access
   times. Provides context for why CPI may not improve significantly with higher
   associativity (access latency vs miss rate tradeoff).*

### Miss Classification (3C Model)

4. **M. D. Hill and A. J. Smith**, "A Note on Cache Miss Classification,"
   *Technical Report*, University of Wisconsin-Madison, 1989.
   — *Formalises the 3C model (Compulsory, Capacity, Conflict misses). The
   observed results from this study demonstrate capacity-dominated behaviour,
   which the 3C model predicted for working sets much larger than the cache.*

### Simulation Infrastructure

5. **N. Binkert, B. Beckmann, G. Black *et al.***, "The gem5 Simulator,"
   *ACM SIGARCH Computer Architecture News*, vol. 39, no. 2, pp. 1–7, Aug. 2011.
   — *Official gem5 paper. TimingSimpleCPU provides cycle-accurate memory timing
   modelling used throughout this study.*

6. **J. Lowe-Power, A. M. Ahmad, A. Akram *et al.***, "The gem5 Simulator:
   Version 20.0+,"
   *arXiv preprint arXiv:2007.03152*, 2020.
   — *Updated methodology paper for modern gem5 versions.*

### Benchmark Design & Methodology

7. **L. McVoy and C. Staelin**, "lmbench: Portable Tools for Performance Analysis,"
   *Proc. USENIX Annual Technical Conference*, 1996.
   — *Original pointer-chasing latency benchmark. The `ptr_chase.c` design and
   `idx = A[idx]` dependent-load chain follow this methodology.*

8. **S. Manegold, P. A. Boncz, and M. L. Kersten**, "What Happens During a Join?
   Dissecting CPU Cache Performance,"
   *Proc. 26th VLDB Conference*, 2000.
   — *Uses stride-based and pointer-chasing microbenchmarks to dissect cache
   behaviour. Similar benchmark suite design to this study.*

### Evaluation Standards

9. **L. Eeckhout**, "Computer Architecture Performance Evaluation Methods,"
   *Synthesis Lectures on Computer Architecture*, Morgan & Claypool, 2010.
   — *Establishes which metrics to report (CPI, IPC, MPKI, miss rate) and
   discusses speedup normalisation. All metrics in this study align.*

### Textbooks

10. **J. L. Hennessy and D. A. Patterson**, *Computer Architecture: A Quantitative
    Approach*, 6th ed., Morgan Kaufmann, 2019.
    — *Chapter 2 (Memory Hierarchy Design) and Appendix B (Review of Memory
    Hierarchy). Provides the theoretical framework for cache associativity
    analysis and the expected performance patterns.*

11. **D. A. Patterson and J. L. Hennessy**, *Computer Organization and Design:
    The RISC-V Edition*, 2nd ed., Morgan Kaufmann, 2021.
    — *RISC-V ISA reference and cache design fundamentals. Relevant for the
    simulation target architecture.*