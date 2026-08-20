; CPU 1 uses the same numeric address without aliasing CPU 0 in MC-01.
.data INPUT1 32 11

MAR_I INPUT1
RAM>A
ADDI 9
A>RAM
HALT
