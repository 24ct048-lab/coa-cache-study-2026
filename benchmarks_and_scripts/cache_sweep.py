"""
cache_sweep.py — gem5 Python config for cache associativity sweep

Study: Effect of L1D cache associativity on pipeline performance
CPU:   TimingSimpleCPU (fixed, in-order single-issue)
Cache: L1 I-cache + L1 D-cache only (NO L2 — every L1 miss goes to DRAM)

Usage:
    gem5.opt --outdir=<outdir> cache_sweep.py \
        --binary     <path_to_riscv_binary> \
        --l1d-assoc  <N>                    \
        --l1d-size   32kB                   \
        --clock      3GHz
"""

import argparse
import m5  # type: ignore # pylint: disable=import-error
from m5.objects import (  # type: ignore # pylint: disable=import-error
    System,
    SrcClockDomain,
    VoltageDomain,
    AddrRange,
    TimingSimpleCPU,
    Cache,
    SystemXBar,
    MemCtrl,
    DDR3_1600_8x8,
    Process,
    SEWorkload,
)


def build_system(args):
    """Construct the simulated system: CPU → L1 I+D → membus → DDR3."""

    # --- Top-level system ---
    system = System()
    system.clk_domain = SrcClockDomain(
        clock=args.clock,
        voltage_domain=VoltageDomain(),
    )
    system.mem_mode = "timing"
    system.mem_ranges = [AddrRange("512MB")]

    # --- CPU (fixed to TimingSimpleCPU) ---
    system.cpu = TimingSimpleCPU()
    system.cpu.createInterruptController()

    # --- L1 Instruction cache (fixed configuration) ---
    system.cpu.icache = Cache(
        size="32kB",
        assoc=8,
        tag_latency=1,
        data_latency=1,
        response_latency=1,
        mshrs=4,
        tgts_per_mshr=8,
    )

    # --- L1 Data cache (associativity is the swept parameter) ---
    system.cpu.dcache = Cache(
        size=args.l1d_size,
        assoc=args.l1d_assoc,       # ← only swept parameter
        tag_latency=4,
        data_latency=4,
        response_latency=1,
        mshrs=16,
        tgts_per_mshr=16,
    )

    # --- Memory bus (NO L2 — L1 caches connect directly to membus) ---
    system.membus = SystemXBar()

    # Connect CPU ports → L1 caches
    system.cpu.icache_port = system.cpu.icache.cpu_side
    system.cpu.dcache_port = system.cpu.dcache.cpu_side

    # Connect L1 caches → system membus
    system.cpu.icache.mem_side = system.membus.cpu_side_ports
    system.cpu.dcache.mem_side = system.membus.cpu_side_ports

    # System port (for functional access by gem5 internals)
    system.system_port = system.membus.cpu_side_ports

    # --- DRAM controller ---
    system.mem_ctrl = MemCtrl()
    system.mem_ctrl.dram = DDR3_1600_8x8(range=system.mem_ranges[0])
    system.mem_ctrl.port = system.membus.mem_side_ports

    # --- Workload (static RISC-V ELF, no kernel) ---
    system.workload = SEWorkload.init_compatible(args.binary)
    process = Process()
    process.executable = args.binary
    process.cmd = [args.binary]
    system.cpu.workload = process
    system.cpu.createThreads()

    return system


# =============================================================================
# Main
# =============================================================================
def main():
    parser = argparse.ArgumentParser(
        description="gem5 config: L1D associativity sweep (TimingSimpleCPU, no L2)"
    )
    parser.add_argument(
        "--binary", required=True,
        help="Path to the static RISC-V benchmark binary",
    )
    parser.add_argument(
        "--l1d-assoc", type=int, required=True,
        help="L1 D-cache associativity (1, 2, 4, 8, or 16)",
    )
    parser.add_argument(
        "--l1d-size", default="32kB",
        help="L1 D-cache size (default: 32kB)",
    )
    parser.add_argument(
        "--clock", default="3GHz",
        help="CPU clock frequency (default: 3GHz)",
    )
    args = parser.parse_args()

    # Build and instantiate
    root = m5.objects.Root(full_system=False)
    root.system = build_system(args)
    m5.instantiate()

    # Run simulation
    print(f"[cache_sweep.py] Starting: binary={args.binary}, "
          f"l1d_assoc={args.l1d_assoc}, l1d_size={args.l1d_size}, "
          f"clock={args.clock}")

    exit_event = m5.simulate()

    print(f"[cache_sweep.py] Exiting @ tick {m5.curTick()} : "
          f"{exit_event.getCause()}")


if __name__ == "__m5_main__" or __name__ == "__main__":
    main()
