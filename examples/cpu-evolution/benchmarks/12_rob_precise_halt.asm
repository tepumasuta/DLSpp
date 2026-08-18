; Younger instructions after HALT must never become architecturally visible.
; The load is slow enough for younger work to be in flight before HALT retires.
.data X 20 42
MAR_I X
RAM>A
HALT
LDI_A 99
LDI_B 88
