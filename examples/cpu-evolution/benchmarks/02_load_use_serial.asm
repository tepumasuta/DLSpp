; Worst case for a simple pipeline: every RAM load is consumed immediately.
.data X 20 7
MAR_I X
RAM>A
ADDI 1
A>B
RAM>A
ADD
RAM>A
ADD
HALT
