; Some adjacent instructions are independent, others immediately depend.
; Superscalar width helps, but nowhere near ideal 2x.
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
