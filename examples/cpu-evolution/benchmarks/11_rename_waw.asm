; Two writes to the same architectural name expose a WAW name dependency.
; Renaming gives the writes distinct physical destinations, although stage 13
; still issues in order and therefore need not become faster yet.
LDI_A 18
LDI_A 52
LDI_B 7
ADD
HALT
