; Same-address store followed by load. Stage 14+ may forward from the LSQ,
; avoiding a second six-cycle capacitor-RAM service.
MAR_I 42
LDI_A 69
A>RAM
RAM>B
ADD
HALT
