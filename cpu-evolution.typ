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

Data memory is fixed across the fifteen CPU architectures built so far. It is not a cache and does not gain banks, row-hit optimizations, or another memory hierarchy as the CPU changes.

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

Crucially, data RAM is not hidden inside the CPU model. Every `BOARD-01` through `BOARD-15` has the same three persistent top-level objects:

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

== Fixed capacitor program memory

Instruction storage is kept fixed across the current fifteen-architecture F/D/E sequence as well. The CPU sees a read-only program-memory interface during execution; the teaching implementation stores the program bits as ideal capacitor charges rather than as a decoder/constant pseudo-ROM.

At the board level every `BOARD-01` through `BOARD-15` contains the same external `E-CAP-PROGRAM-ROM` and exactly two CPU/program-memory connections:

```text
CPU.ROM_ADDR  ->  CAP-ROM.ADDR
CPU.INSTR     <-  CAP-ROM.INSTR
```

The small explorable board ROM preserves the old 16-address by 8-bit demonstration truth table exactly. Each distinct `E-CAPROMWORD8-*` word contains eight primitive `CAPACITOR` instances, one stored charge per output bit, and a selector tree chooses the addressed word. There is no CPU write path.

This component is called a ROM because the CPU interface is read-only while the program executes. Physically, capacitor charge is volatile storage rather than a nonvolatile mask-ROM cell. Leakage and refresh are omitted here; memory technology is kept fixed while Fetch/Decode/Execute changes.

The `E-MICROCODE-ROM` inside architecture 4 is a separate control-store object. It remains a gate-coded control table in this project and should not be confused with the fixed external program memory shared by all fifteen boards built so far.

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

The correctness requirement applies to implementations 1--5 and 7--15: they should induce the same ISA-visible sequence of retired state transitions even when their internal ordering differs. Architecture 6 is excluded because its five-stage pipeline has no RAW-hazard handling.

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

= Architecture evolution and contracts

The current ladder contains architectures 1 through 15. Each section records the hardware organization and the executable contract now implemented by the C++ model.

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

=== Architectural execution contract

The architecture uses three rising-edge phases per instruction. An instruction is fetched when no current instruction is active. On the first phase the instruction register is updated. On the third phase operands are latched, the complete instruction effect is evaluated, and the effect is committed.

Thus, ignoring the transient in-flight instruction state,

$ "phase" in {0,1,2}, quad "phase"'=("phase"+1) mod 3. $

Exactly one instruction can be current, and no younger instruction exists concurrently.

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

== Architecture 5: three-stage pipeline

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

== Architecture 6: five-stage pipeline without hazard handling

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

Stage 6 has neither hazard interlocking nor forwarding. ID may therefore latch a stale architectural operand while an older writer is still in EX or MEM. It is not observationally equivalent on dependent programs; stage 7 adds the missing interlock.

== Architecture 7: RAW interlocks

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

== Architecture 8: forwarding / bypass

=== Architectural problem and new structure

Many RAW dependencies need not wait for writeback. Let an ALU operand multiplexer choose among register-file value, EX/MEM result, and MEM/WB result.

A typical forwarding condition, where $w_E$ means that the older stage writes a register, $d_E$ is its destination, and $s_1$ is the younger source, is

$F_"EX" = w_E and (d_E = s_1).$

The forwarding network changes where operands come from, not the architectural semantics of the instruction.

=== Architectural execution contract

Stage 8 retains the stage-7 interlock. For each requested resource bit, candidate producers are searched in the fixed order EX first, then MEM, so the youngest older producer wins. A value is forwardable only when its effect is ready *and* that effect actually contains the requested write.

For resource $r$,

If $r in W_o$, it is forwardable exactly when the producer effect is ready and actually contains the write of $r$. Resources not written by that producer impose no forwarding constraint.

A remaining unavailable overlap still stalls. Thus forwarding reduces, rather than removes, the interlock.

== Architecture 9: branch prediction and recovery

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

== Architecture 10: two-wide in-order superscalar issue

=== Architectural problem and new structure

Fetch/decode two instructions per cycle. Same-group dependency logic must test, for example,

$d_0 = s_(1,1) or d_0 = s_(1,2).$

If independent and execution resources exist, both instructions may issue together. Width therefore introduces both duplicated datapath resources and a growing comparison/selection network.

=== Architectural execution contract

Stage 10 replaces the fixed five-slot pipeline representation with an ordered queue of capacity 8. The front end fetches up to two macro-instructions while space exists. Retirement width and issue width are both 2.

Issue remains strictly in program order: if the oldest waiting instruction cannot issue, no younger instruction may pass it. Register-like RAW dependencies may receive completed older values directly. Data-memory and display operations are conservatively kept in order with older unfinished memory/display operations.

The issue predicate can be summarized as

Equivalently, an instruction may issue only if it is the oldest waiting instruction, its sources are ready, its memory ordering condition is safe, and fewer than two operations have issued in the current cycle.

== Architecture 11: micro-op decomposition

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

== Architecture 12: register renaming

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

Stage 12 dispatches up to two macros per cycle into an ordered backend window of capacity 12. Issue width is 2 and remains in order. Renaming removes name dependencies, but a younger ready operation still cannot pass a blocked older one.

== Architecture 13: out-of-order issue

=== Architectural problem and new structure

