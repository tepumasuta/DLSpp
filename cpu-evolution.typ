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

#let k-canvas(body, height: 42mm) = block(
  width: 100%,
  height: height,
  breakable: false,
  clip: true,
  inset: 0pt,
  body,
)

#let k-at(x, y, body) = place(top + left, dx: x, dy: y, body)

#let k-stroke(x, y, dx, dy, paint: k-ink, thickness: 0.72pt) = k-at(
  x,
  y,
  line(
    end: (dx, dy),
    stroke: (paint: paint, thickness: thickness, cap: "round"),
  ),
)

#let k-line(x, y, dx, dy, paint: k-ink, thickness: 0.72pt) = {
  k-stroke(x, y, dx, dy, paint: paint, thickness: thickness)
  k-stroke(x + 0.10mm, y - 0.08mm, dx - 0.13mm, dy + 0.06mm, paint: paint, thickness: 0.20pt)
  k-stroke(x - 0.07mm, y + 0.09mm, dx + 0.09mm, dy - 0.04mm, paint: paint, thickness: 0.15pt)
}

#let k-arrow(x, y, dx, paint: k-blue, thickness: 0.72pt) = {
  k-line(x, y, dx, 0mm, paint: paint, thickness: thickness)
  k-line(x + dx, y, -2.2mm, -1.15mm, paint: paint, thickness: thickness)
  k-line(x + dx, y, -2.2mm, 1.15mm, paint: paint, thickness: thickness)
}

#let k-box(x, y, w, h, label, paint: k-ink, label-color: k-blue, dim: false) = {
  let edge = if dim { k-ghost } else { paint }
  let letters = if dim { k-ghost } else { label-color }
  k-at(x, y, rect(width: w, height: h, fill: k-paper, stroke: none, inset: 0pt))
  k-line(x + 0.15mm, y + 0.08mm, w - 0.32mm, -0.05mm, paint: edge)
  k-line(x + w - 0.11mm, y + 0.12mm, 0.05mm, h - 0.27mm, paint: edge)
  k-line(x + w - 0.08mm, y + h - 0.11mm, -w + 0.27mm, 0.08mm, paint: edge)
  k-line(x + 0.10mm, y + h - 0.08mm, -0.04mm, -h + 0.22mm, paint: edge)
  k-at(
    x,
    y,
    rect(
      width: w,
      height: h,
      fill: none,
      stroke: none,
      inset: 0pt,
      align(center + horizon, rotate(-0.35deg, text(size: 8pt, fill: letters, label))),
    ),
  )
}

#let k-dash-edge(x, y, dx, dy, paint: k-red) = {
  k-at(x, y, line(end: (dx, dy), stroke: (paint: paint, thickness: 0.55pt, dash: "dashed", cap: "round")))
  k-at(x + 0.10mm, y - 0.06mm, line(end: (dx - 0.12mm, dy + 0.05mm), stroke: (paint: paint, thickness: 0.16pt, dash: "dashed", cap: "round")))
}

#let k-dashed(x, y, w, h, paint: k-red) = {
  k-dash-edge(x, y, w, 0mm, paint: paint)
  k-dash-edge(x + w, y, 0mm, h, paint: paint)
  k-dash-edge(x + w, y + h, -w, 0mm, paint: paint)
  k-dash-edge(x, y + h, 0mm, -h, paint: paint)
}

#let k-note(x, y, body, angle: 0deg, paint: k-red) = k-at(
  x,
  y,
  rotate(angle, text(size: 7.5pt, fill: paint, body)),
)

#let k-improvement(problem, gain, cost) = [
  #text(weight: "bold", fill: k-blue)[Why the next architecture exists.]

  #text(weight: "bold", fill: k-red)[Previous limitation.] #problem

  #text(weight: "bold", fill: k-green)[What improves.] #gain

  #text(weight: "bold", fill: k-amber)[Cost / trade-off.] #cost
]

