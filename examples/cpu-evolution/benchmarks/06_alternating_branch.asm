; The first JZ alternates T/NT as the countdown parity flips.
; This pattern is unfriendly to a simple two-bit local predictor.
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
