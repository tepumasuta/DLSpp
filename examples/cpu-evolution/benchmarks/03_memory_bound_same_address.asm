; Same-address reads are not cache hits. Every access pays CAP-RAM.
.data X 20 3
MAR_I X
RAM>A
RAM>B
RAM>A
RAM>B
RAM>A
RAM>B
RAM>A
RAM>B
ADD
HALT
