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

= Executable multicpu stages

The executable model distinguishes four data-memory topologies while keeping both CPU-01 requesters and their private program stores unchanged.

== MC-01: dual private memory

Each CPU owns a separate capacitor data RAM. Equal numeric addresses refer to different physical bytes, so both six-cycle services may progress in the same system cycle.

== MC-02: shared fixed-priority port

Both CPUs address one shared capacitor RAM. One retained six-cycle service occupies the only port; when two requests become eligible together, CPU 0 wins and the other requester accumulates arbitration wait.

== MC-03: shared round-robin port

The same one-port shared RAM is retained, but arbitration carries a turn bit across completed grants. The mechanism changes ordering, not the number of memory ports or capacitor service latency.

== MC-04: two interleaved banks

The shared address space is split by $b(a)=a mod 2$. Each bank has independent service state, so requests to different banks may progress concurrently while same-bank requests still contend.

= Regression contract

The execution tests require both private CPU-01 instances to preserve their single-core architectural behaviour, shared stages to expose the same data image to both requesters, one-port stages to report loser wait under contention, and the banked stage to count parallel service only when the two addresses map to different banks.

= Running the executable model

The CLI now exposes one multicpu stage directly:

```text
dls_cli run-multicpu PROJECT STAGE CORE0.asm CORE1.asm
```

The command prints architectural state and the system counters defined above. At this point the repository has the multicpu execution interface and CLI, but the focused checked-in program pairs are introduced by the following feature commits.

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
