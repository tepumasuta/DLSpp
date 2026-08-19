; Mostly-taken loop: friendly to the two-bit predictor.
LDI_A 0
loop:
ADDI 1
CMPI 24
JNZ loop
HALT