An issue-queue entry stores source tags and ready bits. If a completed result broadcasts tag $p$, waiting entry $i$ updates

$"ready"_(i,j)^+ = "ready"_(i,j) or ("tag"_(i,j)=p).$

A micro-op is issuable when

$"ready"_(i,1) and "ready"_(i,2) and "FUAvailable"_i.$

Execution order is therefore governed by a dynamically evolving dependency graph rather than program order.

=== Architectural execution contract

Stage 13 retains the stage-12 rename map, physical register file, free-list behavior, µops, two-wide dispatch, prediction, and ordered completion bookkeeping. The change is the issue policy.

An in-flight instruction's physical sources are ready when

An in-flight instruction is source-ready exactly when every logical resource it reads names a physical source tag whose PRF ready bit is set.

When an effect completes, its fresh physical destinations are written and marked ready. The issue scan may then select a younger ready instruction even if an older instruction is blocked. Each such selection is an out-of-order issue event.

Memory operations remain conservative at this stage: a younger data-memory operation waits while *any* older data-memory instruction is still present ahead of it in the ordered backend window. In particular, an older store being internally `done` is not enough, because architectural memory changes only when that store reaches ordered completion. Thus stage 13 introduces register-dataflow reordering without address-based load/store disambiguation and preserves program order for memory visibility.

== Architecture 14: multiple execution units and LSQ

=== Architectural problem and new structure

Let $U={"ALU"_0,"ALU"_1,"LSU","MUL",...}$ be execution resources. Scheduling becomes a matching problem between ready operations and compatible available units. Several older/younger instructions can execute concurrently when their dependencies and resource requirements permit it.

=== Architectural execution contract

Stage 14 keeps out-of-order wakeup/select and raises the total issue budget to 3. Per cycle the simplified resources are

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

== Architecture 15: ROB and precise retirement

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

Stage 15 retains the stage-14 units and LSQ rules, expands the ordered window capacity from 12 to 16, and makes the architectural visibility boundary precise.

Up to two completed head entries may commit per cycle. If the head is not complete, younger completed entries wait. For ROB sequence $(e_0,e_1,...)$,

$ "commit"(e_i) => "done"(e_i) and forall j<i, "committed"(e_j). $

Fresh physical destinations update the committed rename map at commit, and superseded physical registers are released only after they are no longer referenced by speculative or committed maps.

All four renamed back ends keep architectural state ordered. Physical-register writeback may complete speculatively in stages 12--15, but architectural state changes only when the corresponding instruction reaches the head of the ordered backend window and completes. Stages 12--14 therefore differ from stage 15 in scheduling resources and ROB capacity, not by exposing speculative register values as architectural state. Stores and display-pixel side effects are likewise applied only at ordered completion. A retired `HALT` squashes every younger renamed instruction and restores the speculative rename map to the committed map, so instructions fetched after `HALT` cannot leak state.

== One compact reading of the whole ladder

The large workload gives the following transition picture:

```text
01 literal F/D/E          49,777 cycles
02 multicycle             71,725       more cycles; smaller/regular control steps
03 hardwired              71,725       same schedule; explicit Boolean control
04 microcoded             75,352       flexible control, some sequencing cost
05 three-stage            28,838       large throughput gain from overlap
06 naive five-stage       incorrect    deeper pipeline without hazards is unsound
07 interlocks             44,438       correctness restored with 15,598 stalls
08 forwarding             30,392       1.46x versus stage 7
09 prediction             29,426       only 1.033x versus stage 8 here
10 two-wide               24,115       1.22x versus stage 9, not 2x
11 micro-ops              25,916       enabling representation; extra internal work
12 renaming               27,470       false-name freedom before OoO exploits it
13 out-of-order           26,434       only 1.039x versus stage 12
14 multiple units + LSQ   21,320       1.24x; some RAM requests disappear via forwarding
15 ROB retirement         20,950       1.018x; primarily precise architectural state
```

From the literal machine to the final machine the same large workload changes by

$49777 / 20950 approx 2.38$

times in cycle count. More revealingly, once basic three-stage overlap already exists,

$28838 / 20950 approx 1.38.$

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

- program memory: 256 words of 16 bits;
- data memory: external `E-CAP-DATA-RAM256X8`, 256 bytes = 2048 primitive capacitor bits;
- display: $16 times 16$ one-bit pixels;
- logical rename resources: 5;
- physical registers: 64;
- stage-10 and stage-11 ordered queue capacity: 8 macro-instructions;
- stage-12 through stage-14 backend window capacity: 12;
- stage-15 ROB capacity: 16;
- stage-10 and stage-11 issue width: 2;
- stage-12 and stage-13 issue width: 2;
- stage-14 and stage-15 total issue budget: 3;
- renamed-backend dispatch width: 2;
- renamed-backend commit width: 2;
- stage-14/15 execution resources: two ALU slots, one single-port RAM slot, one branch slot;
- every real RAM read or write uses six fixed capacitor-memory service cycles;
- same-address repeated RAM accesses still cost the same six cycles; there is no cache or row-hit shortcut;
- store-to-load forwarding may bypass the RAM service entirely when the value is already present in the CPU-side LSQ; this is a CPU forwarding mechanism, not a faster RAM mode;
- other issued backend µops: 1 cycle.

These constants define this architecture ladder; they are not parameters of a particular commercial processor.
