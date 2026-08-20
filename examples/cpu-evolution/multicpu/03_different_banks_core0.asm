; CPU 0 reads even addresses: bank 0.
; Core 0's data directives initialize the shared image for both CPUs.
.data EVEN0 0 3
.data ODD0 1 5
.data EVEN1 2 7
.data ODD1 3 11
.data EVEN2 4 13
.data ODD2 5 17
.data EVEN3 6 19
.data ODD3 7 23

LDI_A 0
MAR_I EVEN0
RAM>B
ADD
MAR_I EVEN1
RAM>B
ADD
MAR_I EVEN2
RAM>B
ADD
MAR_I EVEN3
RAM>B
ADD
HALT