#let k-workload-table(
  previous-stage, current-stage,
  good-probe, good-before, good-after, good-change, good-note,
  bad-probe, bad-before, bad-after, bad-change, bad-note,
  whole-before, whole-after, whole-change, whole-note,
) = block(
  width: 100%,
  breakable: false,
  [
    #set text(size: 8.5pt)
    #set par(justify: false)
    #table(
      columns: (auto, 1.15fr, auto, auto, auto, 1.65fr),
      inset: (x: 4pt, y: 3.5pt),
      align: (left, left, center, center, center, left),
      stroke: (paint: k-ghost, thickness: 0.35pt),
      table.header(
        [#text(size: 8pt, weight: "bold")[Case]],
        [#text(size: 8pt, weight: "bold")[Probe]],
        [#text(size: 8pt, weight: "bold")[#previous-stage]],
        [#text(size: 8pt, weight: "bold")[#current-stage]],
        [#text(size: 8pt, weight: "bold")[Change]],
        [#text(size: 8pt, weight: "bold")[What it exposes]],
      ),
      [#text(size: 8pt, weight: "bold", fill: k-green)[GOOD]],
      [#good-probe],
      [#good-before],
      [#good-after],
      [#text(weight: "bold", fill: k-green)[#good-change]],
      [#good-note],
      [#text(size: 8pt, weight: "bold", fill: k-red)[LIMIT]],
      [#bad-probe],
      [#bad-before],
      [#bad-after],
      [#text(weight: "bold", fill: k-red)[#bad-change]],
      [#bad-note],
      [#text(size: 8pt, weight: "bold", fill: k-blue)[FULL]],
      [10,974 retired instructions],
      [#whole-before],
      [#whole-after],
      [#text(weight: "bold", fill: k-blue)[#whole-change]],
      [#whole-note],
    )
  ],
)

#align(center)[
  #text(size: 20pt, weight: "bold")[From NAND to Speculative Out-of-Order Execution]
  #v(5pt)
  #text(size: 12pt)[A mathematical construction of the CPU sequence and its microarchitectures]
]

#v(10pt)

This document builds the processor bottom-up. It starts with signal behaviour and NAND, derives the combinational and sequential blocks needed for storage and arithmetic, defines the machine visible to software through its ISA, and then changes the microarchitecture one mechanism at a time. The benchmark programs are part of the argument: each favourable and unfavourable case is chosen to expose the limitation addressed by the next architecture.

= Signal and net algebra

== Four observable states

The signal model uses exactly four observable per-bit states:

$L = {0, 1, D, C}$,

where

- $0$ is a stable known low drive;
- $1$ is a stable known high drive;
- $D$ is disconnected: no active driver contributes to the net;
- $C$ is contention or explicitly diagnosed electrical instability.

There is no ordinary runtime `Unknown` state. Sequential circuits are deterministically power-on initialized. If a feedback network nevertheless fails to settle, the affected signal is projected to $C$ rather than introducing a fifth value.

== Electrical resolution

A bit is represented internally by the pair

$h = (l,h) in {0,1}^2$,

where $l=1$ means at least one active low driver is present and $h=1$ means at least one active high driver is present.

Electrical resolution is componentwise Boolean join:

$(l,h) union.sq (l',h') = (l or l', h or h').$

Thus

$D = (0,0),$

$0 = (1,0),$

$1 = (0,1),$

$C = (1,1).$

Therefore

$x union.sq D = x,$

$x union.sq y = y union.sq x,$

$(x union.sq y) union.sq z = x union.sq (y union.sq z),$

and

$x union.sq x = x.$

So electrical resolution is a commutative idempotent monoid, equivalently a finite join-semilattice.

For a width-$n$ bus the carrier is $L^n$ and resolution is componentwise:

$(X union.sq Y)_i = X_i union.sq Y_i.$

== Boolean operations are not electrical resolution

Electrical resolution and Boolean OR are distinct. In binary logic

$0 or 1 = 1,$

but two active drivers producing $0$ and $1$ resolve to contention:

$0 union.sq 1 = C.$

Boolean NOT, AND, OR, and XOR are evaluated as logic operations, while electrical resolution remains the distinct join operation $union.sq$.

Disconnected values remain disconnected under ordinary Boolean evaluation because no Boolean value is present. Contention behaves as the set of both binary possibilities. Hence useful controlling-value reductions include

$0 and C = 0,$

$1 or C = 1,$

while

$1 and C = C,$

$0 or C = C,$

$C xor 1 = C.$

== Deterministic power-on and feedback

Gate-level storage such as the NAND latch has more than one stable state when no reset value is specified. A deterministic power-on seed is supplied before fixed-point settling. The seed is an initial condition, not a fifth logic value.

During settling, changed child drives are propagated to nets immediately before the next child is evaluated. This deterministic Gauss-Seidel-style propagation allows cross-coupled NAND storage to settle reproducibly instead of synchronously flipping both sides forever.

For the three-phase controller the chosen initial state is

$("FETCH", "DECODE", "EXECUTE") = (1,0,0).$

Successive rising clock edges then produce

$(1,0,0) arrow.r (0,1,0) arrow.r (0,0,1) arrow.r (1,0,0) arrow.r dots.$

= Gate construction

== NAND as the primitive

The foundation is

$a arrow.t b := not(a and b).$

The primitive `NAND` chip realizes the Sheffer stroke $arrow.t$. It is functionally complete, and the explorable circuit library constructs the following operations from it.


#align(center)[
#k-canvas(height: 43mm)[
  #k-note(6mm, 2mm, [same primitive, progressively hidden], angle: -2deg)
  #k-box(5mm, 13mm, 23mm, 14mm, [NAND])
  #k-box(46mm, 13mm, 23mm, 14mm, [NOT])
  #k-box(87mm, 13mm, 23mm, 14mm, [AND])
  #k-box(128mm, 13mm, 23mm, 14mm, [MUX])
  #k-arrow(29mm, 20mm, 15mm, paint: k-blue)
  #k-arrow(70mm, 20mm, 15mm, paint: k-blue)
  #k-arrow(111mm, 20mm, 15mm, paint: k-blue)
  #k-dashed(2mm, 8mm, 111mm, 24mm)
  #k-note(117mm, 32mm, [abstraction keeps the circuit underneath], angle: 1deg, paint: k-blue)
]
]

== NOT

Tie both NAND inputs together:

$not a = a arrow.t a.$

== AND

Invert the NAND output:

$a and b = (a arrow.t b) arrow.t (a arrow.t b).$

== OR

By De Morgan,

$a or b = (a arrow.t a) arrow.t (b arrow.t b)$

and therefore can be constructed entirely from NAND.

== XOR

A useful NAND decomposition introduces

$t = a arrow.t b,$

$p = a arrow.t t,$

$q = b arrow.t t,$

then

$a xor b = p arrow.t q.$

= Selection and decoding

== One-bit multiplexer

For selector $s$,

$"MUX"(s,a,b) = (not s and a) or (s and b).$

The selector is therefore not a mysterious component: it is a Boolean function built from gates.

== Width-$n$ multiplexer

For buses $A,B in cal(B)^n$,

$"MUX"_n(s,A,B)_i = "MUX"(s,A_i,B_i)$

for $i=0,...,n-1$.

Thus the bus multiplexer is a product of one-bit multiplexers.

== Equality

For one bit,

$"EQ"(a,b) = not(a xor b).$

For $n$ bits,

$"EQ"_n(A,B) = product_(i=0)^(n-1) not(A_i xor B_i),$

where the product denotes Boolean conjunction.

== Decoder

For a two-bit address $(a_1,a_0)$, a one-hot decoder is

$d_0 = not a_1 and not a_0,$

$d_1 = not a_1 and a_0,$

$d_2 = a_1 and not a_0,$

$d_3 = a_1 and a_0.$

Exactly one $d_i$ is high for a known binary address.

= Arithmetic

== Half adder

$s = a xor b,$

$c = a and b.$

== Full adder

Let $c_i$ be the input carry. Define

$p_i = a_i xor b_i,$

$s_i = p_i xor c_i,$

$c_(i+1) = (a_i and b_i) or (c_i and p_i).$

Equivalently,

$a_i + b_i + c_i = s_i + 2 c_(i+1)$

as an equality over integers.

== Ripple-carry addition

For $n$ bits set $c_0=0$ and apply the full-adder recurrence for $i=0,...,n-1$.

Then

$S = (A+B) mod 2^n$

and $c_n$ is the carry-out. `ADD4` and `ADD8` are therefore the same construction at different widths, not unrelated primitives.

== Incrementer

An incrementer is the special case

$"INC"_n(A) = (A+1) mod 2^n.$

It can be built from the same carry recurrence with the initial carry set to one and the second operand zero.

= Sequential state

== D latch

An enabled latch has next-state equation

$Q^+ = cases(D "if" "EN"=1, Q "if" "EN"=0).$

The important transition from combinational to sequential circuits is the appearance of $Q$ on the right-hand side of the next-state relation.

== Edge-triggered D flip-flop

At a rising clock edge,

$Q(t^+) = D(t).$

Between active edges the stored state is unchanged.


#align(center)[
#k-canvas(height: 52mm)[
  #k-note(4mm, 4mm, [transparent here], angle: -2deg, paint: k-blue)
  #k-box(18mm, 10mm, 34mm, 19mm, [D latch])
  #k-box(92mm, 10mm, 34mm, 19mm, [D latch])
  #k-arrow(3mm, 19.5mm, 13mm, paint: k-blue)
  #k-arrow(53mm, 19.5mm, 37mm, paint: k-blue)
  #k-arrow(127mm, 19.5mm, 22mm, paint: k-blue)
  #k-note(1mm, 16mm, [D], paint: k-blue)
  #k-note(151mm, 16mm, [Q], paint: k-blue)
  #k-dashed(13mm, 6mm, 118mm, 27mm)
  #k-note(98mm, 5mm, [opposite clock phases], angle: 1deg)

  #k-note(4mm, 39mm, [CLK], paint: k-blue)
  #k-line(20mm, 43mm, 10mm, 0mm, paint: k-blue, thickness: 1.05pt)
  #k-line(30mm, 43mm, 0mm, -8mm, paint: k-blue, thickness: 1.05pt)
  #k-line(30mm, 35mm, 13mm, 0mm, paint: k-blue, thickness: 1.05pt)
  #k-line(43mm, 35mm, 0mm, 8mm, paint: k-blue, thickness: 1.05pt)
  #k-line(43mm, 43mm, 13mm, 0mm, paint: k-blue, thickness: 1.05pt)
  #k-line(56mm, 43mm, 0mm, -8mm, paint: k-blue, thickness: 1.05pt)
  #k-line(56mm, 35mm, 13mm, 0mm, paint: k-blue, thickness: 1.05pt)
  #k-line(69mm, 35mm, 0mm, 8mm, paint: k-blue, thickness: 1.05pt)
  #k-line(69mm, 43mm, 18mm, 0mm, paint: k-blue, thickness: 1.05pt)
  #k-note(90mm, 39mm, [time], paint: k-blue, angle: 1deg)
  #k-arrow(105mm, 43mm, 18mm, paint: k-blue, thickness: 0.55pt)
]
]

== Register

For a width-$n$ register with store enable $W$,

$Q^+ = cases(D "if" W=1 " at the active edge", Q "otherwise").$

The register is the Cartesian product of $n$ one-bit storage elements sharing clock/control.

== Fixed capacitor RAM

Data memory is fixed across the sixteen CPU architectures built so far. It is not a cache and does not gain banks, row-hit optimizations, or another memory hierarchy as the CPU changes.

The primitive storage element is an idealized charged capacitor. For one bit, let $q in cal(B)$ denote the stored charge and let $W$ be the write-select signal. Its idealized state law is

$q^+ = cases(D "if" W=1, q "otherwise").$

`E-CAPCELL1` adds a word-line select and read gate around that capacitor. Four identical cells form `E-CAPWORD4`. Two four-bit words form one `E-CAPBYTE8`; sixteen bytes form `E-CAPROW16X8`; sixteen such rows form the external `E-CAP-DATA-RAM256X8`. The small `E-RAM4X4` remains as a compact foundation example, while the actual CPU boards use the full 256-byte hierarchy. Thus the storage hierarchy is

`CAPACITOR` $arrow.r$ `E-CAPCELL1` $arrow.r$ `E-CAPWORD4` $arrow.r$ `E-CAPBYTE8` $arrow.r$ `E-CAPROW16X8` $arrow.r$ `E-CAP-DATA-RAM256X8`.

The full array contains

$16 times 16 times 2 times 4 = 2048$

primitive capacitor storage bits, exactly $256 times 8$ bits.

For four words $R_0,...,R_3 in cal(B)^4$, address $a in {0,1,2,3}$, write enable $"WE"$, and data $D$:

$R_i^+ = cases(D "if" "WE"=1 and i=a " at the active write phase", R_i "otherwise").$

Only the selected row drives the shared read bus, so

$Y = R_a.$

The capacitor model ignores leakage and refresh. CPU time still models the access as slow and blocking. Every real RAM access uses the same six service phases:

```text
PRECHARGE -> WORDLINE / CHARGE SHARE -> SENSE -> RESTORE -> TRANSFER -> CLOSE
```

There is one data-memory port. Repeating the same address is not a cache hit and is not a row-buffer hit; it costs the same six service cycles again. Keeping memory fixed separates changes in CPU organization from changes in the memory technology itself.

Crucially, data RAM is not hidden inside the CPU model. Every `BOARD-01` through `BOARD-16` has the same three persistent top-level objects:

```text
CAP PROGRAM MEMORY  <->  CPU  <->  CAP DATA RAM
```

The data-memory side has an explicit physical interface:

```text
CPU.RAM_ADDR   ->  CAP-RAM.ADDR
CPU.RAM_WDATA  ->  CAP-RAM.DIN
CPU.RAM_WE     ->  CAP-RAM.WE
CPU.RAM_RDATA  <-  CAP-RAM.DOUT
BOARD.CLOCK    ->  CAP-RAM.CLK
```

The assembler exposes data memory directly. A data object can be initialized with `.data`, and the ISA includes the address, load, and store operations used throughout the bundled programs:

```asm
.data X 20 41

MAR_I X       ; MAR <- address X
RAM>A         ; A <- M[MAR]
ADDI 1
A>RAM         ; M[MAR] <- A

LDI_B 7
B>RAM         ; M[MAR] <- B
RAM>B         ; B <- M[MAR]
A>MAR         ; MAR <- A
ST_I 69       ; M[MAR] <- 69
```

#align(center)[
#k-canvas(height: 68mm)[
  #k-note(2mm, 5mm, [same primitive memory for every CPU], angle: -2deg, paint: k-blue)
  #k-box(4mm, 17mm, 22mm, 30mm, [DEC2])
  #k-box(43mm, 8mm, 39mm, 11mm, [CAP WORD 0])
  #k-box(43mm, 22mm, 39mm, 11mm, [CAP WORD 1])
  #k-box(43mm, 36mm, 39mm, 11mm, [CAP WORD 2])
  #k-box(43mm, 50mm, 39mm, 11mm, [CAP WORD 3])
  #k-note(92mm, 8mm, [each word = four capacitor cells], angle: 1deg, paint: k-blue)
  #k-line(82mm, 13.5mm, 37mm, 0mm, paint: k-blue)
  #k-line(82mm, 27.5mm, 37mm, -14mm, paint: k-blue)
  #k-line(82mm, 41.5mm, 37mm, -28mm, paint: k-blue)
  #k-line(82mm, 55.5mm, 37mm, -42mm, paint: k-blue)
  #k-arrow(119mm, 13.5mm, 27mm, paint: k-blue)
  #k-note(121mm, 18mm, [shared sensed read bus], angle: -1deg)
  #k-dashed(39mm, 4mm, 47mm, 61mm)
]
]

== Capacitor program memory and the first instruction cache

The program image lives in dynamic capacitor storage throughout the ladder. The CPU never writes this store while a program is running, so its architectural interface is ROM-like even though the physical teaching cells are volatile capacitor bits loaded before execution.

Architectures 1--4 connect directly to `E-CAP-PROGRAM-ROM`. A program-store read has a six-cycle DRAM-like service latency:

```text
CPU.ROM_ADDR  ->  DRAM-ROM.ADDR
CPU.INSTR     <-  DRAM-ROM.INSTR      after 6 cycles
```

This delay matters because the drawn capacitor store must not become an instantaneous array merely because the C++ execution model can index an array directly.

Architecture 5 isolates the instruction-memory change before any CPU overlap is introduced. Its core keeps the architecture-4 sequential microcoded execution contract, but `BOARD-05` replaces the direct program-memory package with `E-CACHED-PROGRAM-ROM`. Architectures 6--16 inherit exactly the same cached instruction path:

```text
                              miss / refill
CPU.ROM_ADDR -> SRAM I$ --------------------> capacitor DRAM ROM
CPU.INSTR    <- SRAM I$ <-------------------- four-word line
```

The cache is direct-mapped with four SRAM lines and four instruction words per line. For address $a$,

$"offset"(a)=a mod 4,$
$"line"(a)=floor(a/4),$
$"index"(a)="line"(a) mod 4,$
$"tag"(a)=floor("line"(a)/4).$

A valid matching tag is a cache hit. A miss refills the containing four-word line from capacitor memory. The model charges six cycles for the first dynamic-memory word and one additional cycle for each following burst word, hence

$L_("refill") = 6 + (4-1) = 9.$

An SRAM hit adds no multi-cycle memory service in this teaching timing model. This does not mean SRAM is physically zero-delay; it means its access fits inside the Fetch stage's clock period, while a capacitor-store refill does not.

The backing technology does not change at architecture 5: instructions still live in the same capacitor program store. The new SRAM merely keeps recently fetched lines near the CPU. Cold misses, conflict misses, and wrong-path fetches therefore remain observable.

The small explorable `E-CAP-PROGRAM-ROM` hierarchy still exposes capacitor word cells directly. `E-SRAM-ICACHE` exposes the static data words, tags, and valid bits. `E-CACHED-PROGRAM-ROM` composes the two so semantic zoom shows the same hierarchy that the executable timing model uses.

The `E-MICROCODE-ROM` inside architecture 4 is a separate control-store object. It remains a gate-coded control table and is unrelated to the external capacitor program image.

= ALU

The ALU computes several functions in parallel and selects one result. For a two-bit operation code $o$:

$"ALU"_o(A,B) = cases(
  A and B "if" o=00,
  A or B "if" o=01,
  A xor B "if" o=10,
  (A+B) mod 16 "if" o=11,
)$

This is a useful architectural pattern: computation can be spatially parallel while selection determines which result becomes architecturally visible.

= The architectural machine

The larger CPU sequence uses an 8-bit data path and 16-bit instruction words. Let

$I = "opcode" dot 2^8 + "operand",$

with both fields eight bits wide.

A simplified architectural state is

$S = ("PC",A,B,"MAR",M,Z,C,D,H),$

where

- $"PC" in {0,...,255}$ is the program counter;
- $A,B in {0,...,255}$ are registers;
- $"MAR" in {0,...,255}$ is the RAM address register;
- $M : {0,...,255} arrow.r {0,...,255}$ is data memory;
- $Z,C$ are zero/carry flags;
- $D$ is the display state;
- $H$ records halt.

Each ISA instruction denotes a partial/total transition

$T_I : S arrow.r S.$

The correctness requirement applies to implementations 1--6 and 8--16: they should induce the same ISA-visible sequence of retired state transitions even when their internal ordering differs. Architecture 7 is excluded because its five-stage pipeline has no RAW-hazard handling.

= Instruction set architecture

The compact architectural state above is extended below to the complete ISA-visible state used throughout the architecture ladder.

== Complete architectural state

Let

$ "Byte" = {0,1,...,255} $

and

$ "Word" = {0,1,...,65535}. $

The complete ISA-visible state is

$ S = ("PC", "IR", A, B, "MAR", D_r, Z, N, C, H, M, X), $

where

- $"PC" in "Byte"$ is the program counter;
- $"IR" in "Word"$ is the most recently architecturally processed instruction word;
- $A,B,"MAR",D_r in "Byte"$ are the two data registers, the data-memory address register, and the display-data register;
- $Z,N,C,H in cal(B)$ are zero, negative, carry/borrow, and halt state;
- $M : "Byte" arrow.r "Byte"$ is the 256-byte data memory;
- $X : {0,...,15} times {0,...,15} arrow.r cal(B)$ is the 16 by 16 display.

Program memory is a separate read-only architectural image during execution,

$ P : "Byte" arrow.r "Word". $

The program image is backed by the fixed capacitor program store described above; $P$ is the ISA-level mapping, not a claim that fetch bypasses the stored charges.

The instruction encoding is exactly

$ I = 2^8 o + a, $

where $o in "Byte"$ is the opcode and $a in "Byte"$ is the operand. Thus the upper eight bits select the operation and the lower eight bits are the immediate/target operand.

Every instruction starts with the sequential successor

$ "next" = ("PC" + 1) mod 256 $

and may replace it for control flow.

== Assembly spelling and canonical operation names

Assembly source may use concise aliases. The assembler canonicalizes case and treats hyphens as underscores before lookup. The aliases used by the demonstration correspond to the operation names above as follows:

```text
LDI / LDI_A       -> LDI A
LDI_B             -> LDI B
MAR_I             -> LDI MAR
ST_I              -> I>RAM
RAM>A / LD_A      -> RAM>A
RAM>B / LD_B      -> RAM>B
A>RAM / ST_A      -> A>RAM
B>RAM / ST_B      -> B>RAM
A>MAR / MAR_A     -> A>MAR
A>B / MOV_A_B     -> A>B
B>A / MOV_B_A     -> B>A
A>DISP / DISP_A   -> A>DISP
B>DISP / DISP_B   -> B>DISP
```

The assembler also accepts long underscore-separated names such as `JUMP_IF_ZERO`, `BITWISE_AND_CONST`, and `A_TO_RAM_ADDRESS`. These are source-language aliases only; they all encode one of the same 29 opcode values specified below.

== Flag function

For an integer-wide intermediate $w$ and its low byte

$ r = w mod 256, $

the ISA defines

$ Z(r) = cases(1 "if" r=0, 0 "otherwise"), $

$ N(r) = cases(1 "if" (r and 128) != 0, 0 "otherwise"). $

For addition and left shift,

$ C(w) = cases(1 "if" w >= 256, 0 "otherwise"). $

Subtraction is unsigned byte subtraction before reduction modulo 256. Consequently the carry bit acts as a borrow indication:

$ C_("sub")(x,y) = cases(1 "if" x<y, 0 "otherwise"). $

The compare instructions update $Z,N,C$ from the subtraction result but do not write $A$.

== Complete instruction transition relation

The following cases define the operations of the ISA. In every case, state components not explicitly mentioned remain unchanged.

=== Arithmetic and comparison

`ADD` reads $A,B$ and computes

$ w=A+B, quad A' = w mod 256, quad (Z',N',C')=(Z(A'),N(A'),C(w)). $

`ADDI a` reads $A$ and computes the same equations with $B$ replaced by the immediate $a$.

`SUB` reads $A,B$ and computes

$ A'=(A-B) mod 256, $

$ Z'=cases(1 "if" A'=0, 0 "otherwise"), $

$ N'=cases(1 "if" (A' and 128)!=0, 0 "otherwise"), $

$ C'=cases(1 "if" A<B, 0 "otherwise"). $

`SUBI a` replaces $B$ by $a$ in those equations.

`CMP` leaves $A$ unchanged and sets the flags from

$ r=(A-B) mod 256, $

$ Z'=cases(1 "if" r=0, 0 "otherwise"), quad
  N'=cases(1 "if" (r and 128)!=0, 0 "otherwise"), quad
  C'=cases(1 "if" A<B, 0 "otherwise"). $

`CMPI a` replaces $B$ by $a$.

`SHL` computes

$ w=2A, quad A'=w mod 256, $

$ (Z',N')=(Z(A'),N(A')), quad C'=cases(1 "if" A>=128, 0 "otherwise"). $

=== Bitwise operations

`AND` computes

$ A'=A and B $

and sets $Z,N$ from $A'$ with $C'=0$.

`ANDI a` computes $A'=A and a$ with the same flag rule.

`OR` computes

$ A'=A or B $

and sets $Z,N$ from $A'$ with $C'=0$.

`ORI a` computes $A'=A or a$ with the same flag rule.

=== Control flow

`JMP a` sets

$ "PC"'=a. $

`JZ a` sets

$ "PC"'=cases(a "if" Z=1, ("PC"+1) mod 256 "otherwise"). $

`JNZ a` sets

$ "PC"'=cases(a "if" Z=0, ("PC"+1) mod 256 "otherwise"). $

=== Register transfers

`LDI A, a` sets $A'=a$.

`B>A` sets $A'=B$.

`LDI B, a` sets $B'=a$.

`A>B` sets $B'=A$.

`A>MAR` sets $"MAR"'=A$.

`LDI MAR, a` sets $"MAR"'=a$.

`A>DISP` sets $D_r'=A$.

`B>DISP` sets $D_r'=B$.

These transfer instructions do not update the arithmetic flags.

=== Data-memory operations

`RAM>A` reads the current address register and produces

$ A'=M["MAR"]. $

`RAM>B` produces

$ B'=M["MAR"]. $

`I>RAM a` stores the immediate value:

$ M'["MAR"] = a. $

`A>RAM` stores

$ M'["MAR"] = A, $

and `B>RAM` stores

$ M'["MAR"] = B. $

Only the selected byte changes; for $j!="MAR"$, $M'[j]=M[j]$.

=== Display and halt

`PIXEL` addresses the display with the low nibbles of $A$ and $B$:

$ x=A mod 16, quad y=B mod 16, $

and writes

$ X'(x,y)=cases(1 "if" D_r != 0, 0 "otherwise"). $

`HALT` sets $H'=1$ and holds the program counter at the address of the halt instruction.

This explicit transition relation is the architectural contract. Pipeline stages, queues, physical registers, prediction, and out-of-order execution may alter *when* the effects are computed, but a correct implementation must expose the same ordered effects.

= Dependency resources used by the pipeline and rename logic

Pipeline and rename logic reason about dependencies through two five-bit masks over the logical resource set

$ cal(R)={A,B,"MAR",F,D_r}, $

where $F$ denotes the packed flags $(Z,N,C)$.

For an instruction $I$, write $"Read"(I) subset.eq cal(R)$ and $"Write"(I) subset.eq cal(R)$. A RAW dependency from older in-flight instruction $p$ to younger instruction $q$ exists exactly when

$ "Write"(p) inter "Read"(q) != emptyset. $

The dependency masks are:

- `ADD`: read ${A,B}$; write ${A,F}$.
- `ADDI`: read ${A}$; write ${A,F}$.
- `SUB`: read ${A,B}$; write ${A,F}$.
- `SUBI`: read ${A}$; write ${A,F}$.
- `CMP`: read ${A,B}$; write ${F}$.
- `CMPI`: read ${A}$; write ${F}$.
- `SHL`: read ${A}$; write ${A,F}$.
- `AND`: read ${A,B}$; write ${A,F}$.
- `ANDI`: read ${A}$; write ${A,F}$.
- `OR`: read ${A,B}$; write ${A,F}$.
- `ORI`: read ${A}$; write ${A,F}$.
- `JMP`: read $emptyset$; write $emptyset$ in this logical-register mask.
- `JZ`, `JNZ`: read ${F}$; write $emptyset$.
- `LDI A`: read $emptyset$; write ${A}$.
- `RAM>A`: read ${"MAR"}$; write ${A}$.
- `B>A`: read ${B}$; write ${A}$.
- `LDI B`: read $emptyset$; write ${B}$.
- `RAM>B`: read ${"MAR"}$; write ${B}$.
- `A>B`: read ${A}$; write ${B}$.
- `A>MAR`: read ${A}$; write ${"MAR"}$.
- `LDI MAR`: read $emptyset$; write ${"MAR"}$.
- `I>RAM`: read ${"MAR"}$; write $emptyset$ in this mask.
- `A>RAM`: read ${A,"MAR"}$; write $emptyset$ in this mask.
- `B>RAM`: read ${B,"MAR"}$; write $emptyset$ in this mask.
- `A>DISP`: read ${A}$; write ${D_r}$.
- `B>DISP`: read ${B}$; write ${D_r}$.
- `PIXEL`: read ${A,B,D_r}$; write $emptyset$ in this mask.
- `HALT`: read $emptyset$; write $emptyset$.

Memory and display side effects are ordered separately from these five register-like resources. This is important: a zero register-mask overlap does not by itself authorize arbitrary reordering of loads, stores, or display writes.

== In-flight instruction state

For speculative execution, an in-flight instruction entry can be written as

$ tau=(s,p,I,p_("pred"),R,W,O,E,U,P_s,P_d,P_("stale"),Q), $

where

- $s$ is a monotonically increasing serial number;
- $p$ is the fetch address;
- $I$ is the encoded instruction;
- $p_("pred")$ is the predicted next PC;
- $R,W$ are the read/write masks;
- $O$ contains latched architectural or physical operands;
- $E$ is the not-yet-committed effect record;
- $U$ records current µop index/count/name;
- $P_s,P_d,P_("stale")$ are source, fresh destination, and superseded physical tags;
- $Q$ is an optional rename checkpoint for branches.

Keeping the effect $E$ separate from the architectural state is what allows later architectures to compute speculatively and commit later.

= Architecture evolution: mechanism, contract, and measured workloads

Each architecture is described in one place: the hardware change, its execution contract, favourable and unfavourable assembly workloads, measured behaviour, and the bottleneck that motivates the next stage.

The ladder is cumulative except where a subsection explicitly says that a representation is replaced. The ISA-visible program and the two external memories remain fixed. The ISA-visible instruction image and data image remain fixed, but the instruction access path changes once at architecture 5, before pipelining changes the CPU core:

```text
01--04   CAP PROGRAM MEMORY  <->  CPU  <->  CAP DATA RAM
05--16   CAP PROGRAM MEMORY  <->  SRAM I$  <->  CPU  <->  CAP DATA RAM
```

The data RAM is always the same one-port 256 x 8 capacitor store. Every physical data-memory read or write occupies six CPU service cycles:

```text
PRECHARGE -> WORDLINE / CHARGE SHARE -> SENSE -> RESTORE -> TRANSFER -> CLOSE
```

There is no cache, same-address hit, row-buffer shortcut, or memory hierarchy that becomes faster with later CPUs. Stage 15/16 store-to-load forwarding may avoid issuing a RAM request because the requested value is already inside the CPU; it does not shorten a RAM transaction.

Program-memory timing is no longer idealized away. Architectures 1--4 pay the six-cycle capacitor-ROM read directly. Architecture 5 changes only that access path: the same sequential microcoded CPU fetches through the SRAM instruction cache and pays a nine-cycle four-word refill on a miss. Architectures 6--16 retain the same cache, so the next transition can measure three-stage overlap without also changing instruction-memory technology.

For stages 2--4 another qualification matters: the measurements count CPU cycles but do not derive a maximum clock frequency from gate propagation delays. A stage introduced to shorten or regularize a critical path can therefore show more cycles without implying a slower physical implementation. Stage 7 is incorrect on dependent programs, so its cycle count is meaningful only when the final architectural state is also correct.

The focused assembly programs are checked into `examples/cpu-evolution/benchmarks/`. The same program is deliberately reused at several transitions: changing only the architecture makes it possible to attribute a changed counter or final state to the mechanism being introduced rather than to a changed instruction stream.

== Benchmark programs

The short identifiers used in the comparison tables refer to concrete executable programs, not abstract workload classes. The third column states what the program does at ISA level; the fourth states the dynamic pattern it creates and therefore why it is useful as a probe.

#block(width: 100%)[
#set text(size: 8.5pt)
#set par(justify: false)
#table(
  columns: (auto, auto, 1fr, 1.2fr),
  inset: (x: 4pt, y: 3pt),
  stroke: (paint: k-ghost, thickness: 0.35pt),
  table.header(
    [#text(weight: "bold", fill: k-blue)[ID]],
    [#text(weight: "bold")[Program]],
    [#text(weight: "bold")[What it executes]],
    [#text(weight: "bold")[Why it is a useful probe]],
  ),
  [B01], [`01_alu_dependency_chain.asm`], [Loads 1 into A, performs five dependent immediate increments, copies A to B, then adds B back into A.], [One uninterrupted RAW dependency chain with no data-memory traffic. It isolates operand availability, interlocks, forwarding, and pipeline overlap.],
  [B02], [`02_load_use_serial.asm`], [Loads the same RAM byte three times and consumes every loaded value immediately in arithmetic.], [Each load is followed by a true consumer before independent work can hide the latency. It exposes load-use stalls and the fact that forwarding cannot produce a value before RAM does.],
  [B03], [`03_memory_bound_same_address.asm`], [Sets MAR once, performs eight reads of the same byte into A and B, then adds the two registers.], [All eight reads are real six-cycle capacitor-RAM transactions; repeated address does not create a data-cache hit. It is the common serialized-memory lower bound.],
  [B04], [`04_memory_with_independent_work.asm`], [Starts a load into A, places a dependent ADDI behind it, then provides younger B/MAR/store work that does not depend on the loaded value.], [An in-order scheduler is blocked by the dependent ADDI while useful younger operations are ready. It exposes whether out-of-order issue can step around the blocked instruction.],
  [B05], [`05_predictable_branch.asm`], [Counts A from 0 to 24 with a small ADDI/CMPI/JNZ loop and then halts.], [The loop repeatedly executes one tiny instruction footprint and its branch is taken almost every iteration. It simultaneously provides strong instruction locality and an easy branch-prediction history.],
  [B06], [`06_alternating_branch.asm`], [Counts down while testing parity; one conditional branch repeatedly changes taken/not-taken behaviour before the loop branch returns to the top.], [The alternating local history is difficult for a two-bit predictor. It distinguishes predictor benefit on stable history from behaviour on a less regular branch stream.],
  [B07], [`07_two_wide_mixed.asm`], [Mixes adjacent independent register initializations with immediately dependent arithmetic operations.], [Some neighbouring instructions can issue together while others cannot. It exposes useful instruction-level parallelism without pretending that a two-wide machine can sustain an ideal 2x rate.],
  [B08], [`08_store_load_forward.asm`], [Stores 69 to address 42, immediately loads the same address into B, then consumes the loaded value in ADD.], [The younger load asks for a value already carried by the older store. It directly tests LSQ store-to-load forwarding and whether a second RAM transaction can be avoided.],
  [B09], [`09_memory_branch_mix.asm`], [Initializes a RAM counter, repeatedly loads, increments, stores, performs ALU work, compares, and branches until the counter reaches 12.], [One short program exercises memory, load-use dependence, ALU work, stores, and a predictable loop. It is useful when the mechanism concerns control complexity or interaction between several existing features.],
  [B10], [`10_independent_no_hazard.asm`], [Initializes A, B, and MAR and then halts; no younger instruction reads a value produced by an older one.], [The dependency-free prefix is the positive control for the naive five-stage pipeline: if this program fails, the pipeline is wrong even without data hazards.],
  [B11], [`11_rename_waw.asm`], [Writes A twice, writes B, then performs ADD using the newest architectural values.], [The two writes to A create a WAW name dependence even though distinct physical destinations can represent them independently. It isolates what register renaming removes.],
  [B12], [`12_rob_precise_halt.asm`], [Starts a slow load, executes HALT, then places younger writes to A and B after HALT.], [The younger instructions can exist in flight while the older HALT approaches retirement, but they must never become architectural state. It tests precise ordered visibility rather than throughput.],
  [B13], [`13_icache_conflict_jump.asm`], [Jumps through instruction addresses 0, 16, 32, 48, and 64 and executes only the first word of each selected four-word line.], [Every target maps to direct-cache index 0, so each jump evicts the previous line and wastes three fetched words. It is the pathological counterexample to spatial locality in the SRAM instruction cache.],
)
]

The `FULL` row is different from B01--B13. It is the common combined tour plus cellular-automaton workload: the image contains 180 encoded instruction words and its loops retire 10,974 architectural instructions on correct implementations. It is not chosen to isolate one mechanism; it shows whether a focused improvement matters end-to-end once all effects interact.

Each `Measured workload comparison` is a transition table. `Previous` and `Current` are deliberately aligned so the stage-to-stage change can be read vertically without reconstructing it from prose. `GOOD` is the canonical favourable executable probe from the catalog, `LIMIT` is the canonical unfavourable probe run by `benchmark.py`, and `FULL` is the common 10,974-instruction workload. Additional controls may be discussed below the table, but they are not silently substituted for the benchmark runner's GOOD/LIMIT programs.

== Transition map

This is only a navigation map. It names the mechanism and the two probes; the architecture-local table carries the numbers.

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
  [—→01], [literal sequential F/D/E], [B01 · ALU RAW chain], [B03 · serialized RAM],
  [01→02], [multicycle decomposition], [B01 · ALU RAW chain], [B03 · serialized RAM],
  [02→03], [hardwired control], [B01 · schedule check], [B09 · instruction-class mix],
  [03→04], [microcoded control], [B01 · simple ALU], [B03 · repeated RAM],
  [04→05], [SRAM instruction cache], [B05 · local loop], [B13 · I-cache conflict],
  [05→06], [three-stage overlap], [B01 · ALU RAW chain], [B03 · serialized RAM],
  [06→07], [naive five-stage pipeline], [B10 · independent prefix], [B01 · RAW dependency],
  [07→08], [RAW interlocks], [B10 · independent prefix], [B01 · RAW chain],
  [08→09], [forwarding], [B01 · ALU RAW chain], [B02 · load-use chain],
  [09→10], [branch prediction], [B05 · predictable loop], [B06 · alternating branch],
  [10→11], [two-wide issue], [B07 · mixed ILP], [B03 · one-port RAM],
  [11→12], [micro-op decomposition], [B01 · simple ALU], [B02 · load-use macro],
  [12→13], [register renaming], [B11 · WAW rename case], [B03 · serialized RAM],
  [13→14], [out-of-order issue], [B04 · work behind load], [B03 · serialized RAM],
  [14→15], [multiple units + LSQ], [B08 · store→load], [B05 · already-sufficient core],
  [15→16], [ROB retirement], [B12 · precise HALT], [B05 · ordinary throughput],
)
]


== Architecture 1: literal Fetch / Decode / Execute

=== Architectural problem and new structure

Let the control state be

$P = {F,D,E}$

with

$delta(F)=D, delta(D)=E, delta(E)=F.$

Characteristic control signals are

$"FETCH" = cases(1 "if" p=F, 0 "otherwise"),$

$"DECODE" = cases(1 "if" p=D, 0 "otherwise"),$

$"EXECUTE" = cases(1 "if" p=E, 0 "otherwise").$

At this level the textbook phrase is almost literal: the whole CPU is in one global phase at a time.

=== Architectural execution contract

The architecture uses three rising-edge phases per instruction. An instruction is fetched when no current instruction is active. On the first phase the instruction register is updated. On the third phase operands are latched, the complete instruction effect is evaluated, and the effect is committed.

Thus, ignoring the transient in-flight instruction state,

$ "phase" in {0,1,2}, quad "phase"'=("phase"+1) mod 3. $

Exactly one instruction can be current, and no younger instruction exists concurrently.

=== Measured workload comparison

#k-workload-table(
  [—], [Stage 01],
  [B01 · ALU RAW chain], [—], [81 cycles], [baseline], [Nine retired instructions, no RAM; establishes the literal sequential reference.],
  [B03 · same-address RAM], [—], [139 cycles], [114 wait cycles], [Eight real RAM reads add 48 service cycles; eleven direct ROM fetches add 66 wait cycles.],
  [—], [115,621 cycles], [CPI 10.536], [65,844 cycles are direct capacitor-ROM wait.],
)


The literal machine gives each ordinary instruction three coarse phases. For an ALU-only chain,

```asm
LDI_A 1
ADDI 1
ADDI 1
ADDI 1
ADDI 1
ADDI 1
A>B
ADD
HALT
```

the timing is conceptually

```text
I0   F D E
I1         F D E
I2               F D E
...
```

and the measured result is 81 cycles for 9 retired instructions. The datapath still has three coarse F/D/E phases, but each instruction also waits six cycles for its direct capacitor-program-memory read, giving a measured CPI of 9.

#text(weight: "bold", fill: k-green)[GOOD — B01.] Pure register/ALU code is easy to reason about. No instruction overlaps another one, so there are no pipeline hazards, speculative state, or recovery machinery.

#text(weight: "bold", fill: k-red)[LIMIT — B03.] The same machine cannot use idle datapath regions while waiting for memory. Consider

```asm
.data X 20 3
MAR_I X
RAM>A
RAM>B
RAM>A
RAM>B
RAM>A
RAM>B
RAM>A
RAM>B
ADD
HALT
```

Eight reads pay $8 times 6=48$ capacitor-RAM service cycles. The complete program takes 139 cycles: 48 data-RAM service cycles and 66 instruction-ROM wait cycles for 11 fetched instructions. Neither memory wait overlaps useful work in this organization.

#text(weight: "bold", fill: k-blue)[Large workload.] The bundled 10,974-instruction workload takes 115,621 cycles, of which 20,226 are physical data-RAM service cycles and 65,844 are direct instruction-ROM wait cycles. Its measured CPI is 10.536: the literal machine serializes both instruction supply and data-memory service.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [The entire machine advances through one coarse global phase, so a long operation makes that phase's combinational path long and leaves unrelated hardware idle.],
  [Architecture 2 decomposes instructions into smaller micro-operations. A datapath element can be reused across several cycles, and each cycle can contain less combinational work.],
  [An instruction may require more cycles, and the controller needs more states.],
)

== Architecture 2: multicycle decomposition

=== Architectural problem and new structure

A memory operation cannot generally be reduced to a single primitive transformation. A load can be decomposed as

$"MAR" arrow.l A,$

$"MDR" arrow.l M["MAR"],$

$R arrow.l "MDR".$

Likewise instruction fetch may become

$F_0 : "MAR" arrow.l "PC",$

$F_1 : "MDR" arrow.l I["MAR"], "PC" arrow.l "PC"+1,$

$F_2 : "IR" arrow.l "MDR".$

Thus the coarse phase $E$ is replaced by an instruction-dependent path through a finite control graph.

=== Architectural execution contract

The same sequential engine is run with five phases rather than three:

$ "phase" in {0,1,2,3,4}. $

The architectural effect is still evaluated/committed only at the terminal phase. The purpose of this stage is therefore control/data-path decomposition, not throughput improvement.

=== Measured workload comparison

#k-workload-table(
  [Stage 01], [Stage 02],
  [B01 · ALU RAW chain], [81 cycles], [99 cycles], [structural trade], [The model counts cycles, not the shorter clock period enabled by decomposition.],
  [B03 · same-address RAM], [139 cycles], [161 cycles], [+22 cycles], [RAM and ROM service stay fixed; extra control states add work.],
  [115,621], [137,569], [+19.0% cycles], [Both stages still pay 65,844 ROM-wait cycles.],
)


Architecture 2 splits coarse work into smaller control states. That can reduce the combinational work between state-holding elements and permits datapath reuse, but the cycle-count experiment uses more clock steps.

On the same ALU chain,

```asm
LDI_A 1
ADDI 1
ADDI 1
ADDI 1
ADDI 1
ADDI 1
A>B
ADD
HALT
```

stage 1 takes 81 cycles and stage 2 takes 99. Both pay the same 54 instruction-ROM wait cycles; the control decomposition adds two CPU phases per retired instruction.

If the physical periods are denoted $T_1$ and $T_2$, then the 9-instruction fragment would still be faster in wall-clock time when

$99 T_2 < 81 T_1,$

or equivalently

$T_2 < 9/11 T_1.$

The cycle counter does not establish that inequality; it only exposes the architectural trade-off that makes such a shorter period possible.

#text(weight: "bold", fill: k-green)[GOOD — B01.] A datapath with a long indivisible execute path benefits structurally from being cut into smaller register-to-register operations. The benefit is timing closure and hardware reuse, not a guaranteed reduction in the cycle counter.

#text(weight: "bold", fill: k-red)[LIMIT — B03.] A memory-bound stream does not become less memory-bound merely because control has more states. The eight-read program above changes from 139 cycles at stage 1 to 161 at stage 2 while the data-RAM contribution remains 48 cycles and direct instruction-ROM waiting remains 66 cycles.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 2 takes 137,569 cycles versus 115,621 at stage 1. Both perform 10,974 direct program-ROM reads and pay 65,844 ROM-wait cycles; the difference is control/timing structure.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [The multicycle machine has many explicit control states; selecting all datapath actions by ad-hoc sequencing quickly becomes cumbersome.],
  [Architecture 3 makes control an explicit Boolean function of opcode and control state. The control path becomes direct combinational logic rather than an interpreted sequence of hand-written steps.],
  [The resulting control network is fast but structurally rigid: changing the instruction set can require redesigning logic.],
)

== Architecture 3: hardwired control

=== Architectural problem and new structure

Let $o$ be opcode bits and $q$ control-state bits. The control word is a Boolean function

$C = f(o,q).$

Every output bit of $C$ can be represented in disjunctive normal form and therefore as an AND/OR network or PLA. A transition such as

$"next"_("LD"_1) = "LD"_0$

is literally a Boolean equation implemented by gates.

=== Architectural execution contract

Stage 3 also has five phases, but the controller exposes a PLA-like control-word index

$ "CW" = 2^5 o + q, $

where $o$ is the eight-bit opcode and $q in {0,...,4}$ is the phase. The control phases are labelled

```text
FETCH-ADDR
FETCH-READ
DECODE
EXECUTE
WRITEBACK
```

and commits at WRITEBACK. In a gate realization each bit of the desired control word can be viewed as a Boolean function of $(o,q)$.

=== Measured workload comparison

#k-workload-table(
  [Stage 02], [Stage 03],
  [B01 · ALU RAW chain], [99 cycles], [99 cycles], [unchanged], [Hardwired control changes realization while preserving this executable schedule.],
  [B09 · memory/branch mix], [658 cycles], [658 cycles], [unchanged], [Many instruction classes execute with identical timing; the changed complexity is structural control realization, not runtime.],
  [137,569], [137,569], [unchanged], [Equal whole-program timing is intentional.],
)


Architecture 3 makes the control word an explicit Boolean function of opcode, control state, and flags. The executable schedule preserves the five-cycle multicycle timing, so the control realization changes without changing the cycle count.

For example, this mixed fragment exercises data movement, memory, arithmetic, flags, and control flow:

```asm
MAR_I 40
RAM>A
ADDI 1
A>RAM
ADD
CMPI 12
JNZ 0
```

The important physical change is that the required control signals are generated by combinational logic rather than by an informal sequence of controller actions.

#text(weight: "bold", fill: k-green)[GOOD — B01.] On the ALU chain stage 2 and stage 3 both take 99 cycles. On the eight-read memory stream they both take 161. The change therefore introduces no execution-cycle overhead in this timing experiment.

#text(weight: "bold", fill: k-red)[LIMIT — B09.] `09_memory_branch_mix.asm` executes loads, stores, arithmetic, comparisons, and a loop branch in one short program. Stage 2 and stage 3 both take 658 cycles and reach the same final state. The runtime equality is intentional: B09 is used here as an executable coverage probe for many instruction classes, while the limitation being exposed is structural — hardwired control grows into a larger Boolean opcode/state network as those classes expand.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 2 and stage 3 both take 137,569 cycles. Equal timing here is intentional: the stage exists to expose the physical organization of control.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [As the instruction set and number of control cases grow, a hardwired controller becomes a large specialized Boolean network that is difficult to modify.],
  [Architecture 4 stores control words in a microprogram. Complicated instructions become sequences of ordinary control words, so control can be extended by changing microcode rather than rebuilding the whole gate network.],
  [A control-store lookup and microprogram sequencing add latency and state.],
)

== Architecture 4: microcoded control

=== Architectural problem and new structure

Instead of implementing $f$ as a large custom gate network, store control words in a control memory. Introduce the microprogram counter $mu "PC"$:

$mu I = "ROM"_mu[mu "PC"].$

A microinstruction contains datapath control plus next-$mu "PC"$ information. An ISA instruction therefore selects an entry point into a microprogram

$I arrow.r (mu I_0, mu I_1, ..., mu I_k).$

Fetch/decode/execute now names groups of microinstructions rather than indivisible hardware actions.

=== Architectural execution contract

A microprogram counter $mu "PC"$ replaces the PLA phase realization. Ordinary instructions use a terminal micro-address 4; data-memory and display-write instructions use terminal 5:

$ t(I)=cases(5 "if" I " accesses data memory or writes a pixel", 4 "otherwise"). $

The micro-counter advances until the terminal point, then the ISA effect is evaluated and committed. This stage changes the *realization of control* while retaining the same sequential datapath role.

=== Measured workload comparison

#k-workload-table(
  [Stage 03], [Stage 04],
  [B01 · ALU RAW chain], [99 cycles], [99 cycles], [unchanged], [Simple ALU control retains the same executable schedule.],
  [B03 · same-address RAM], [161 cycles], [169 cycles], [+5.0%], [The eight real RAM accesses are unchanged; microcoded sequencing adds eight CPU cycles around them.],
  [137,569], [141,196], [+2.6% cycles], [The cost is control flexibility, not a new datapath capability.],
)


Microcode replaces a large specialized control network with a micro-PC, a control store, and a sequence of microinstructions. Simple operations need not pay extra steps in the current model.

For the ALU chain,

```text
stage 3 hardwired    99 cycles
stage 4 microcoded   99 cycles
```

and for the predictable branch loop introduced later,

```text
stage 3 hardwired    814 cycles
stage 4 microcoded   814 cycles
```

#text(weight: "bold", fill: k-green)[GOOD — B01.] The ALU RAW chain keeps the simple arithmetic/control path busy without invoking a memory macro. It takes 99 cycles at both stages, so replacing hardwired control by microcode does not penalize this simple executable schedule. The predictable branch loop is a secondary check and likewise remains at 814 cycles.

#text(weight: "bold", fill: k-red)[LIMIT — B03.] `03_memory_bound_same_address.asm` keeps MAR fixed at X and performs eight real capacitor-RAM reads before the final ADD. The RAM work itself is identical at both stages, but the memory instructions require the longer microcoded sequence:

```asm
.data X 20 3
MAR_I X
RAM>A
RAM>B
RAM>A
RAM>B
RAM>A
RAM>B
RAM>A
RAM>B
ADD
HALT
```

Stage 3 takes 161 cycles and stage 4 takes 169. The extra eight cycles are controller sequencing around the same 48 cycles of physical RAM service.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 3 takes 137,569 cycles and stage 4 takes 141,196, about 2.6 percent more cycles. The gain being purchased is flexible control organization, not immediate throughput.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Architectures 1--4 still serialize every instruction fetch through the six-cycle capacitor program store. Repeated execution of nearby instructions therefore keeps paying dynamic-memory latency even though the CPU itself is still sequential.],
  [Architecture 5 inserts a small SRAM instruction cache while leaving the architecture-4 microcoded core unchanged.],
  [A cache line is a locality prediction: a miss fetches four words, so sparse or conflicting control flow can move more backing-store data than direct reads.],
)

== Architecture 5: SRAM instruction cache

=== Architectural problem and new structure

The CPU core is intentionally unchanged from architecture 4. The only structural difference at board level is

```text
architecture 4:  CPU <-> capacitor program ROM
architecture 5:  CPU <-> SRAM I$ <-> capacitor program ROM
```

The cache has four direct-mapped lines of four instruction words. A line is selected by

$"index"(a)=floor(a/4) mod 4,$

with tag

$"tag"(a)=floor(a/16).$

The static line therefore remembers sixteen instruction words in total, while all 256 program words remain in the same capacitor-backed store.

=== Architectural execution contract

Architecture 5 executes the same sequential microcoded state machine as architecture 4: an instruction is fetched, its microsteps finish, its architectural effect commits, and only then does the next instruction begin. The fetch operation alone changes.

On an I-cache hit the word is available within the fetch clock. On a miss the containing four-word line is refilled from the capacitor store. With six cycles to obtain the first word and one cycle for each subsequent burst word,

$L_("miss")=6+3=9.$

No pipeline register, overlap rule, hazard detector, predictor, rename state, or out-of-order mechanism is added here. This is what makes the 04 -> 05 measurement a memory-side experiment rather than a disguised pipeline change.

=== Measured workload comparison

#k-workload-table(
  [Stage 04], [Stage 05],
  [B05 · predictable local loop], [814 cycles], [388 cycles], [−52.3%], [74 direct ROM reads become 2 misses and 8 backing-word reads.],
  [B13 · I-cache conflict jumps], [55 cycles], [70 cycles], [+27.3%], [Five four-word refills move 20 words for only five useful words.],
  [141,196], [103,288], [−26.8% cycles], [ROM wait falls from 65,844 to 27,936 cycles.],
)


#text(weight: "bold", fill: k-green)[GOOD — B05.] The mostly-taken loop repeatedly executes the same small instruction footprint:

```asm
LDI_A 0
loop:
ADDI 1
CMPI 24
JNZ loop
HALT
```

Direct architecture 4 takes 814 cycles, performs 74 capacitor-ROM reads, and spends 444 cycles waiting for program memory. Architecture 5 takes 388 cycles. Only two line misses are needed for the useful instruction footprint, causing eight backing-word reads; the remaining instruction fetches are served from SRAM.

#text(weight: "bold", fill: k-red)[LIMIT — B13.] `13_icache_conflict_jump.asm` jumps between addresses 0, 16, 32, 48, and 64. These lines all map to direct-cache index 0, and only the first word of each line is executed before the next jump. Architecture 4 therefore needs five direct reads and finishes in 55 cycles. Architecture 5 performs five four-word refills, reads 20 backing words, spends 45 cycles in ROM service instead of 30, and finishes in 70 cycles.

The cache has not made the lower memory faster. It has traded extra SRAM and line-transfer work for a bet on temporal and spatial instruction locality, and this program deliberately violates that bet.

#text(weight: "bold", fill: k-blue)[Large workload.] On the combined program, architecture 4 takes 141,196 cycles and architecture 5 takes 103,288. The 10,974 retired instructions still execute sequentially, but program-memory wait falls from 65,844 to 27,936 cycles.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [The instruction stream is now supplied from SRAM on hits, but the sequential microcoded core still completes one instruction before starting the next.],
  [Architecture 6 overlaps Fetch, Decode, and Execute while retaining exactly the same I-cache and capacitor backing store.],
  [Several instructions can now be in flight at once, making dependencies and control redirection part of the execution contract.],
)

