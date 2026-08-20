# DLS++

C++23 digital logic simulator/editor inspired by Sebastian Lague's Digital Logic Sim ([GitHub](https://github.com/SebLague/Digital-Logic-Sim), [itch.io](https://sebastian.itch.io/digital-logic-sim)). The original project was the starting point for the idea and interaction model; DLS++ is an independent implementation and substantially reworks the simulator, editor, circuit model, and CPU experiments. The main example builds a small CPU from basic gates and then changes its execution model from literal fetch/decode/execute to an out-of-order backend with a ROB.

The CPU boards use the same assembler, capacitor-backed program image and data RAM, so different stages can run the same program and be compared by cycle count and architectural state. Stages 01–04 fetch directly from the six-cycle program store. Stage 05 keeps the sequential microcoded CPU but adds a small SRAM instruction cache; stages 06–16 retain that same cache while the CPU itself evolves.

![CPU board](screenshots/board.png)

## Build

Core, CLI and tests don't require GLFW:

```bash
cmake -S . -B build -G Ninja -DDLS_BUILD_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

For the editor GLFW must be installed:

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/dls examples/cpu-evolution BOARD-01-LITERAL-FDE
```

GLFW can also be fetched by CMake with `-DDLS_FETCH_GLFW=ON`.

The renderer uses OpenGL 4.6 Core.

## CPU example

The project starts with NAND and builds the parts used by the CPU:

```text
NAND -> gates -> mux/decoder -> adders -> storage -> RAM -> ALU -> control
```

There are 16 CPU boards:

```text
01  literal fetch/decode/execute
02  multicycle
03  hardwired control
04  microcoded control
05  SRAM instruction cache
06  3-stage pipeline
07  naive 5-stage pipeline
08  hazards/stalls
09  forwarding
10  branch prediction
11  2-wide issue
12  micro-ops
13  register renaming
14  out-of-order issue
15  multiple execution units + LSQ
16  ROB/in-order retirement
```

Stage 05 isolates instruction caching from CPU overlap. Stage 06 then introduces the 3-stage pipeline without changing the cache. Stage 07 has no hazard handling on purpose, so dependent programs can produce a wrong result; stage 08 is the first correct 5-stage version.

Comparison mode can run two stages independently and highlights the hardware that was added or changed.

![Forwarding and branch prediction comparison](screenshots/comparison.png)

Program and data memory are separate external blocks on every board. Both are capacitor-backed in the circuit hierarchy. Data RAM is 256x8, single-port, and each real access takes six service cycles in the execution model. Later CPUs don't get faster RAM; they can only overlap work or bypass an access in the LSQ.

![Capacitor RAM](screenshots/ram.png)

## Controls

```text
RMB              open component
MMB + drag       pan
wheel            zoom
LMB              toggle exposed input
Z                semantic depth zoom
C                compare architectures
Space            run/pause clock
,                half cycle
.                cycle
/                retire one instruction
R                reset
E / M / W        explore / move / wire
Home             frame circuit
```

Comparison mode has separate execution states and cameras for both sides.

## Project files

The current project format is versioned YAML: `project.yaml` plus `chips/*.yaml`. Historical `ProjectDescription.json` + `Chips/*.json` projects are **import-only**. A new DLS++ version never opens one as a writable legacy project: the first open performs the required one-way migration before the project is exposed to the editor, simulator, or CLI. You can run that boundary explicitly with:

```bash
./build/dls_cli migrate path/to/project
```

Migration is staged, reloaded and validated through the YAML implementation before `project.yaml` is activated. After successful activation the historical JSON files are removed. There is deliberately no YAML-to-legacy-JSON exporter, and new DLS++ features only need a representation in the current versioned format.

## CLI

```bash
./build/dls_cli validate examples/cpu-evolution
./build/dls_cli list examples/cpu-evolution
./build/dls_cli dump examples/cpu-evolution ADD8
./build/dls_cli assemble examples/cpu-evolution
./build/dls_cli run-arch examples/cpu-evolution 16 1000
```

A program can be run through all CPU stages with:

```bash
./build/dls_cli bench-program \
    examples/cpu-evolution \
    examples/cpu-evolution/benchmarks/03_memory_bound_same_address.asm
```

The focused good/bad cases for all architecture transitions are printed by:

```bash
python3 examples/cpu-evolution/benchmark.py --cli build/dls_cli
```

The benchmark programs are in `examples/cpu-evolution/benchmarks`.

## Source layout

```text
include/dls/              simulator interfaces
src/core/                 project model, netlist, simulator, CPU execution
src/app/                  editor and renderer
examples/cpu-evolution/   YAML chips, boards, assembly programs and benchmark runner
tests/                    simulator and headless renderer tests
screenshots/              images used by this README
cpu-evolution.typ         notes on circuits and the CPU stages
```

`cpu-evolution.typ` builds the machine from signal algebra and NAND through the ISA and all 16 architectures. Each stage gives its execution contract, measured favourable/unfavourable programs and the bottleneck that motivates the next design.

## Original project

This repository does not reuse the original Unity implementation. DLS++ itself is licensed under the MIT License in `LICENSE`. `LICENSE-UPSTREAM` contains Sebastian Lague's Digital-Logic-Sim MIT license notice.
