#let k-paper = rgb("#e7e6bd")
#let k-ink = rgb("#333429")
#let k-blue = rgb("#587f8b")
#let k-green = rgb("#6e8766")
#let k-red = rgb("#a45e56")
#let k-amber = rgb("#9a7a43")
#let k-ghost = rgb("#aaa98a")

#set page(margin: 22mm, fill: k-paper)
#set text(size: 10.5pt, fill: k-ink)
#set heading(numbering: "1.1")
#set par(justify: true, leading: 0.66em)

#let k-transition-table(
  previous-stage, current-stage,
  good-probe, good-before, good-after, good-reading,
  limit-probe, limit-before, limit-after, limit-reading,
) = block(
  width: 100%,
  breakable: false,
  [
    #set text(size: 8.5pt)
    #set par(justify: false)
    #table(
      columns: (auto, 1.15fr, 1fr, 1fr, 1.65fr),
      inset: (x: 4pt, y: 3.5pt),
      align: (left, left, left, left, left),
      stroke: (paint: k-ghost, thickness: 0.35pt),
      table.header(
        [#text(size: 8pt, weight: "bold")[Case]],
        [#text(size: 8pt, weight: "bold")[Probe]],
        [#text(size: 8pt, weight: "bold")[#previous-stage]],
        [#text(size: 8pt, weight: "bold")[#current-stage]],
        [#text(size: 8pt, weight: "bold")[What the run establishes]],
      ),
      [#text(size: 8pt, weight: "bold", fill: k-green)[GOOD]], [#good-probe], [#good-before], [#good-after], [#good-reading],
      [#text(size: 8pt, weight: "bold", fill: k-red)[LIMIT]], [#limit-probe], [#limit-before], [#limit-after], [#limit-reading],
    )
  ],
)

#let k-run-table(
  s1-cycles, s1-cont, s1-par, s1-wait, s1-a,
  s2-cycles, s2-cont, s2-par, s2-wait, s2-a,
  s3-cycles, s3-cont, s3-par, s3-wait, s3-a,
  s4-cycles, s4-cont, s4-par, s4-wait, s4-a,
) = block(
  width: 100%,
  breakable: false,
  [
    #set text(size: 8.5pt)
    #set par(justify: false)
    #table(
      columns: (auto, auto, auto, auto, auto, 1fr),
      inset: (x: 4pt, y: 3pt),
      align: (left, right, right, right, center, left),
      stroke: (paint: k-ghost, thickness: 0.35pt),
      table.header(
        [#text(weight: "bold", fill: k-blue)[Stage]],
        [#text(weight: "bold")[Cycles]],
        [#text(weight: "bold")[Cont.]],
        [#text(weight: "bold")[Parallel]],
        [#text(weight: "bold")[Wait 0/1]],
        [#text(weight: "bold")[Final A0/A1]],
      ),
      [MC-01], [#s1-cycles], [#s1-cont], [#s1-par], [#s1-wait], [#s1-a],
      [MC-02], [#s2-cycles], [#s2-cont], [#s2-par], [#s2-wait], [#s2-a],
      [MC-03], [#s3-cycles], [#s3-cont], [#s3-par], [#s3-wait], [#s3-a],
      [MC-04], [#s4-cycles], [#s4-cont], [#s4-par], [#s4-wait], [#s4-a],
    )
  ],
)

#align(center)[
  #text(size: 20pt, weight: "bold")[Multicpu and Shared-Memory Evolution]
  #v(5pt)
  #text(size: 12pt)[Two unchanged literal CPUs expose communication, arbitration, fairness, and bank-level parallelism]
]

#v(10pt)

This volume is the second experiment branching from `cpu-evolution.typ`. It does not improve the CPU. Every stage contains two copies of `CPU-01-LITERAL-FDE`, each fetching from its own direct six-cycle capacitor program store. Only the data-memory topology changes.

That restriction is essential. A single blocking CPU cannot present two simultaneous data-memory requests, so it cannot demonstrate port contention or bank-level parallelism without first changing the requester itself. Duplicating the same simple CPU exposes those memory effects while keeping the core, ISA, instruction timing, and program semantics fixed.

= Fixed multicpu experiment

== Core and instruction supply

For each core $c in {0,1}$, the architectural state inherited from the common volume is

$S_c = ("PC"_c, "IR"_c, A_c, B_c, "MAR"_c, F_c, D_c).$

The control state is the literal three-phase machine

$"FETCH" arrow.r "DECODE" arrow.r "EXECUTE".$

Each CPU has a private capacitor program image and pays the same six-cycle direct program-memory read as FDE architecture 1. No instruction cache, prefetcher, non-blocking frontend, host-thread scheduler, or improved CPU stage is introduced anywhere in MC-01 through MC-04.

The simulator advances both cores under one deterministic system clock. They are concurrent hardware requesters in one model, not two host threads whose operating-system scheduling is part of the experiment.

The execution API also exposes half-cycle stepping: `half_step()` toggles the visible clock level, while architectural/memory progress occurs on the rising edge. A full `cycle()` is exactly two half-steps, so editor clock animation does not create a second timing model.

== Capacitor data-memory service

A granted data-memory transaction occupies its selected memory port for exactly

$L_("cap") = 6$

service cycles. A store changes the selected retained capacitor byte at completion; a load samples the byte at completion. Time spent waiting for an arbiter is recorded separately from those six granted service cycles.

The measured system state therefore distinguishes:

- total system cycles;
- per-core active cycles and retired instructions;
- completed per-core memory operations and granted service cycles;
- per-core arbitration-wait cycles;
- private program-ROM wait cycles;
- cycles with competing requests for one resource;
- cycles in which two independent memory ports make progress simultaneously.

Those counters matter more than a single speedup number: they identify whether a transition changed communication, arbitration order, or actual service capacity.

== Program-image and shared-data contract

The existing assembler builds one static instruction image per CPU. No new assembly syntax is introduced. In shared-memory stages, core 0's `.data` directives define the initial shared data image; core 1 contributes code but does not overwrite that initialization.

This is a deterministic boot convention for the current experiment. It is not an operating-system scheduler and it does not make a sequence of ordinary loads and stores atomic.

= Multicpu evolution: mechanism, contract, and measured workloads

== Benchmark program pairs

The multicpu runner executes four checked-in pairs. Each pair is a concrete two-program experiment rather than an abstract workload label.

Unlike the FDE volume, the current multicpu tree has no separate synthetic `FULL` workload. Instead, the document shows the complete four-pair by four-stage runner matrix so that no unsupported aggregate result is invented.

=== P01: independent private work

```text
core 0: 01_independent_core0.asm
core 1: 01_independent_core1.asm
```

Both programs use numeric address 32. Core 0 loads private byte 5, adds 7, stores 12 and halts; core 1 loads its own private byte 11, adds 9, stores 20 and halts. In MC-01 the equal addresses refer to physically different capacitor RAMs, so the two memory transactions can progress simultaneously. In shared stages the same binaries intentionally cease to mean independent storage because address 32 aliases.

This pair is therefore the clean positive probe for private-memory overlap and a direct contention/arbitration probe after the topology becomes shared. It is not an apples-to-apples end-to-end throughput comparison across that semantic boundary, because sharing changes what the equal addresses denote.

```asm
; core 0
.data INPUT0 32 5
MAR_I INPUT0
RAM>A
ADDI 7
A>RAM
HALT

; core 1
.data INPUT1 32 11
MAR_I INPUT1
RAM>A
ADDI 9
A>RAM
HALT
```

=== P02: producer and consumer

```text
core 0: 02_message_core0.asm
core 1: 02_message_core1.asm
```

Core 0 writes 42 to address 200. Core 1 executes four fixed boot-delay instructions, then loads address 200. With private memories it sees 0; with a shared data image it sees 42. The pair isolates the new communication path without relying on host scheduling: both instruction streams are fixed before execution begins.

The run is deliberately not a contention benchmark. The delay orders the producer before the consumer, so all four stages finish in 68 system cycles with zero arbitration wait.

```asm
; core 0: producer
LDI_A 42
MAR_I 200
A>RAM
HALT

; core 1: consumer
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
MAR_I 200
RAM>A
HALT
```

=== P03: different-bank streams

```text
core 0: 03_different_banks_core0.asm
core 1: 03_different_banks_core1.asm
```

Core 0 initializes the shared bytes and reads addresses 0, 2, 4 and 6. Core 1 reads 1, 3, 5 and 7. Both accumulate four loaded values. Under one shared port the simultaneous demand serializes. Under the interleaved bank function $b(a)=a mod 2$, every core selects a different bank, so both six-cycle capacitor services can overlap.

This is the favourable MC-04 banking probe because the address mapping, not a faster cell, creates the improvement.

```asm
; core 0 initializes the shared image, then reads bank 0
.data EVEN0 0 3
.data ODD0 1 5
.data EVEN1 2 7
.data ODD1 3 11
.data EVEN2 4 13
.data ODD2 5 17
.data EVEN3 6 19
.data ODD3 7 23
LDI_A 0
MAR_I EVEN0
RAM>B
ADD
MAR_I EVEN1
RAM>B
ADD
MAR_I EVEN2
RAM>B
ADD
MAR_I EVEN3
RAM>B
ADD
HALT

; core 1 reads bank 1
LDI_A 0
MAR_I 1
RAM>B
ADD
MAR_I 3
RAM>B
ADD
MAR_I 5
RAM>B
ADD
MAR_I 7
RAM>B
ADD
HALT
```

=== P04: same-bank streams

```text
core 0: 04_same_bank_core0.asm
core 1: 04_same_bank_core1.asm
```

The instruction structure is intentionally similar to P03, but both cores read even addresses. Therefore every request selects bank 0. The second bank exists physically but cannot help this trace.

P04 is the limiting MC-04 control: if banking appeared to accelerate it, the model would be granting capacity that the address-to-bank mapping does not provide.

```asm
; core 0 reads even addresses in bank 0
.data C0A 0 3
.data C0B 2 7
.data C0C 4 13
.data C0D 6 19
.data C1A 8 5
.data C1B 10 11
.data C1C 12 17
.data C1D 14 23
LDI_A 0
MAR_I C0A
RAM>B
ADD
MAR_I C0B
RAM>B
ADD
MAR_I C0C
RAM>B
ADD
MAR_I C0D
RAM>B
ADD
HALT

; core 1 also reads bank 0
LDI_A 0
MAR_I 8
RAM>B
ADD
MAR_I 10
RAM>B
ADD
MAR_I 12
RAM>B
ADD
MAR_I 14
RAM>B
ADD
HALT
```

== Complete benchmark runs

The following tables reproduce the complete `bench-multicpu` matrix for the four checked-in pairs. No stage is omitted merely because it is not the favourable comparison for that transition. `Cont.` counts system cycles with competing requests for one resource; `Parallel` counts cycles in which two memory services progress simultaneously; `Wait 0/1` is arbitration wait for core 0 and core 1.

=== P01 complete run

#k-run-table(
  55, 0, 12, [0 / 0], [12 / 20],
  61, 6, 0, [0 / 6], [12 / 14],
  61, 6, 0, [6 / 0], [12 / 14],
  61, 6, 0, [6 / 0], [12 / 14],
)

MC-01 is the only stage where P01 still denotes two independent data objects. The final value 14 on core 1 in MC-02 through MC-04 is therefore not a correctness regression of the same memory semantics; it is evidence that the topology changed and the equal numeric addresses now alias.

=== P02 complete run

#k-run-table(
  68, 0, 0, [0 / 0], [42 / 0],
  68, 0, 0, [0 / 0], [42 / 42],
  68, 0, 0, [0 / 0], [42 / 42],
  68, 0, 0, [0 / 0], [42 / 42],
)

This run isolates visibility rather than bandwidth. Shared memory changes the consumer's result without changing total cycles because the fixed delay removes simultaneous demand.

=== P03 complete run

#k-run-table(
  146, 0, 24, [0 / 0], [42 / 0],
  152, 6, 0, [0 / 6], [42 / 56],
  152, 6, 0, [6 / 0], [42 / 56],
  146, 0, 24, [0 / 0], [42 / 56],
)

The MC-01 core-1 result is not a shared-memory reference because core 0's `.data` initialization belongs only to its private RAM there. The useful apples-to-apples banking comparison is MC-03 to MC-04, where the shared initial image and final architectural results are identical.

=== P04 complete run

#k-run-table(
  146, 0, 24, [0 / 0], [42 / 0],
  152, 6, 0, [0 / 6], [42 / 56],
  152, 6, 0, [6 / 0], [42 / 56],
  152, 6, 0, [6 / 0], [42 / 56],
)

Again the shared stages have identical final architectural values. Unlike P03, MC-04 cannot remove the one-bank conflict, so the counters remain unchanged from MC-03.

== Transition map

The map is navigation, not a substitute for the measured tables inside each stage.

#block(width: 100%)[
#set text(size: 8.5pt)
#set par(justify: false)
#table(
  columns: (auto, 1fr, 1fr, 1fr),
  inset: (x: 4pt, y: 3pt),
  stroke: (paint: k-ghost, thickness: 0.35pt),
  table.header(
    [#text(weight: "bold", fill: k-blue)[Transition]],
    [#text(weight: "bold")[New mechanism]],
    [#text(weight: "bold", fill: k-green)[Best probe]],
    [#text(weight: "bold", fill: k-red)[Limiting probe]],
  ),
  [—→MC-01], [duplicate CPU-01 and its data memory], [P01 · independent private work], [P02 · no communication],
  [MC-01→MC-02], [one shared capacitor RAM + fixed priority], [P02 · producer/consumer visibility], [P01 · simultaneous demand and address aliasing],
  [MC-02→MC-03], [retained round-robin turn], [retained-turn execution test], [P01 · first tie still matches fixed priority],
  [MC-03→MC-04], [two interleaved independently arbitrated banks], [P03 · different banks], [P04 · same bank],
)
]

== Stage MC-01: two private systems

=== Architectural problem and new structure

One blocking CPU can expose the latency of a data-memory transaction, but it cannot create simultaneous demand from two independent requesters. MC-01 therefore changes requester count without changing the requester design: it instantiates two complete CPU-01 systems.

Each system has its own architectural state, private capacitor program store and private capacitor data RAM. Equal addresses in the two programs name different physical bytes.

=== Architectural execution contract

Both cores receive the same system clock. A core that is not waiting for its own memory may advance while the other core is busy. Each private data RAM retains its own six-cycle owner/service state, so two granted accesses can progress in the same system cycle.

The regression contract is stronger than merely reaching HALT: running the common reference program on each private core reproduces the complete single-core CPU-01 architectural state and timing independently.

=== Circuit realization

`MBOARD-01-DUAL-PRIVATE` contains two unchanged `CPU-01-LITERAL-FDE` cores, two direct capacitor program stores, and two independent capacitor data RAMs.

=== Measured workload comparison

#k-transition-table(
  [Reference], [MC-01],
  [P01 · independent private work], [two separate 55-cycle CPU-01 runs], [55 system cycles · 12 parallel-service cycles], [Duplicating the unchanged requester allows the two independent memories to make progress concurrently.],
  [P02 · producer/consumer], [shared result required: A1 = 42], [A1 = 0 with private memories], [There is no communication path; equal numeric addresses reside in different RAMs.],
)

The useful baseline is therefore two-dimensional: MC-01 gains system-level overlap for independent work, but it still represents two isolated machines rather than a shared-memory multiprocessor.

=== Remaining bottleneck and transition to the next stage

The private memories prevent communication. MC-02 keeps both CPU-01 requesters intact and replaces only their two data RAMs with one shared capacitor store and one arbiter.

== Stage MC-02: one shared port with fixed priority

=== Architectural problem and new structure

To communicate through ordinary loads and stores, both CPUs must observe the same data bytes. MC-02 connects their data-memory interfaces to one retained six-cycle port. If both requests are eligible at the same arbitration boundary, CPU 0 wins.

=== Architectural execution contract

A granted owner holds the port for the entire six-cycle capacitor transaction. The other requester remains pending and accumulates arbitration-wait cycles; the arbiter does not unrealistically change memory address every cycle in the middle of one physical access.

Core 0's `.data` image initializes shared RAM once. Thereafter both cores read and write the same byte array.

=== Circuit realization

`E-MEM-FIXED-PRIORITY` realizes this arbitration policy as a saved controller chip. It retains the selected request for the complete six-cycle transaction rather than multiplexing the memory address every cycle.

`MBOARD-02-SHARED-FIXED` connects both CPU data interfaces to this controller and one shared capacitor RAM.

=== Measured workload comparison

#k-transition-table(
  [MC-01], [MC-02],
  [P02 · producer/consumer], [68 cycles · A1 = 0], [68 cycles · A1 = 42], [The new shared store creates an actual communication path without changing the instruction streams.],
  [P01 · simultaneous demand], [55 cycles · 0 contention · 12 parallel], [61 cycles · 6 contention · 0 parallel · wait 0/6], [One shared port serializes demand and hard-wires CPU 0 as the tie winner. The equal address also aliases, so this row is a topology probe rather than a same-result speedup comparison.],
)

P02 is deliberately delayed so it does not test arbitration throughput. P01 exposes the price of collapsing two ports into one, but because the same numeric address now aliases it must not be presented as a semantics-preserving performance benchmark.

=== Remaining bottleneck and transition to the next stage

Communication now exists, but simultaneous ties always favour CPU 0. MC-03 changes only the arbitration state: one retained turn bit chooses the next tie winner.

== Stage MC-03: retained round-robin turn

=== Architectural problem and new structure

Fixed priority makes the identity of the winner part of the hardware rather than part of request history. With repeated ties that policy can systematically disadvantage one requester.

MC-03 retains one bit of turn state for the single shared port. The retained turn currently powers on selecting CPU 0. The mechanism rotates after completed grants, but the smallest single-tie trace therefore begins with the same winner as fixed priority.

=== Architectural execution contract

Arbitration still occurs only at transaction boundaries. A selected CPU owns the port for all six service cycles. After completion, a simultaneous future tie is offered according to the retained turn rather than a permanent core number.

The current blocking programs do not maintain an arbitrarily deep queue of requests, so the measured evidence here establishes deterministic retained-turn behaviour; it is not a theorem that every possible long-running workload has bounded waiting.

=== Circuit realization

`E-MEM-ROUND-ROBIN` adds the retained turn state while keeping one physical shared-memory port. The controller changes arbitration order only; it does not add service capacity.

`MBOARD-03-SHARED-ROUND-ROBIN` differs from MC-02 only in this arbitration block; both CPUs, private program stores, shared RAM, and six-cycle service law remain fixed.

=== Measured workload comparison

#k-transition-table(
  [MC-02], [MC-03],
  [P01 · simultaneous tie], [61 cycles · wait 0/6], [61 cycles · wait 0/6], [This one-tie probe does not yet distinguish the retained-turn policy from fixed priority; repeated grants are required to expose the rotation.],
  [P03 · different-address streams], [152 cycles · 6 contention · 0 parallel], [152 cycles · 6 contention · 0 parallel], [Fairer ordering does not create another memory port; aggregate service capacity is unchanged.],
)

The unchanged 152-cycle P03 result and the unchanged one-tie P01 wait split show that the current checked-in workloads do not yet expose the retained turn on their first conflict. The execution tests verify rotation separately; MC-03 changes arbitration order, not capacitor latency or port count.

=== Remaining bottleneck and transition to the next stage

A fair one-port memory still services only one capacitor transaction at a time. MC-04 changes physical service capacity by splitting addresses across two independently arbitrated banks.

== Stage MC-04: two interleaved banks

=== Architectural problem and new structure

The single shared port is now the limiting resource. MC-04 partitions the shared byte image with

$b(a) = a mod 2.$

Even addresses select bank 0; odd addresses select bank 1. Each bank has independent six-cycle service state and its own retained round-robin turn.

=== Architectural execution contract

Requests to different banks can be granted in the same system cycle and both transactions then advance concurrently. Requests to the same bank still contend exactly as they did for the one-port MC-03 memory.

The improvement condition is therefore

$"parallel"(a_0,a_1) "iff" b(a_0) != b(a_1).$

Banking does not reduce the latency of either capacitor transaction. It changes how many independent transactions the memory system can service at once when the address mapping allows it.

=== Circuit realization

`E-MEM-BANK-ROUTER2` decodes the low address bit and routes requests to two independent service paths, one per bank.

`MBOARD-04-TWO-BANK` contains two capacitor RAM banks and independent arbitration state per bank, adding a second service resource without changing either CPU.

=== Measured workload comparison

#k-transition-table(
  [MC-03], [MC-04],
  [P03 · different-bank streams], [152 cycles · 6 contention · 0 parallel · wait 0/6], [146 cycles · 0 contention · 24 parallel · wait 0/0], [The same shared final values are produced while different banks overlap their six-cycle services.],
  [P04 · same-bank streams], [152 cycles · 6 contention · 0 parallel], [152 cycles · 6 contention · 0 parallel], [A second bank provides no capacity when both address streams map to bank 0.],
)

P03 and P04 differ primarily in address placement, which makes them the cleanest pair in the current benchmark set. P03 demonstrates bank-level parallelism; P04 demonstrates the exact condition under which that mechanism cannot help.

The four `MBOARD-*` chips are now registered together in `project.yaml`, so the saved project exposes the same MC-01 through MC-04 sequence that the execution model and benchmark runner use.


=== Current implemented boundary

MC-04 is the last implemented stage in this volume. The executable model ends at a two-bank shared capacitor memory and assigns no behaviour or measurements to later multicpu mechanisms.

The unfinished roadmap lives only in `README.md`; this document stops at the last executable stage.

= Reproducing the measurements

The focused runner executes every checked-in pair through every implemented stage:

```text
python3 examples/cpu-evolution/multicpu_benchmark.py --cli build/dls_cli
```

A single pair can be inspected directly with

```text
dls_cli bench-multicpu PROJECT CORE0.asm CORE1.asm
```

The runner output used above is:

```text
independent private work
MC-01  cycles=55  contention=0  parallel=12  waits=0/0  A=12/20
MC-02  cycles=61  contention=6  parallel=0   waits=0/6  A=12/14
MC-03  cycles=61  contention=6  parallel=0   waits=0/6  A=12/14
MC-04  cycles=61  contention=6  parallel=0   waits=0/6  A=12/14

shared producer / consumer
MC-01  cycles=68  contention=0  parallel=0   waits=0/0  A=42/0
MC-02  cycles=68  contention=0  parallel=0   waits=0/0  A=42/42
MC-03  cycles=68  contention=0  parallel=0   waits=0/0  A=42/42
MC-04  cycles=68  contention=0  parallel=0   waits=0/0  A=42/42

different-bank streams
MC-01  cycles=146 contention=0  parallel=24  waits=0/0  A=42/0
MC-02  cycles=152 contention=6  parallel=0   waits=0/6  A=42/56
MC-03  cycles=152 contention=6  parallel=0   waits=0/6  A=42/56
MC-04  cycles=146 contention=0  parallel=24  waits=0/0  A=42/56

same-bank streams
MC-01  cycles=146 contention=0  parallel=24  waits=0/0  A=42/0
MC-02  cycles=152 contention=6  parallel=0   waits=0/6  A=42/56
MC-03  cycles=152 contention=6  parallel=0   waits=0/6  A=42/56
MC-04  cycles=152 contention=6  parallel=0   waits=0/6  A=42/56
```

These numbers are claims about this explicit model and these exact programs. They are not generalized performance claims about commercial multiprocessors.
