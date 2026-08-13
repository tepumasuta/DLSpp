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

#align(center)[
  #text(size: 20pt, weight: "bold")[From NAND to Microcoded Control]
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

Data memory is fixed across the four CPU architectures built so far. It is not a cache and does not gain banks, row-hit optimizations, or another memory hierarchy as the CPU changes.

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

Every `BOARD-01` through `BOARD-04` keeps data RAM outside the CPU and has the same three persistent top-level objects:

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

These buses are the saved board-level memory interface. Across `BOARD-01` through `BOARD-04`, the external memories stay in the same architectural role while the CPU organization changes.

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

== Fixed capacitor program memory

Instruction storage is kept fixed across the current four-architecture F/D/E sequence as well. The CPU sees a read-only program-memory interface during execution; the teaching implementation stores the program bits as ideal capacitor charges rather than as a decoder/constant pseudo-ROM.

At the board level every `BOARD-01` through `BOARD-04` contains the same external `E-CAP-PROGRAM-ROM` and exactly two CPU/program-memory connections:

```text
CPU.ROM_ADDR  ->  CAP-ROM.ADDR
CPU.INSTR     <-  CAP-ROM.INSTR
```

The small explorable board ROM preserves the old 16-address by 8-bit demonstration truth table exactly. Each distinct `E-CAPROMWORD8-*` word contains eight primitive `CAPACITOR` instances, one stored charge per output bit, and a selector tree chooses the addressed word. There is no CPU write path.


This component is called a ROM because the CPU interface is read-only while the program executes. Physically, capacitor charge is volatile storage rather than a nonvolatile mask-ROM cell. Leakage and refresh are omitted here; memory technology is kept fixed while Fetch/Decode/Execute changes.

The `E-MICROCODE-ROM` inside architecture 4 is a separate control-store object. It remains a gate-coded control table in this project and should not be confused with the fixed external program memory shared by all four boards built so far.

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

The four current implementations are intended to realize the same ISA-visible transition relation over $S$, while differing in how control and datapath work are organized internally.

= Instruction set architecture

The compact architectural state above is extended below to a complete ISA-visible state for the four CPU architectures built so far.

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

The fixed capacitor program store described above realizes this read-only image at board level; $P$ is the ISA-level mapping.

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

The assembler also accepts long underscore-separated names such as `JUMP_IF_ZERO`, `BITWISE_AND_CONST`, and `A_TO_RAM_ADDRESS`. These are source-language aliases only; they encode the same ISA operations specified below.

== Flag function

For an integer-wide intermediate $w$ and its low byte

$ r = w mod 256, $

the specification uses

$ Z(r) = cases(1 "if" r=0, 0 "otherwise"), $

$ N(r) = cases(1 "if" (r and 128) != 0, 0 "otherwise"). $

For addition and left shift,

$ C(w) = cases(1 "if" w >= 256, 0 "otherwise"). $

Subtraction is defined over the unsigned byte operands before reduction to a byte. Consequently the carry bit acts as a borrow indication:

$ C_("sub")(x,y) = cases(1 "if" x<y, 0 "otherwise"). $

The compare instructions update $Z,N,C$ from the subtraction result but do not write $A$.

== Complete instruction transition relation

The following cases define the operations accepted by the ISA and assembler. In every case, state components not explicitly mentioned remain unchanged.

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

This explicit transition relation is the architectural contract for the four CPU architectures built so far.

= Architecture evolution

The current ladder contains architectures 1 through 4. Each section records the hardware organization that exists at this point in the project.

The ladder is cumulative except where a section explicitly describes a replacement. The ISA-visible program interface and the two external memories remain fixed. Every current board has the same external shape

```text
CAP PROGRAM MEMORY  <->  CPU  <->  CAP DATA RAM
```

and the data RAM is the same one-port 256 x 8 capacitor store. Every physical data-memory read or write occupies six fixed service cycles.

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

== Architecture 3: hardwired control

=== Architectural problem and new structure

Let $o$ be opcode bits and $q$ control-state bits. The control word is a Boolean function

$C = f(o,q).$

Every output bit of $C$ can be represented in disjunctive normal form and therefore as an AND/OR network or PLA. A transition such as

$"next"_("LD"_1) = "LD"_0$

is literally a Boolean equation implemented by gates.

== Architecture 4: microcoded control

=== Architectural problem and new structure

Instead of implementing $f$ as a large custom gate network, store control words in a control memory. Introduce the microprogram counter $mu "PC"$:

$mu I = "ROM"_mu[mu "PC"].$

A microinstruction contains datapath control plus next-$mu "PC"$ information. An ISA instruction therefore selects an entry point into a microprogram

$I arrow.r (mu I_0, mu I_1, ..., mu I_k).$

Fetch/decode/execute now names groups of microinstructions rather than indivisible hardware actions.
