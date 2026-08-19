; A small realistic mix: memory latency, load-use, a predictable loop and ALU work.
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
