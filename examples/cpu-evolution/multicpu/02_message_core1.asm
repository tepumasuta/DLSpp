; Consumer: fixed boot-time delay, then read the producer's shared byte.
; Static images are sufficient here; an OS scheduler is not required.
LDI_B 0
LDI_B 0
LDI_B 0
LDI_B 0
MAR_I 200
RAM>A
HALT
