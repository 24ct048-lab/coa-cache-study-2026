/*
 * stride_bench.c — Fixed-Stride Access Microbenchmark
 *
 * Pattern:  Accesses array elements spaced STRIDE elements apart.
 *           Access sequence: A[0], A[STRIDE], A[2×STRIDE], ...
 *           wrapping at ARRAY_SIZE.
 *
 * Purpose:  Expose cache set-conflict sensitivity as a function of stride.
 *           Different strides interact differently with the cache set-index
 *           bits, creating varying levels of conflict misses.
 *
 * Stride design rationale (for 32 KB, 64 B line, 4-way L1):
 * ──────────────────────────────────────────────────────────
 *   STRIDE 1    →  pure sequential  (baseline; every element, all spatial locality)
 *   STRIDE 4    →  16-byte spacing  (4 elements per cache line are cold)
 *   STRIDE 16   →  64 bytes = 1 cache line (one useful element per line fetch)
 *   STRIDE 64   →  256 bytes = 4 lines skipped between accesses
 *   STRIDE 2048 →  CONFLICT stride: maps every access to the same 128 sets.
 *                  With direct-mapped cache: guaranteed conflict miss every access.
 *                  With 4-way: tolerated up to 4 conflicting lines per set.
 *                  This stride maximally discriminates between associativities.
 *
 * Compile-time parameterisation:
 *   gcc -O2 -DSTRIDE=1   stride_bench.c -o stride_1
 *   gcc -O2 -DSTRIDE=4   stride_bench.c -o stride_4
 *   gcc -O2 -DSTRIDE=16  stride_bench.c -o stride_16
 *   gcc -O2 -DSTRIDE=64  stride_bench.c -o stride_64
 *   gcc -O2 -DSTRIDE=2048 stride_bench.c -o stride_2048
 *
 * With gem5:
 *   gcc -O2 -DGEM5 -DSTRIDE=<N> stride_bench.c -o stride_<N> -lm5
 *
 * Methodological guarantees
 * ─────────────────────────
 * ✓ Deterministic instruction stream
 * ✓ Working set 256 KB > 32 KB L1
 * ✓ Single access pattern: fixed stride
 * ✓ Power-of-two strides included (1, 4, 16, 64)
 * ✓ Conflict stride (2048) maximally stresses set-associativity
 * ✓ Iteration count normalised: same total array passes across strides
 * ✓ volatile sink prevents DCE
 * ✓ No malloc / I/O / function calls in compute loop
 */

#include "common.h"

/* ------------------------------------------------------------------
 * Default stride guard: must be set at compile time with -DSTRIDE=N.
 * A compile-time constant allows the compiler to fully unroll or
 * generate optimal stride-increment instructions, keeping the compute
 * loop clean of division/modulo overhead.
 * ------------------------------------------------------------------ */
#ifndef STRIDE
#  error "STRIDE must be defined at compile time: -DSTRIDE=<N>"
#endif

/* ------------------------------------------------------------------
 * Number of elements touched per pass.
 *   For STRIDE=1:    all 65536 elements → 65536 accesses per pass
 *   For STRIDE=16:   65536/16 = 4096   accesses per pass
 *   For STRIDE=2048: 65536/2048 = 32   accesses per pass
 *
 * PASS_ELEMS is the number of distinct elements per linear sweep.
 * ADJUSTED_PASSES scales up COMPUTE_PASSES so that all stride
 * configurations issue the same total number of memory accesses,
 * making CPI and MPKI directly comparable without access-count bias.
 * ------------------------------------------------------------------ */
#define PASS_ELEMS       (ARRAY_SIZE / STRIDE)
#define ADJUSTED_PASSES  (COMPUTE_PASSES * STRIDE)   /* normalise access count */

/* Array at file scope — no stack overflow, no heap allocation in ROI */
static int A[ARRAY_SIZE];

int main(void)
{
    /* Print stride in bytes for clarity */
    char name[64];
    snprintf(name, sizeof(name), "STRIDE-%d (%d bytes)",
             STRIDE, (int)(STRIDE * sizeof(int)));
    print_config(name, STRIDE);

    printf("  pass_elems       : %d\n",   PASS_ELEMS);
    printf("  adjusted_passes  : %d\n",   ADJUSTED_PASSES);
    printf("  total_accesses   : %lld\n",
           (long long)PASS_ELEMS * ADJUSTED_PASSES);
    printf("\n");

    /* ------------------------------------------------------------------
     * Initialise — sequential write, so this itself is not in the ROI
     * ------------------------------------------------------------------ */
    for (int i = 0; i < ARRAY_SIZE; i++) {
        A[i] = i + 1;    /* non-zero, distinct values */
    }

    /* ------------------------------------------------------------------
     * Phase 1 — WARM-UP
     *
     * Stride-specific warm-up: traverse the stride pattern WARMUP_PASSES
     * times.  This settles the cache into the steady-state occupancy that
     * the stride creates, so the ROI measures sustained (not transient)
     * behaviour.
     *
     * Wrap-around:  index = (index + STRIDE) % ARRAY_SIZE
     * Because STRIDE may not divide ARRAY_SIZE evenly for all values,
     * we use a linear-sweep model: iterate PASS_ELEMS steps from base 0.
     * This gives exactly PASS_ELEMS accesses per pass, wrapping within
     * the array bounds.
     * ------------------------------------------------------------------ */
    {
        unsigned int warmup_sum = 0;
        for (int pass = 0; pass < WARMUP_PASSES; pass++) {
            for (int i = 0; i < PASS_ELEMS; i++) {
                warmup_sum += (unsigned int)A[i * STRIDE];
            }
        }
        g_sink = (int)warmup_sum;
    }

    /* ------------------------------------------------------------------
     * Phase 2 — REGION OF INTEREST (ROI)
     *
     * Access pattern per pass:
     *   A[0], A[STRIDE], A[2×STRIDE], ..., A[(PASS_ELEMS-1)×STRIDE]
     *
     * Inner loop instruction mix (at -O2):
     *   imul  i, STRIDE      ← scale index (or pre-incremented pointer)
     *   load  A[scaled_i]    ← the memory access under test
     *   add   to local_sum   ← prevents load from being eliminated
     *   cmp / branch         ← loop control (well-predicted)
     *
     * With -O2 and a compile-time STRIDE, GCC often reduces the imul
     * to an increment by (STRIDE × sizeof(int)) bytes, keeping the
     * loop body to ~3–4 instructions as required.
     * ------------------------------------------------------------------ */
    ROI_BEGIN();

    {
        volatile unsigned int sum = 0;
        for (int pass = 0; pass < ADJUSTED_PASSES; pass++) {
            unsigned int local_sum = 0;
            for (int i = 0; i < PASS_ELEMS; i++) {
                local_sum += (unsigned int)A[i * STRIDE];
            }
            sum += local_sum;
        }
        g_sink = (int)sum;
    }

    ROI_END();

    printf("result_sink = %d  (correctness check — must be non-zero)\n",
           g_sink);

    return 0;
}