== Architecture 6: three-stage pipeline

=== Architectural problem and new structure

Insert registers between physical regions:

$"IF" arrow.r "ID" arrow.r "EX".$

At clock $t$, different instructions can occupy the three regions simultaneously. If $I_j$ denotes instruction $j$, a steady state resembles

```text
cycle   IF    ID    EX
1       I0    -     -
2       I1    I0    -
3       I2    I1    I0
```

Latency has not vanished, but ideal throughput approaches one instruction per cycle after filling.

=== Architectural execution contract

The pipeline stores three optional in-flight instructions

$ Q=(q_("IF"),q_("ID"),q_("EX")). $

At every cycle the oldest instruction in EX is evaluated and committed first. Then ID advances to EX, IF advances to ID, and a new instruction is fetched when IF is free. A resolved branch in EX clears both younger slots and redirects fetch.

The ordering of the update is significant: the stage registers are real pipeline buffers, not merely labels drawn over one sequential machine.

=== Measured workload comparison

#k-workload-table(
  [Stage 05], [Stage 06],
  [B01 · ALU RAW chain], [72 cycles], [39 cycles], [−45.8%], [The I-cache is identical; this isolates F/D/E overlap.],
  [B03 · same-address RAM], [130 cycles], [67 cycles], [48 fixed RAM cycles], [Pipeline overlap helps, but capacitor-RAM service remains on the critical path.],
  [103,288], [50,184], [−51.4% cycles], [Same instruction-memory hierarchy; the difference is overlap.],
)


