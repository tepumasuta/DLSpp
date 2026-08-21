; CPU 1 also reads even addresses, so both request bank 0.
LDI_A 0
MAR_I 8
RAM>B
ADD
MAR_I 10
RAM>B
ADD
MAR_I 12
RAM>B
ADD
MAR_I 14
RAM>B
ADD
HALT
