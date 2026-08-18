; The load is long. The immediately following ADDI depends on A and blocks
; an in-order scheduler, while the younger B/MAR work is independent.
; OoO issue can step around the blocked ADDI and overlap that work with RAM.
.data X 20 11
MAR_I X
RAM>A
ADDI 1
LDI_B 9
MAR_I 31
B>RAM
LDI_B 10
ADDI 2
HALT