Architecture 6 inherits the architecture-5 I-cache unchanged. The new variable is therefore only instruction overlap.

#text(weight: "bold", fill: k-green)[GOOD — B01.] On the nine-instruction ALU dependency chain, the sequential cached architecture takes 72 cycles. The three-stage pipeline takes 39 cycles with the same final state. Both use the same four-line I-cache and both refill 12 backing words; the reduction comes from overlapping instruction work after fetch rather than from a second memory change.

```text
stage 5 SRAM I$ + sequential core   72 cycles
stage 6 three-stage pipeline         39 cycles
```

#text(weight: "bold", fill: k-red)[LIMIT — B03.] The repeated same-address data-memory stream changes from 130 cycles at stage 5 to 67 at stage 6, but 48 of those 67 cycles are still fixed capacitor data-RAM service. Pipeline overlap cannot make a serial one-port data-memory transaction disappear.

The stronger observation appears later: the same memory-bound stream is 67 cycles at stage 6 and 63 cycles at stage 16. Once the critical path is dominated by serialized data-memory service, increasingly aggressive CPU machinery has little room to help.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 5 takes 103,288 cycles and stage 6 takes 50,184, a reduction of about 2.06 times. Because both stages use the same instruction cache, this is now a clean pipeline-only transition because instruction-memory organization is held fixed across it.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [The three-stage pipeline still places substantial work together inside the broad execute stage, limiting how short a clock period can become.],
  [Architecture 7 separates memory access and writeback into explicit MEM and WB stages. The stage work is more balanced and the machine exposes where values become available.],
  [More inter-stage registers increase latency and create more possible hazard relationships.],
)

