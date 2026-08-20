#!/usr/bin/env python3

import argparse
import csv
import subprocess
from pathlib import Path

CASES = (
    (1, None, '01_alu_dependency_chain.asm', '03_memory_bound_same_address.asm', 'literal F/D/E baseline'),
    (
        2,
        1,
        '01_alu_dependency_chain.asm',
        '03_memory_bound_same_address.asm',
        'multicycle decomposition: timing structure, not CPI promise',
    ),
    (
        3,
        2,
        '01_alu_dependency_chain.asm',
        '09_memory_branch_mix.asm',
        'hardwired control changes realization, not schedule',
    ),
    (
        4,
        3,
        '01_alu_dependency_chain.asm',
        '03_memory_bound_same_address.asm',
        'microcode regularizes control but can add sequencing',
    ),
    (
        5,
        4,
        '05_predictable_branch.asm',
        '13_icache_conflict_jump.asm',
        'SRAM I$ rewards instruction locality but line fills can waste work',
    ),
    (
        6,
        5,
        '01_alu_dependency_chain.asm',
        '03_memory_bound_same_address.asm',
        'three-stage overlap helps most when data RAM is not dominant',
    ),
    (
        7,
        6,
        '10_independent_no_hazard.asm',
        '01_alu_dependency_chain.asm',
        'naive deep pipeline is only correct without hazardous dependencies',
    ),
    (
        8,
        7,
        '10_independent_no_hazard.asm',
        '01_alu_dependency_chain.asm',
        'interlocks restore correctness but dependent streams bubble',
    ),
    (
        9,
        8,
        '01_alu_dependency_chain.asm',
        '02_load_use_serial.asm',
        'forwarding helps ready ALU values, not values still in RAM',
    ),
    (10, 9, '05_predictable_branch.asm', '06_alternating_branch.asm', 'prediction depends on branch history'),
    (
        11,
        10,
        '07_two_wide_mixed.asm',
        '03_memory_bound_same_address.asm',
        'width is useful only when two independent operations exist',
    ),
    (
        12,
        11,
        '01_alu_dependency_chain.asm',
        '02_load_use_serial.asm',
        'uops enable later back ends but can add internal work',
    ),
    (
        13,
        12,
        '11_rename_waw.asm',
        '03_memory_bound_same_address.asm',
        'renaming removes false name dependencies before OoO exploits them',
    ),
    (
        14,
        13,
        '04_memory_with_independent_work.asm',
        '03_memory_bound_same_address.asm',
        'OoO hides only latency with independent work behind it',
    ),
    (
        15,
        14,
        '08_store_load_forward.asm',
        '05_predictable_branch.asm',
        'multiple units/LSQ help only when resources or memory dependence matter',
    ),
    (
        16,
        15,
        '12_rob_precise_halt.asm',
        '05_predictable_branch.asm',
        'ROB buys precise visibility; direct speedup may be zero',
    ),
)


def bench(cli: Path, project: Path, program: Path, max_cycles: int):
    output = subprocess.check_output(
        [str(cli), 'bench-program', str(project), str(program), str(max_cycles)],
        text=True,
    )
    return {int(row['stage']): row for row in csv.DictReader(output.splitlines(), delimiter='\t')}


def stats(row):
    return (
        f"cycles={row['cycles']} retired={row['retired']} CPI={row['cpi']} "
        f"stalls={row['stalls']} fwd={row['fwd']} pred={row['pred']}/{row['miss']} "
        f"ooo={row['ooo']} lsq={row['lsq_fwd']} RAM={row['ram_wait']} "
        f"ROM={row['rom_wait']}/{row['rom_reads']} I$={row['ic_hit']}/{row['ic_miss']} "
        f"A={row['a']} B={row['b']} MAR={row['mar']}"
    )


def parse_args():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cli', type=Path, default=Path('build/dls_cli'))
    parser.add_argument('--project', type=Path, default=Path('examples/cpu-evolution'))
    parser.add_argument('--benchmarks', type=Path, default=Path('examples/cpu-evolution/benchmarks'))
    parser.add_argument('--max-cycles', type=int, default=1_000_000)
    return parser.parse_args()


def main():
    args = parse_args()
    names = {name for _, _, good, bad, _ in CASES for name in (good, bad)}
    results = {name: bench(args.cli, args.project, args.benchmarks / name, args.max_cycles) for name in names}

    for stage, previous, good, bad, description in CASES:
        print(f'## Architecture {stage}: {description}\n')
        for kind, name in (('favourable', good), ('unfavourable', bad)):
            print(f'{kind}: `{name}`')
            if previous is not None:
                print(f'  stage {previous}: {stats(results[name][previous])}')
            print(f'  stage {stage}: {stats(results[name][stage])}')
        print()


if __name__ == '__main__':
    main()
