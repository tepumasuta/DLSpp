#!/usr/bin/env python3

import argparse
import csv
import subprocess
from pathlib import Path


CASES = (
    ('independent private work', '01_independent_core0.asm', '01_independent_core1.asm'),
    ('shared producer / consumer', '02_message_core0.asm', '02_message_core1.asm'),
    ('different-bank streams', '03_different_banks_core0.asm', '03_different_banks_core1.asm'),
    ('same-bank streams', '04_same_bank_core0.asm', '04_same_bank_core1.asm'),
)


def bench(cli: Path, project: Path, core0: Path, core1: Path, max_cycles: int):
    output = subprocess.check_output(
        [str(cli), 'bench-multicpu', str(project), str(core0), str(core1), str(max_cycles)],
        text=True,
    )
    return list(csv.DictReader(output.splitlines(), delimiter='\t'))


def parse_args():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cli', type=Path, default=Path('build/dls_cli'))
    parser.add_argument('--project', type=Path, default=Path('examples/cpu-evolution'))
    parser.add_argument('--programs', type=Path, default=Path('examples/cpu-evolution/multicpu'))
    parser.add_argument('--max-cycles', type=int, default=1_000_000)
    return parser.parse_args()


def main():
    args = parse_args()
    for description, core0, core1 in CASES:
        print(f'## {description}\n')
        rows = bench(args.cli, args.project, args.programs / core0, args.programs / core1, args.max_cycles)
        for row in rows:
            print(
                f"stage {row['stage']}: cycles={row['cycles']} contention={row['contention']} "
                f"parallel={row['parallel']} waits={row['c0_arb_wait']}/{row['c1_arb_wait']} "
                f"A={row['c0_a']}/{row['c1_a']}"
            )
        print()


if __name__ == '__main__':
    main()