== Architecture 7: five-stage pipeline without hazard handling

=== Architectural problem and new structure

The traditional split is

$"IF" arrow.r "ID" arrow.r "EX" arrow.r "MEM" arrow.r "WB".$

This makes data-memory access and architectural writeback explicit and provides the structure needed to discuss hazards precisely.



#align(center)[
#k-canvas(height: 48mm)[
  #k-note(5mm, 2mm, [different instructions occupy all five stages], paint: k-blue, angle: -1deg)
  #k-box(3mm, 12mm, 22mm, 16mm, [IF])
  #k-box(35mm, 12mm, 22mm, 16mm, [ID])
  #k-box(67mm, 12mm, 22mm, 16mm, [EX])
  #k-box(99mm, 12mm, 22mm, 16mm, [MEM])
  #k-box(131mm, 12mm, 22mm, 16mm, [WB])
  #k-arrow(26mm, 20mm, 7mm, paint: k-blue)
  #k-arrow(58mm, 20mm, 7mm, paint: k-blue)
  #k-arrow(90mm, 20mm, 7mm, paint: k-blue)
  #k-arrow(122mm, 20mm, 7mm, paint: k-blue)

  #k-line(78mm, 37mm, 64mm, 0mm, paint: k-red)
  #k-line(78mm, 37mm, 0mm, -9mm, paint: k-red)
  #k-line(142mm, 37mm, 0mm, -9mm, paint: k-red)
  #k-note(91mm, 39mm, [forward result before writeback], angle: 1deg)
  #k-note(61mm, 31mm, [RAW], angle: -2deg, paint: k-red)
]
]

=== Architectural execution contract

The five slots are

$ ("IF","ID","EX","MEM","WB"). $

Each cycle performs the logical update from oldest to youngest:

```text
WB  commit ready effect
MEM finish a load
EX  evaluate non-load effect and resolve branch
ID  latch operands
then shift stage registers and fetch
```

Stage 7 has neither hazard interlocking nor forwarding. ID may therefore latch a stale architectural operand while an older writer is still in EX or MEM. It is not observationally equivalent on dependent programs; stage 8 adds the missing interlock.

=== Measured workload comparison

#k-workload-table(
  [Stage 06], [Stage 07],
  [B10 · independent prefix], [16 cycles], [18 cycles], [+2 fill/drain], [The deeper pipeline remains functionally correct when no data hazard exists.],
  [B01 · ALU RAW chain], [correct], [incorrect], [regression], [It finishes in 41 cycles but produces A=3, B=2 instead of A=12, B=6.],
  [50,184], [invalid], [no datapoint], [The stage does not reach the intended architectural result within the guard.],
)


The five-stage organization separates IF, ID, EX, MEM, and WB. In a dependence-free fragment it can produce the correct result:

```asm
LDI_A 1
LDI_B 2
MAR_I 3
HALT
```

The measurements are

```text
stage 6   16 cycles    A=1 B=2 MAR=3
stage 7   18 cycles    A=1 B=2 MAR=3
```

#text(weight: "bold", fill: k-green)[GOOD — B10.] With no relevant dependencies, the raw five-stage pipeline is functionally correct. In the fixed-clock model it is slightly slower on this tiny program because fill/drain overhead grows from the deeper pipeline; a possible shorter physical clock period is outside the cycle-count model.

#text(weight: "bold", fill: k-red)[LIMIT — B01.] The ALU dependency chain makes the failure explicit:

```asm
LDI_A 1
ADDI 1
ADDI 1
ADDI 1
ADDI 1
ADDI 1
A>B
ADD
HALT
```

The correct final state is `A=12, B=6`. Stage 7 finishes in 41 cycles but produces `A=3, B=2`. Its apparent speed is meaningless because a younger instruction consumes an old value.

The mixed memory/branch benchmark is even more dramatic: stage 6 retires the intended 53 instructions in 165 cycles, while stage 7 follows an incorrect path, retires 718 instructions, and needs 1,967 cycles before its accidental halt.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 7 does not reach the intended halt within the one-million-cycle measurement guard and has already retired 326,914 incorrect-path instructions. This stage is therefore a correctness counterexample, not a performance datapoint.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [The raw five-stage pipeline can execute a dependent instruction before the value it needs has reached a usable stage, producing an incorrect read.],
  [Architecture 8 detects RAW dependencies and freezes or bubbles the affected stages until the value is safe to consume. The pipeline becomes correct for dependent instruction streams.],
  [Stalls preserve correctness by holding work until its operands are available.],
)

== Architecture 8: RAW interlocks

=== Architectural problem and new structure

For an older instruction with destination $d$ and a younger instruction with sources $s_1,s_2$, a RAW dependency predicate is

$"RAW" = "RegWrite"_"old" and ((d=s_1) or (d=s_2)).$

Register equality is itself a gate network:

$"eq"(d,s) = product_i not(d_i xor s_i).$

If the needed value is not yet available,

$"stall" = "RAW" and not "available",$

and a pipeline register with enable $e$ obeys

$Q^+ = cases(D "if" e=1, Q "if" e=0).$

A stall is therefore implemented as ordinary mux/register control.

=== Architectural execution contract

Let younger ID instruction $y$ have read mask $R_y$, and an older instruction in EX or MEM have write mask $W_o$. The overlap is

$ H(o,y)=W_o and R_y. $

Without forwarding, any nonzero overlap stalls ID:

The stall signal is one exactly when there exists an older instruction $o$ in EX or MEM with

$ H(o,y) != 0. $

A stall increments the stall metric, holds the younger side of the pipeline, and lets older stages progress. This restores correctness at the cost of bubbles.

=== Measured workload comparison

#k-workload-table(
  [Stage 07], [Stage 08],
  [B10 · independent prefix], [18 cycles], [18 cycles], [0 stalls], [The interlock stays dormant when no dependency exists.],
  [B01 · ALU RAW chain], [incorrect], [49 cycles / correct], [correctness restored], [12 stalls wait until the architectural operands are available.],
  [invalid], [57,315], [first valid result], [The price of correctness is 11,455 whole-program stalls.],
)


Hazard detection compares the destinations of older instructions with the sources of younger instructions and freezes or bubbles the pipeline until a required value is available.

For the serial load-use benchmark,

```asm
RAM>A
ADDI 1
```

is exactly the dangerous pair: `ADDI` must not read `A` before the load has produced it.

#text(weight: "bold", fill: k-green)[GOOD — B10.] Stage 8 restores the correct architectural result on dependent programs where stage 7 is wrong. On a dependence-free program,

```asm
LDI_A 1
LDI_B 2
MAR_I 3
HALT
```

stage 7 and stage 8 both take 18 cycles and stage 8 inserts zero stalls. The interlock is dormant when no hazard exists.

#text(weight: "bold", fill: k-red)[LIMIT — B01.] On the ALU RAW chain, stage 8 takes 49 cycles and inserts 12 stalls. The three-stage pipeline needed 39 cycles for the same fragment. Correctness has been recovered, but by waiting even when a result may already physically exist in a later pipeline register.

The predictable branch loop similarly takes 239 cycles at stage 8 with 98 stalls.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 8 takes 57,315 cycles and records 11,455 stalls. This makes the next bottleneck measurable: too many waits are for architectural writeback rather than for computation itself.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Hazard detection stalls even when a producer has already computed its result but has not yet written it back to the architectural register file.],
  [Architecture 9 forwards that result directly from later pipeline stages to the consumer's ALU input. Many RAW dependencies no longer require a bubble.],
  [The bypass network adds comparators, operand multiplexers, and long timing-sensitive wires.],
)

== Architecture 9: forwarding / bypass

=== Architectural problem and new structure

Many RAW dependencies need not wait for writeback. Let an ALU operand multiplexer choose among register-file value, EX/MEM result, and MEM/WB result.

A typical forwarding condition, where $w_E$ means that the older stage writes a register, $d_E$ is its destination, and $s_1$ is the younger source, is

$F_"EX" = w_E and (d_E = s_1).$

The forwarding network changes where operands come from, not the architectural semantics of the instruction.

=== Architectural execution contract

Stage 9 retains the stage-8 interlock. For each requested resource bit, candidate producers are searched in the fixed order EX first, then MEM, so the youngest older producer wins. A value is forwardable only when its effect is ready *and* that effect actually contains the requested write.

For resource $r$,

If $r in W_o$, it is forwardable exactly when the producer effect is ready and actually contains the write of $r$. Resources not written by that producer impose no forwarding constraint.

A remaining unavailable overlap still stalls. Thus forwarding reduces, rather than removes, the interlock.

=== Measured workload comparison

#k-workload-table(
  [Stage 08], [Stage 09],
  [B01 · ALU RAW chain], [49 cycles], [41 cycles], [−16.3%], [12 stalls fall to 0 and 7 operands are forwarded.],
  [B02 · serial load-use], [57 cycles], [53 cycles], [−7.0%], [Forwarding helps around the loads, but RAM service remains 18 cycles.],
  [57,315], [49,460], [−13.7% cycles], [The large workload benefits, but less than the selected ALU chain.],
)


Forwarding adds bypass paths from later pipeline results directly to younger operand multiplexers.

#text(weight: "bold", fill: k-green)[GOOD — B01.] On the pure ALU dependency chain,

```text
stage 8 interlocks     49 cycles   12 stalls
stage 9 forwarding    41 cycles    0 stalls   7 forwarded operands
```

so the measured improvement is $49/41 approx 1.20$ times in the cache-backed machine. This is close to the best case: each producer value exists early enough to bypass before architectural writeback.

#text(weight: "bold", fill: k-red)[LIMIT — B02.] Forwarding cannot send a value that does not yet exist. In the serial load-use program, three reads require exactly 18 RAM service cycles for every correct architecture:

