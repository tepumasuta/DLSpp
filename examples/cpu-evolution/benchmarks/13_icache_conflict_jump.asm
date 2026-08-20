; Each executed instruction starts a different line that maps to I$ index 0.
; Only the first word is used before jumping away, so every four-word refill
; fetches three words that will be discarded by the next conflicting line.
JMP block1
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
block1:
JMP block2
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
block2:
JMP block3
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
block3:
JMP done
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
done:
HALT
