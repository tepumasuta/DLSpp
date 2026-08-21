; CPU 0 reads even addresses in bank 0.
.data C0A 0 3
.data C0B 2 7
.data C0C 4 13
.data C0D 6 19
.data C1A 8 5
.data C1B 10 11
.data C1C 12 17
.data C1D 14 23

LDI_A 0
MAR_I C0A
RAM>B
ADD
MAR_I C0B
RAM>B
ADD
MAR_I C0C
RAM>B
ADD
MAR_I C0D
RAM>B
ADD
HALT
