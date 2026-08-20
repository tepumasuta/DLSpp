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