```text
stage 8    57 cycles   10 stalls   0 forwards   18 RAM cycles
stage 9    53 cycles    3 stalls   5 forwards   18 RAM cycles
```

The improvement is only about 1.08 times. On the almost completely memory-bound eight-read stream, stage 8 takes 73 cycles and stage 9 takes 70, only about four percent fewer.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 8 to stage 9 changes 57,315 cycles to 49,460, about 1.16 times fewer cycles: substantial, but far below the carefully chosen 2-times ALU benchmark.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Even with data forwarding, a conditional branch leaves fetch uncertain about which instruction should come next; waiting wastes front-end cycles.],
  [Architecture 10 predicts the next PC and continues fetching speculatively. Repeated branches such as the demonstration loop train the predictor, so the common path proceeds without waiting for resolution.],
  [A wrong prediction requires flushing younger work and restarting at the correct PC.],
)

== Architecture 10: branch prediction and recovery

=== Architectural problem and new structure

The implemented predictor associates a two-bit saturating counter

$c_p in {0,1,2,3}$

with each branch PC $p$. Predict taken iff

$c_p >= 2.$

After actual resolution,

$c_p^+ = cases(
  min(3,c_p+1) "if the branch is taken",
  max(0,c_p-1) "if the branch is not taken",
)$

The four predictor states can be read as strongly-not-taken, weakly-not-taken, weakly-taken, strongly-taken.


#align(center)[
#k-canvas(height: 43mm)[
  #k-box(3mm, 12mm, 30mm, 17mm, [00 / SNT])
  #k-box(43mm, 12mm, 30mm, 17mm, [01 / WNT])
  #k-box(83mm, 12mm, 30mm, 17mm, [10 / WT])
  #k-box(123mm, 12mm, 30mm, 17mm, [11 / ST])
  #k-arrow(34mm, 20.5mm, 7mm, paint: k-blue)
  #k-arrow(74mm, 20.5mm, 7mm, paint: k-blue)
  #k-arrow(114mm, 20.5mm, 7mm, paint: k-blue)
  #k-dashed(79mm, 7mm, 78mm, 27mm)
  #k-note(89mm, 3mm, [MSB = prediction], angle: -1deg)
  #k-note(3mm, 34mm, [not taken moves left], paint: k-blue, angle: -1deg)
  #k-note(111mm, 34mm, [taken moves right], paint: k-blue, angle: 1deg)
]
]

Let $p_n$ be predicted next PC and $a_n$ actual next PC. A misprediction is

$m = cases(1 "if" p_n != a_n, 0 "otherwise").$

If $m=1$, younger speculative pipeline state is invalidated and fetch restarts at $a_n$.

=== Architectural execution contract

Each PC owns a two-bit saturating counter initially equal to 1, weakly not-taken. For a conditional branch at address $p$,

$ "taken-pred"(p)=cases(1 "if" c_p>=2, 0 "otherwise"). $

The predicted next PC is

$ p_("pred")=cases(a "if unconditional jump", a "if conditional and " c_p>=2, (p+1) mod 256 "otherwise"). $

On conditional resolution,

$ c_p'=cases(min(3,c_p+1) "if taken", max(0,c_p-1) "otherwise"). $

A misprediction is

$ m=cases(1 "if" p_("actual") != p_("pred"), 0 "otherwise"). $

If $m=1$, IF and ID are invalidated and fetch restarts at $p_("actual")$. Hazard detection and forwarding remain present; prediction is an addition to the front end, not a replacement for them.

=== Measured workload comparison

#k-workload-table(
  [Stage 09], [Stage 10],
  [B05 · predictable loop], [143 cycles], [101 cycles], [−29.4%], [24 predictions incur only 2 misses.],
  [B06 · alternating branch], [308 cycles], [242 cycles], [−21.4%], [72 predictions incur 14 misses; harder history reduces the benefit relative to B05.],
  [49,460], [47,304], [−4.4% cycles], [535 predictions produce 20 misses on the full workload.],
)


Stage 10 guesses the next PC and continues fetching before the branch is resolved. Correct guesses hide control latency; wrong guesses require recovery.

#text(weight: "bold", fill: k-green)[GOOD — B05.] A simple counted loop is friendly to the two-bit predictor:

```asm
LDI_A 0
loop:
    ADDI 1
    CMPI 24
    JNZ loop
HALT
```

Its main branch behaves approximately as

```text
T T T T T T ... T N
```

and measures

```text
stage 9    143 cycles
stage 10    101 cycles   24 predictions   2 misses
```

for about 1.42 times fewer cycles.

#text(weight: "bold", fill: k-red)[LIMIT — B06 · difficult history.] Consider

```asm
LDI_A 24
loop:
    SUBI 1
    A>B
    ANDI 1
    JZ even
    B>A
    JMP check
even:
    B>A
check:
    CMPI 0
    JNZ loop
HALT
```

One conditional branch alternates frequently. Stage 9 takes 308 cycles; stage 10 takes 242 with 72 predictions and 14 misses. The gain is about 1.27 times.

#text(weight: "bold", fill: k-amber)[Secondary control — B03 · no conditional-branch work.] The eight-read memory stream has no useful conditional-branch work at all. Stage 9 and stage 10 both take 70 cycles. A predictor cannot accelerate a program that does not spend time waiting on branches.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 9 takes 49,460 cycles and stage 10 takes 47,304: about 1.046 times fewer cycles despite 535 predictions and only 20 misses. High prediction accuracy is not the same thing as a large end-to-end speedup when memory and data dependencies dominate total time.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [A well-fed scalar pipeline still admits at most one new instruction per cycle. Independent instructions in the stream cannot exploit duplicated hardware in the same cycle.],
  [Architecture 11 fetches/decodes a pair and issues both when their dependencies and resources permit it. Peak instruction throughput can therefore exceed one instruction per cycle.],
  [Pairwise dependency checks, arbitration, and duplicated execution resources increase rapidly with width.],
)

== Architecture 11: two-wide in-order superscalar issue

=== Architectural problem and new structure

Fetch/decode two instructions per cycle. Same-group dependency logic must test, for example,

$d_0 = s_(1,1) or d_0 = s_(1,2).$

If independent and execution resources exist, both instructions may issue together. Width therefore introduces both duplicated datapath resources and a growing comparison/selection network.

=== Architectural execution contract

Stage 11 replaces the fixed five-slot pipeline representation with an ordered queue of capacity 8. The front end fetches up to two macro-instructions while space exists. Retirement width and issue width are both 2.

Issue remains strictly in program order: if the oldest waiting instruction cannot issue, no younger instruction may pass it. Register-like RAW dependencies may receive completed older values directly. Data-memory and display operations are conservatively kept in order with older unfinished memory/display operations.

The issue predicate can be summarized as

Equivalently, an instruction may issue only if it is the oldest waiting instruction, its sources are ready, its memory ordering condition is safe, and fewer than two operations have issued in the current cycle.

=== Measured workload comparison

#k-workload-table(
  [Stage 10], [Stage 11],
  [B07 · mixed two-wide ILP], [55 cycles], [40 cycles], [−27.3%], [Two-wide issue helps where the stream exposes instruction-level parallelism.],
  [B03 · same-address RAM], [70 cycles], [62 cycles], [−11.4%], [Two issue lanes still feed one physical data-memory port.],
  [47,304], [29,067], [−38.6% cycles], [The full workload contains enough independent work to exploit width.],
)


The two-wide front end can accept and process two compatible instructions in one cycle. It cannot make dependent instructions independent and it does not create a second data-RAM port.

#text(weight: "bold", fill: k-green)[GOOD — B07.] A completely independent prefix,

```asm
LDI_A 1
LDI_B 2
MAR_I 3
HALT
```

changes from 18 cycles at stage 10 to 14 cycles at stage 11. Both versions see the same cold I-cache behaviour on this fragment; width removes four backend/front-end scheduling cycles rather than creating more instruction-memory bandwidth.

A more representative mixed fragment contains both independent pairs and true RAW chains:

```asm
LDI_A 1
LDI_B 9
ADDI 1
A>B
LDI_A 3
LDI_B 11
ADD
ADDI 1
LDI_B 12
ADD
LDI_A 7
A>B
ADD
HALT
```

It changes from 55 cycles at stage 10 to 40 at stage 11, a 1.38-times gain rather than 2 times.

#text(weight: "bold", fill: k-red)[LIMIT — B03.] On the serial eight-read stream, stage 10 takes 70 cycles and stage 11 takes 62, only about 1.13 times fewer. Two decode/issue lanes still feed one physical data-RAM port. On the pure ALU dependency chain, 41 cycles fall only to 31 because adjacent operations depend on one another.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 10 to stage 11 changes 47,304 cycles to 29,067, a 1.63-times reduction rather than the theoretical 2-times headline suggested by width alone.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Treating every ISA instruction as one indivisible back-end object makes complicated instructions awkward to schedule beside simple ones.],
  [Architecture 12 decomposes ISA instructions into regular micro-operations. The back end can schedule a smaller, more uniform vocabulary while the front end preserves the richer ISA.],
  [Decode must expand instructions and keep the resulting micro-operations in the correct architectural relationship.],
)

== Architecture 12: micro-op decomposition

=== Architectural problem and new structure

An ISA instruction may decode to a sequence

$I arrow.r (mu_1, ..., mu_k).$

Execution units consume $mu$ops rather than ISA instructions as indivisible objects. This is the point where the statement "the CPU executes assembly instructions" becomes an architectural abstraction rather than a literal description of the back end.

=== Architectural execution contract

The two-wide front end and ordered queue are retained, but the scheduler now sees µops. The decomposition is:

- ordinary ALU/transfer operations: one `ALU` µop;
- branches: one `BR` µop;
- halt: one `HALT` µop;
- `RAM>A`, `RAM>B`: `AGU` then `LOAD`;
- `I>RAM`, `A>RAM`, `B>RAM`: `AGU` then `STORE`;
- `PIXEL`: `PIXEL-ADDR` then `PIXEL-WRITE`.

Hence

$ n_mu(I)=cases(2 "for load/store/pixel macros", 1 "otherwise"). $

The second µop cannot become the complete macro effect until the first has published the address/index information. Retirement is still by macro-instruction in program order.

=== Measured workload comparison

#k-workload-table(
  [Stage 11], [Stage 12],
  [B01 · ALU RAW chain], [31 cycles], [31 cycles], [unchanged], [The selected simple ALU instructions need no extra internal decomposition.],
  [B02 · serial load-use], [34 cycles], [36 cycles], [+5.9%], [The memory macro expands into extra internal operations before later backends can exploit them.],
  [29,067], [30,318], [+4.3% cycles], [Decomposition is a structural enabler, not an immediate throughput win.],
)


Stage 12 decomposes macro-instructions into a more regular internal stream. This creates better scheduling objects for the later backend, but decomposition can increase the amount of internal work.

#text(weight: "bold", fill: k-green)[GOOD — B01.] Simple ALU instructions need no costly decomposition. The ALU chain takes 31 cycles at both stage 11 and stage 12. The mixed two-wide benchmark takes 40 cycles at both. In these cases the new internal representation is effectively free in the measured schedule.

#text(weight: "bold", fill: k-red)[LIMIT — B02.] Memory macros expose extra internal operations. The serial load-use benchmark changes from 34 cycles at stage 11 to 36 at stage 12. The mixed memory/branch benchmark changes from 114 to 122.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 11 takes 29,067 cycles and stage 12 takes 30,318, about 4.3 percent more. The large workload retires 10,974 ISA instructions but stage 12 issues roughly 14.6 thousand µops. This cost is paid so that later renaming and scheduling can manipulate regular backend operations rather than arbitrary ISA macros.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [A superscalar micro-op stream still contains false WAR and WAW dependencies caused only by reusing the same architectural register name.],
  [Architecture 13 assigns fresh physical destinations and maps architectural names to them. Independent writes stop blocking one another; only true data dependencies remain.],
  [The processor needs physical registers, a rename map, allocation/free-list state, and recovery of that state after speculation fails.],
)

== Architecture 13: register renaming

=== Architectural problem and new structure

Architectural register names are mapped to physical versions:

$R : "AReg" arrow.r "PReg".$

When an instruction writes architectural register $r$, allocate fresh physical register $p$ and set

$R(r) arrow.l p.$

Two consecutive writes

$r arrow.l x; r arrow.l y$

can therefore become

$p_7 arrow.l x; p_9 arrow.l y.$

False output/anti dependencies are removed because the physical destinations differ. True RAW dependencies remain through physical tags.

=== Architectural execution contract

The logical rename domain is exactly the five-resource set

$ cal(R)={A,B,"MAR",F,D_r}, $

indexed as five logical registers. The physical register file has 64 entries

$ cal(P)={P_0,...,P_63}. $

At reset,

$ "map"=(0,1,2,3,4), $

and those five physical registers contain the current architectural values and are ready/in use.

For an in-flight instruction, every logical source $r in "Read"(I)$ captures

$ P_s(r)="map"(r). $

For every destination $r in "Write"(I)$, allocate a fresh free physical register $p$ and perform

$ P_("stale")(r)="map"(r), quad P_d(r)=p, quad "map"'(r)=p. $

The new physical destination starts busy/not-ready. A branch stores a complete rename-map checkpoint before its own destinations are installed.

Stage 13 dispatches up to two macros per cycle into an ordered backend window of capacity 12. Issue width is 2 and remains in order. Renaming removes name dependencies, but a younger ready operation still cannot pass a blocked older one.

=== Measured workload comparison

#k-workload-table(
  [Stage 12], [Stage 13],
  [B11 · WAW rename case], [22 cycles], [24 cycles], [+2 cycles], [False-name constraints are removed even though this stage cannot exploit them yet.],
  [B03 · same-address RAM], [63 cycles], [70 cycles], [+11.1%], [Rename bookkeeping is paid before out-of-order issue uses the new freedom.],
  [30,318], [33,650], [+11.0% cycles], [This stage intentionally pays machinery cost ahead of the next transition.],
)


Register renaming maps architectural names to physical versions. Two writes to `A` need not target the same storage location internally.

A compact WAW example (`benchmarks/11_rename_waw.asm`) is

```asm
LDI_A 18
LDI_A 52
LDI_B 7
ADD
HALT
```

Architecturally the first two operations both name `A`; after renaming they may be represented as distinct physical destinations such as

