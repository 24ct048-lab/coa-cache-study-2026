/*
 * seq_bench.c — Sequential Access Microbenchmark
 *
 * Pattern:  Linear traversal of a 256 KB integer array.
 * Purpose:  Establishes the baseline memory access behaviour.
 *           Every cache line is touched exactly once per pass.
 *           Prefetchers (hardware or stride) will saturate on this pattern,
 *           so CPI here represents the best-case memory-bound execution.
 *
 * Methodological guarantees
 * ─────────────────────────
 * ✓ Deterministic instruction stream (no data-dependent branches)
 * ✓ Working set 256 KB > 32 KB L1
 * ✓ Single access pattern: pure sequential
 * ✓ Fixed iteration count across all configurations
 * ✓ Warm-up phase before ROI
 * ✓ volatile sink prevents dead-code elimination
 * ✓ No malloc / I/O / function calls in compute loop
 *
 * Build (gem5):
 *   gcc -O2 -DGEM5 seq_bench.c -o seq_bench -lm5
 *
 * Build (native smoke-test):
 *   gcc -O2 seq_bench.c -o seq_bench
 */

#include "common.h"

/* Array declared at file scope — avoids stack overflow, lives in BSS/data */
static int A[ARRAY_SIZE];

int main(void)
{
    print_config("SEQUENTIAL", 1);

    /* ------------------------------------------------------------------
     * Initialise array with non-zero values.
     * memset to 1-byte pattern is intentional: we want int values
     * that are non-zero (prevents compiler assuming array is zeroed)
     * but also avoids a branch-heavy initialisation loop.
     * ------------------------------------------------------------------ */
    memset(A, 1, sizeof(A));

    /* ------------------------------------------------------------------
     * Phase 1 — WARM-UP
     *
     * Run WARMUP_PASSES complete traversals before touching the ROI.
     * This:
     *   • Primes the TLB (page-walk cost absorbed)
     *   • Stabilises branch predictor state on loop back-edge
     *   • Brings array into a "steady-state" cache occupancy
     *
     * The warm-up result is written to g_sink so the compiler cannot
     * hoist or eliminate the warm-up loads.
     * ------------------------------------------------------------------ */
    {
        unsigned int warmup_sum = 0;
        for (int pass = 0; pass < WARMUP_PASSES; pass++) {
            for (int i = 0; i < ARRAY_SIZE; i++) {
                warmup_sum += (unsigned int)A[i];
            }
        }
        g_sink = (int)warmup_sum;   /* commit result — prevents elimination     */
    }

    /* ------------------------------------------------------------------
     * Phase 2 — REGION OF INTEREST (ROI)
     *
     * m5_reset_stats() clears all gem5 counters (cache miss counters,
     * CPI counters, stall cycle counters) so we measure only the
     * steady-state compute loop.
     *
     * Inner loop structure:
     *   load A[i]            ← L1/L2/L3 cache miss candidate
     *   add to sum           ← integer ALU (1 cycle, not on critical path)
     *   increment i          ← loop control
     *   branch               ← well-predicted taken branch
     *
     * This keeps the compute loop to the minimum instruction mix
     * needed to drive memory behaviour, without polluting the IPC
     * signal with unrelated overhead.
     * ------------------------------------------------------------------ */
    ROI_BEGIN();

    {
        volatile unsigned int sum = 0;     /* volatile: forces store each iter */
        for (int pass = 0; pass < COMPUTE_PASSES; pass++) {
            unsigned int local_sum = 0;
            for (int i = 0; i < ARRAY_SIZE; i++) {
                local_sum += (unsigned int)A[i];
            }
            sum += local_sum;     /* volatile write: flushes sum each pass  */
        }
        g_sink = (int)sum;
    }

    ROI_END();

    /* ------------------------------------------------------------------
     * Post-ROI: print final sink value.
     * Strictly outside gem5 stat window.
     * ------------------------------------------------------------------ */
    printf("result_sink = %d  (correctness check — must be non-zero)\n",
           g_sink);

    return 0;
}