```text
P17 <- 18
P23 <- 52
RAT[A] = P23
```

#text(weight: "bold", fill: k-green)[GOOD — B11.] This example takes 22 cycles at stage 12 and 24 at stage 13. The two extra cycles are bookkeeping/front-end effects; renaming is introduced for dependency freedom rather than an immediate speedup. The direct cycle-count gain is therefore exactly zero. The improvement is that WAW and WAR relations caused only by reusing an architectural name no longer constrain future out-of-order scheduling. Renaming creates freedom; stage 14 will exploit it.

#text(weight: "bold", fill: k-red)[LIMIT — B03.] When no useful out-of-order execution is yet permitted, the extra backend bookkeeping can dominate. The eight-read memory stream changes from 63 cycles at stage 12 to 70 at stage 13. The serial load-use benchmark changes from 36 to 38 cycles rather than becoming faster.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 12 takes 30,318 cycles and stage 13 takes 33,650, about eleven percent more. This is another deliberate enabling layer: its value should not be judged by immediate speedup in an in-order issue machine.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Even after renaming, in-order issue lets an older capacitor-RAM access or other long-latency operation block younger operations whose inputs are already ready.],
  [Architecture 14 keeps waiting micro-operations in an issue queue and selects any ready operation for execution. Independent work can pass a stalled older operation and hide latency.],
  [Wakeup/select logic must track tags and readiness dynamically, which is one of the expensive scaling structures in an out-of-order core.],
)

== Architecture 14: out-of-order issue

=== Architectural problem and new structure

An issue-queue entry stores source tags and ready bits. If a completed result broadcasts tag $p$, waiting entry $i$ updates

$"ready"_(i,j)^+ = "ready"_(i,j) or ("tag"_(i,j)=p).$

A micro-op is issuable when

$"ready"_(i,1) and "ready"_(i,2) and "FUAvailable"_i.$

Execution order is therefore governed by a dynamically evolving dependency graph rather than program order.

=== Architectural execution contract

Stage 14 retains the stage-13 rename map, physical register file, free-list behavior, µops, two-wide dispatch, prediction, and ordered completion bookkeeping. The change is the issue policy.

An in-flight instruction's physical sources are ready when

An in-flight instruction is source-ready exactly when every logical resource it reads names a physical source tag whose PRF ready bit is set.

When an effect completes, its fresh physical destinations are written and marked ready. The issue scan may then select a younger ready instruction even if an older instruction is blocked. Each such selection is an out-of-order issue event.

Memory operations remain conservative at this stage: a younger data-memory operation waits while *any* older data-memory instruction is still present ahead of it in the ordered backend window. In particular, an older store being internally `done` is not enough, because architectural memory changes only when that store reaches ordered completion. Thus stage 14 introduces register-dataflow reordering without address-based load/store disambiguation and preserves program order for memory visibility.

=== Measured workload comparison

#k-workload-table(
  [Stage 13], [Stage 14],
  [B04 · work behind a load], [35 cycles], [35 cycles], [5 OoO issues], [Younger instructions issue before an older blocked one even though this short trace keeps the same critical path.],
  [B03 · same-address RAM], [70 cycles], [70 cycles], [unchanged], [17 OoO issues cannot help when useful independent critical-path work is absent.],
  [33,650], [33,634], [−0.05% cycles], [3,746 recorded OoO issue events show reordered scheduling despite tiny net speedup.],
)


After renaming, the issue queue may select a younger ready µop while an older one waits for a source or a resource.

#text(weight: "bold", fill: k-green)[GOOD — B04.] The following fragment places independent work behind a load-dependent instruction:

```asm
.data X 20 11
MAR_I X
RAM>A
ADDI 1       // waits for A
LDI_B 9      // independent
MAR_I 31     // independent
B>RAM
LDI_B 10
ADDI 2
HALT
```

At the critical moment the queue conceptually contains

```text
RAM>A       waiting for memory
ADDI 1      blocked on A
LDI_B 9     ready
MAR_I 31    ready
```

The measurements are

```text
stage 13 renamed/in-order    35 cycles    0 OoO issues
stage 14 out-of-order        35 cycles    5 OoO issues
```

The end-to-end cycle count is unchanged on this short cold-cache trace, but five younger-before-older issues prove that the scheduler is doing useful reordering. The RAM transaction and instruction-cache refill remain on the critical path, so scheduling freedom does not automatically imply a shorter trace.

#text(weight: "bold", fill: k-red)[LIMIT — B03.] The eight-read memory stream contains almost no useful independent work. Stage 13 and stage 14 both take 70 cycles even though stage 14 records 17 out-of-order issues. Reordering work that is not on the critical path need not change total runtime.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 13 to stage 14 changes 33,650 cycles to 33,634, essentially no end-to-end change, despite 3,746 recorded younger-before-older issue events. On short traces the cold I-cache refill can dominate the wall-clock result even while the OoO mechanism is actively reordering useful work.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Out-of-order selection exposes multiple ready operations, but a single execution path can still serialize them.],
  [Architecture 15 supplies several compatible execution units so independent ready operations can execute concurrently, including arithmetic, memory, and branch work.],
  [Scheduling must now account for unit compatibility, ports, occupancy, and resource conflicts.],
)

== Architecture 15: multiple execution units and LSQ

=== Architectural problem and new structure

Let $U={"ALU"_0,"ALU"_1,"LSU","MUL",...}$ be execution resources. Scheduling becomes a matching problem between ready operations and compatible available units. Several older/younger instructions can execute concurrently when their dependencies and resource requirements permit it.

=== Architectural execution contract

Stage 15 keeps out-of-order wakeup/select and raises the total issue budget to 3. Per cycle the simplified resources are

$ ("ALU slots","memory slots","branch slots")=(2,1,1). $

A ready operation must match an available class. The memory class additionally obeys a small load/store queue rule.

For a younger load $L$ with known address $a_L$ and every older store $S$:

- if $a_S$ is not yet known, $L$ must wait;
- if $a_S != a_L$, that store does not block the load;
- if $a_S=a_L$ but store data is not ready, $L$ must wait;
- if $a_S=a_L$ and store data is ready, the load may issue and later receives the value from the youngest older matching store.

In set/order notation, if

$ J={j<i | "store"(j) and a_j=a_i and "data-ready"(j)}, $

then a forwarded load uses

$ v_i = v_(max J) $

when $J$ is nonempty. Unresolved older stores prevent the load from entering this case.

Every data-RAM load or store µop has the same six-cycle capacitor-memory service. A `PIXEL-WRITE` is an ordered display side effect, not a RAM access, and ordinary non-RAM issued µops use one execution cycle. Stores still change architectural memory only at ordered completion/commit.

=== Measured workload comparison

#k-workload-table(
  [Stage 14], [Stage 15],
  [B08 · store→load forwarding], [28 cycles], [24 cycles], [−14.3%], [RAM service falls 12 → 6 cycles with one LSQ forward.],
  [B05 · predictable loop], [64 cycles], [64 cycles], [unchanged], [The existing execution resources already cover this workload; LSQ forwarding has nothing to do.],
  [33,634], [33,377], [−0.8% cycles], [The large workload contains only one LSQ-forwarded load.],
)


Stage 15 provides several compatible execution resources and an address-aware load/store queue. The LSQ may forward a value from an older store to a younger load of the same address, thereby avoiding a physical RAM request without changing RAM latency.

#text(weight: "bold", fill: k-green)[GOOD — B08 · store-to-load forwarding.] Consider

```asm
MAR_I 42
LDI_A 69
A>RAM
RAM>B
ADD
HALT
```

Stage 14 performs both memory transactions:

```text
stage 14    28 cycles   12 RAM service cycles   0 LSQ forwards
```

Stage 15 observes that the younger load needs the exact value already carried by the older store:

```text
stage 15    24 cycles    6 RAM service cycles   1 LSQ forward
```

The measured gain is about 1.17 times. The one real memory transaction is still six cycles; the second one is not issued.

#text(weight: "bold", fill: k-blue)[Secondary interaction — B09 · memory/branch mix.] In the mixed memory/branch loop,

```asm
.data COUNT 40 0
MAR_I COUNT
ST_I 0
LDI_B 5
loop:
    MAR_I COUNT
    RAM>A
    ADDI 1
    A>RAM
    ADD
    CMPI 12
    JNZ loop
HALT
```

stage 14 takes 130 cycles and pays 90 RAM service cycles. Stage 15 takes 85 cycles, records 5 LSQ forwards, and pays 60 RAM service cycles. Here multiple execution resources and eliminated redundant memory requests combine for about a 1.53-times reduction.

#text(weight: "bold", fill: k-red)[LIMIT — B05.] The predictable branch benchmark takes 64 cycles at both stage 14 and stage 15. The mixed two-wide ALU benchmark takes 46 at both. If the previous execution resources are already sufficient and there is no useful memory forwarding opportunity, extra units do not shorten the critical path.

The serial eight-read stream changes only from 70 to 63 cycles because every read is a real access and there is no preceding store value to forward.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 14 to stage 15 changes 33,634 cycles to 33,377, only a small whole-program reduction. Physical RAM service changes from 20,227 to 20,220 cycles and this workload records one LSQ-forwarded load; the focused store/load benchmark above exposes the mechanism much more clearly.

=== Remaining bottleneck and transition to the next stage

#k-improvement(
  [Executing and completing operations out of order would expose register/memory changes in an order different from the ISA program and would make precise recovery difficult.],
  [Architecture 16 records speculative results in a reorder buffer and commits them in program order. Execution may remain out of order while the visible architectural history remains sequential and recoverable.],
  [ROB capacity, commit bandwidth, and recovery bookkeeping become additional limits and hardware costs.],
)

== Architecture 16: ROB and precise retirement

=== Architectural problem and new structure

Execution completion is not architectural commitment. Store instructions in program order in a reorder buffer

$"ROB" = (e_0,e_1,...).$

An entry may complete out of order, but retirement is constrained to the head:

$"retire"(e_i) arrow.r.double "complete"(e_i) and forall j<i, "retired"(e_j).$

This restores a sequential architectural history and enables precise exceptions: if an older instruction fails, younger speculative results need not become visible.

The modernized view is therefore closer to

$"predict/fetch" arrow.r "decode" arrow.r "rename" arrow.r "dispatch" arrow.r "issue" arrow.r "execute" arrow.r "complete" arrow.r "retire"$

than to a literal global three-state cycle.


#align(center)[
#k-canvas(height: 54mm)[
  #k-box(1mm, 13mm, 20mm, 16mm, [PRED])
  #k-box(27mm, 13mm, 20mm, 16mm, [FETCH])
  #k-box(53mm, 13mm, 20mm, 16mm, [DECODE])
  #k-box(79mm, 13mm, 20mm, 16mm, [RENAME])
  #k-box(105mm, 13mm, 20mm, 16mm, [ISSUE])
  #k-box(131mm, 13mm, 20mm, 16mm, [EXE])
  #k-arrow(22mm, 21mm, 3mm, paint: k-blue)
  #k-arrow(48mm, 21mm, 3mm, paint: k-blue)
  #k-arrow(74mm, 21mm, 3mm, paint: k-blue)
  #k-arrow(100mm, 21mm, 3mm, paint: k-blue)
  #k-arrow(126mm, 21mm, 3mm, paint: k-blue)
  #k-dashed(50mm, 7mm, 105mm, 27mm)
  #k-note(105mm, 4mm, [speculative], angle: 1deg)
  #k-box(96mm, 39mm, 40mm, 10mm, [ROB / RETIRE], label-color: k-red)
  #k-line(116mm, 29mm, 0mm, 10mm, paint: k-red)
  #k-note(3mm, 42mm, [program order becomes visible again], angle: -1deg)
  #k-arrow(70mm, 46mm, 22mm, paint: k-red, thickness: 0.55pt)
]
]

=== Architectural execution contract

Stage 16 retains the stage-15 units and LSQ rules, expands the ordered window capacity from 12 to 16, and makes the architectural visibility boundary precise.

Up to two completed head entries may commit per cycle. If the head is not complete, younger completed entries wait. For ROB sequence $(e_0,e_1,...)$,

$ "commit"(e_i) => "done"(e_i) and forall j<i, "committed"(e_j). $

Fresh physical destinations update the committed rename map at commit, and superseded physical registers are released only after they are no longer referenced by speculative or committed maps.

All four renamed back ends keep architectural state ordered. Physical-register writeback may complete speculatively in stages 13--16, but architectural state changes only when the corresponding instruction reaches the head of the ordered backend window and completes. Stages 13--15 therefore differ from stage 16 in scheduling resources and ROB capacity, not by exposing speculative register values as architectural state. Stores and display-pixel side effects are likewise applied only at ordered completion. A retired `HALT` squashes every younger renamed instruction and restores the speculative rename map to the committed map, so instructions fetched after `HALT` cannot leak state.

=== Measured workload comparison

#k-workload-table(
  [Stage 15], [Stage 16],
  [B12 · precise HALT], [20 cycles], [20 cycles], [ordered visibility], [Younger post-HALT state never becomes architectural.],
  [B05 · predictable loop], [64 cycles], [64 cycles], [unchanged], [The ROB buys precise retirement, not faster ALUs or RAM.],
  [33,377], [33,269], [−0.32% cycles], [The architectural gain is precise commitment; throughput changes only marginally.],
)


Out-of-order completion must not imply out-of-order architectural visibility. The reorder buffer records speculative work and exposes it in program order.

#text(weight: "bold", fill: k-green)[GOOD — B12 · correctness and recovery.] Consider `benchmarks/12_rob_precise_halt.asm`: a slow load, then halt, then younger instructions that must never become architecturally visible:

```asm
.data X 20 42
MAR_I X
RAM>A
HALT
LDI_A 99
LDI_B 88
```

The correct final state is

```text
A = 42
B = 0
```

and the complete implementations preserve it. Stages 15 and 16 both take 20 cycles in this measurement. The important relation is therefore not a speedup but

$"complete" != "commit".$

A younger µop may finish while the ROB still prevents it from becoming part of architectural history.

#text(weight: "bold", fill: k-red)[LIMIT — B05 · ordinary throughput.] The canonical limiting probe is the predictable branch loop, which takes 64 cycles at both stage 15 and stage 16. Two secondary throughput probes show the same absence of a direct ROB speedup:

```text
predictable branch       stage 15 = 64    stage 16 = 64
mixed two-wide ALU       stage 15 = 46    stage 16 = 46
store/load forwarding    stage 15 = 24    stage 16 = 24
```

This is expected. The ROB primarily purchases precise state, ordered retirement, and recoverability, not faster ALUs or faster RAM.

#text(weight: "bold", fill: k-blue)[Large workload.] Stage 15 takes 33,377 cycles and stage 16 takes 33,269, only about 1.003 times fewer. The small difference is workload-specific; the architectural reason for stage 16 is precise retirement.

== One compact reading of the whole ladder

The large workload gives the following transition picture:

```text
01 literal F/D/E         115,621 cycles   direct six-cycle program ROM
02 multicycle            137,569          more control phases; same ROM cost
03 hardwired             137,569          same schedule; explicit Boolean control
04 microcoded            141,196          flexible control, some sequencing cost
05 SRAM I$               103,288          same sequential core; cached instruction supply
06 three-stage            50,184          overlapped F/D/E on the same I$
07 naive five-stage       incorrect        deeper pipeline without hazards is unsound
08 interlocks             57,315          correctness restored with 11,455 stalls
09 forwarding             49,460          bypasses 6,019 ready values
10 prediction             47,304          535 predictions / 20 misses
11 two-wide               29,067          width now useful behind cached fetch
12 micro-ops              30,318          enabling representation; extra internal work
13 renaming               33,650          false-name freedom before OoO exploits it
14 out-of-order           33,634          OoO active; little whole-program gain here
15 multiple units + LSQ   33,377          focused LSQ cases improve; whole trace barely moves
16 ROB retirement         33,269          primarily precise architectural state
```

From the literal machine to the final machine the same large workload changes by

$115621 / 33269 approx 3.48$

times in cycle count. The memory-side and CPU-overlap effects are measured separately. Adding only SRAM instruction caching changes stage 4 to stage 5 by

$141196 / 103288 approx 1.37,$

while adding only three-stage overlap on top of the same cache changes stage 5 to stage 6 by

$103288 / 50184 approx 2.06.$

Once the cached three-stage baseline exists,

$50184 / 33269 approx 1.51.$

Thus the later machinery should not be read as a sequence of universal multiplicative accelerators. Each layer removes one particular limitation of the previous organization. It helps strongly only when that limitation lies on the workload's critical path. A predictor cannot help a program with no consequential branches; issue width cannot create independent instructions; out-of-order scheduling cannot shorten a serialized one-port RAM transaction; additional execution units do nothing when one dependency chain dominates; and a ROB may be essential even when it changes runtime by zero cycles.

This is the intended experimental meaning of the architecture ladder: the same ISA-visible program can expose very different internal bottlenecks, and the value of each new Fetch/Decode/Execute layer is conditional on the structure of the instruction stream rather than guaranteed by the existence of the hardware itself.

= Branch recovery in the renamed backend

When a renamed branch is dispatched, its in-flight entry records the current rename map. If that branch later resolves to a PC different from its predicted PC:

- restore the saved rename map;
- release fresh physical destinations allocated by all younger flushed instructions;
- delete all younger entries from the backend window;
- restart fetch at the actual target.

If the branch is entry $b$ in ordered window $Q$, recovery computes

$ Q'=(e_0,e_1,...,e_b) $

and restores

$ "map"'="checkpoint"_b. $

This is why a branch checkpoint belongs to rename state rather than only to the front-end predictor.

= Concrete capacities, widths, and latencies

The later architectures use these finite capacities:

- capacitor program store: 256 words of 16 bits, six-cycle direct read service;
- stage-5 through stage-16 instruction cache: 4 direct-mapped SRAM lines x 4 instruction words;
- I-cache cold/conflict refill: 9 cycles for four sequential words; a hit fits inside the fetch-stage clock period;
- stages 1--4 fetch directly from the capacitor program store; stages 5--16 fetch through this same I-cache;
- data memory: external `E-CAP-DATA-RAM256X8`, 256 bytes = 2048 primitive capacitor bits;
- display: $16 times 16$ one-bit pixels;
- logical rename resources: 5;
- physical registers: 64;
- stage-11 and stage-12 ordered queue capacity: 8 macro-instructions;
- stage-13 through stage-15 backend window capacity: 12;
- stage-16 ROB capacity: 16;
- stage-11 and stage-12 issue width: 2;
- stage-13 and stage-14 issue width: 2;
- stage-15 and stage-16 total issue budget: 3;
- renamed-backend dispatch width: 2;
- renamed-backend commit width: 2;
- stage-15/16 execution resources: two ALU slots, one single-port RAM slot, one branch slot;
- every real RAM read or write uses six fixed capacitor-memory service cycles;
- same-address repeated RAM accesses still cost the same six cycles; there is no cache or row-hit shortcut;
- store-to-load forwarding may bypass the RAM service entirely when the value is already present in the CPU-side LSQ; this is a CPU forwarding mechanism, not a faster RAM mode;
- other issued backend µops: 1 cycle.

These constants define this architecture ladder; they are not parameters of a particular commercial processor.

= Whole-program summary after the architecture-by-architecture pass

The following numbers are measured on the combined tour plus cellular-automaton program. The image contains 180 encoded instruction words, but loops cause 10,974 architectural instructions to retire in the correct complete implementations.

These measurements are not architectural constants; they are a reproducible trace of this particular workload and are included so that the mechanisms above can be connected to observable behavior.

```text
stage cycles   retired  CPI     stalls  fwd   pred/miss  uops   ooo   lsq  RAM    ROM-wait/reads   I$ hit/miss/fill
01    115621   10974   10.536       0      0      -          -      -     -   20226  65844/10974       -
02    137569   10974   12.536       0      0      -          -      -     -   20226  65844/10974       -
03    137569   10974   12.536       0      0      -          -      -     -   20226  65844/10974       -
04    141196   10974   12.866       0      0      -          -      -     -   20226  65844/10974       -
05    103288   10974    9.412       0      0      -          -      -     -   20226  27936/12416   10974/3104/3104
06     50184   10974    4.573       0      0      -          -      -     -   20226  29880/12416   11238/3607/3104
07   1000000  326914    3.059       0      0      -          -      -     -  461527 365406/153856 346148/57694/38464  unsafe
08     57315   10974    5.223   11455      0      -          -      -     -   20226  29957/12416   11238/3607/3104
09     49460   10974    4.507    1552   6019      -          -      -     -   20226  29957/12416   11238/3607/3104
10     47304   10974    4.311    1552   6019   535/20        -      -     -   20226  28062/12416   10977/3124/3104
11     29067   10974    2.649   18667      0   535/20    10976      0     -   20226  28114/12432   10977/3127/3108
12     30318   10974    2.763   20213      0   535/20    14603      0     -   20226  28115/12432   10987/3128/3108
13     33650   10974    3.066   20160      0   535/20    14604      0     0   20226  28072/12428   10989/3127/3107
14     33634   10974    3.065       0      0   535/20    14607   3746     0   20227  28070/12424   10985/3126/3106
15     33377   10974    3.041       0      0   535/20    14605   3716     1   20220  28034/12424   10981/3126/3106
16     33269   10974    3.032       0      0   535/20    14607   3767     1   20222  28034/12424   10987/3126/3106
```

Several points should be read from the trace together with the definitions, not in isolation.

- Stage 5 is the isolated cache experiment: the CPU remains sequential, while program-memory wait falls from 65,844 cycles at stage 4 to 27,936.
- Stage 6 keeps that cache and introduces only three-stage overlap, reducing the same complete workload from 103,288 to 50,184 cycles.
- Stage 7 is the intentional counterexample: on the dependent demonstration it runs with incorrect state and does not reach the intended halt within the measurement guard.
- Stage 8 restores correctness by inserting 11,455 stalls.
- Stage 9 retains the interlock but forwards 6,019 resource values, reducing stalls to 1,552.
- Stage 10 retains those data-hazard mechanisms and adds prediction; the run produces 535 predictions and 20 mispredictions.
- Stage 12 issues more µops than it retires macro-instructions because memory and pixel macros decompose into two operations.
- Stage 14 records thousands of cases where a younger ready operation issues ahead of the oldest blocked operation.
- Stage 15 is the first stage in this ladder with address-aware store-to-load forwarding. The large workload happens to contain only one forwarded load, so the focused store/load benchmark is the stronger demonstration: one of two physical RAM transactions disappears.
- Stage 16 preserves that backend while moving architectural visibility to ordered ROB retirement; this run records one LSQ-forwarded load and 20,222 capacitor-RAM service cycles.

The trace also shows that the mechanisms introduced by each stage are exercised by the workload. Instruction supply is no longer idealized: stages 1--4 serialize six-cycle reads from the capacitor program store, whereas stages 5--16 use the same SRAM I-cache and refill from that same backing store. Data RAM remains the same six-cycle capacitor memory throughout.

= The combined demonstration program

The default program has two parts.

== Microarchitecture tour loop

The first loop is compact and exercises several backend bottlenecks:

```text
MAR_I 240
ST_I 0

tour_loop:
    MAR_I 240
    LDI_B 85
    RAM>A
    ADDI 1
    A>RAM
    AND
    ORI 128
    A>B
    LDI_A 18
    LDI_A 52
    ADD
    MAR_I 242
    A>RAM
    MAR_I 240
    RAM>A
    CMPI 8
    JNZ tour_loop
```

It exists to make microarchitectural mechanisms visible:

- `RAM>A` followed immediately by `ADDI 1` creates a load-use RAW dependency;
- `AND` then `ORI 128` gives a dependent ALU chain suitable for forwarding;
- `MAR_I 240` and `LDI_B 85` provide independent work suitable for wider issue;
- consecutive `LDI_A 18` / `LDI_A 52` write the same architectural destination and therefore expose why renaming is useful;
- the repeated `JNZ` is taken many times and then not taken once, which trains the two-bit predictor and produces a characteristic loop-exit misprediction;
- stores and reloads make memory ordering/data dependencies visible;
- all implementations must nevertheless produce the same retired architectural state.

== Cellular automaton workload

After the tour loop, the program initializes a 16-cell row, a rule table, and repeatedly computes the next generation into a separate memory region while drawing a 16 by 16 result.

If the current row is $x_y : {0,...,15} arrow.r {0,1}$ and the rule table is $r : {0,...,7} arrow.r {0,1}$, define the neighbourhood index

$n_y(i) = 4 x_y(i-1) + 2 x_y(i) + x_y(i+1)$

with indices modulo 16. Then

$x_(y+1)(i) = r(n_y(i)).$

The display stores

$"Display"(y,i) = x_(y+1)(i)$

for 16 generations.

The second phase is larger than the tour loop: it repeatedly exercises loads, stores, arithmetic/bitwise operations, loops, conditional branches, unconditional jumps, and output operations, so differences in pipeline occupancy and speculation can be observed for many cycles.

= Architectural equivalence

Let $"CPU"_k$ denote architecture $k$ and let $P$ be the common program image. Define $"Ret"_k(P)$ as the sequence of ISA-visible states after each retired instruction.

Let

$ K_("correct")={1,2,3,4,5,6,8,9,10,11,12,13,14,15,16}. $

The intended correctness condition is

$ forall i,j in K_("correct"), quad "Ret"_i(P)="Ret"_j(P), $

up to differences in microarchitectural timing. Architecture 7 is not a member of $K_("correct")$: dependent programs expose its missing interlocks.

Cycle counts, queue occupancy, prediction statistics, and internal execution order may differ; architectural results must not.

= What fetch-decode-execute means after the evolution

The phrase can now be interpreted at several levels without contradiction.

For the first CPU,

$F arrow.r D arrow.r E$

is literally the global control-state sequence.

For a multicycle machine, each term names a set/path of smaller control states.

For a microcoded machine, those paths are microprograms.

For a pipeline, fetch/decode/execute name simultaneously active physical regions.

For a speculative out-of-order processor, fetch/decode still consume the ISA stream, but execution consumes a dynamically scheduled graph of renamed micro-operations, and retirement reconstructs the ISA-visible sequential history.

Hence fetch-decode-execute is not a lie. It is an architectural decomposition whose literal hardware interpretation changes as the implementation evolves.

= Cumulative architectural mechanisms

== Persistent CPU and external-memory boundary

Let $B_k$ be the complete board for stage $k$. Every stage contains exactly the same three top-level semantic roles,

$sigma_k[V_(B_k)] = {"cpu.core", "memory.program_rom", "memory.data_ram"}$

for $1 <= k <= 16$.

The ISA-visible CPU pins and the capacitor backing memories remain the same architectural environment. One memory-side structure changes at the stage-4 to stage-5 boundary: an SRAM I-cache is inserted between `cpu.core` and the unchanged capacitor program store.

The CPU-facing program-memory interface remains `ROM_ADDR/INSTR`. Boards 1--4 connect it directly to `E-CAP-PROGRAM-ROM`; boards 5--16 connect it to `E-CACHED-PROGRAM-ROM`, whose SRAM I-cache refills from the same capacitor store. The data-memory interface remains `RAM_ADDR/RAM_WDATA/RAM_WE/RAM_RDATA` plus the board clock on every stage.

== Cumulative hazard handling and prediction

Let $H_k$ be the represented hazard-handling mechanisms. The corrected ladder satisfies

$H_8 subset.eq H_9 subset.eq H_10.$

Stage 8 introduces dependency detection and interlocking; stage 9 retains them and adds forwarding; stage 10 retains both and adds prediction plus recovery. Prediction attacks the control hazard and therefore does not erase forwarding, which attacks data hazards.

Likewise, if $P_k$ is the represented speculative front-end mechanism set, then

${"branch.predictor", "branch.target", "frontend.next_pc", "branch.recovery"} subset.eq P_k$

for every $10 <= k <= 16$.

Widening, micro-operation decomposition, renaming, out-of-order issue, additional execution units, and the reorder buffer are cumulative changes behind that speculative front end.

== Intentional replacement at out-of-order issue

The transition from stage 13 to stage 14 is not pure set growth. Let $q_"in-order"$ denote the in-order issue role and let $Q_"ooo"$ denote the set consisting of issue queue, wakeup, and select roles. Then

$q_"in-order" in "Removed"_(13 arrow.r 14)$

and

$Q_"ooo" subset.eq "Added"_(13 arrow.r 14).$

Renaming remains present. What changes is the policy and machinery that choose which ready operation may execute.
