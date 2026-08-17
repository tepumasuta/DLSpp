; Combined microarchitecture tour + SebLague cellular-automaton demo.
; The warm-up loop exposes RAW/load-use hazards,
; forwarding, memory latency, superscalar issue, renaming, branch prediction,
; misprediction recovery, and retirement before the larger CA workload begins.

    MAR_I 240
    ST_I 0

tour_loop:
    MAR_I 240      ; independent of the next B immediate
    LDI_B 85       ; second issue lane candidate
    RAM>A           ; load counter
    ADDI 1          ; immediate load-use RAW hazard
    A>RAM            ; store updated counter
    AND              ; dependent ALU chain
    ORI 128          ; forwarding candidate
    A>B
    LDI_A 18         ; first destination for A
    LDI_A 52         ; second destination: rename/WAW demonstration
    ADD              ; consume newest A and B
    MAR_I 242
    A>RAM
    MAR_I 240
    RAM>A
    CMPI 8
    JNZ tour_loop    ; mostly taken; exit is the characteristic misprediction

; Original cellular-automaton workload follows.
    MAR_I 0
    ST_I 1
    MAR_I 1
    ST_I 1
    MAR_I 2
    ST_I 1
    MAR_I 3
    ST_I 0
    MAR_I 4
    ST_I 0
    MAR_I 5
    ST_I 1
    MAR_I 6
    ST_I 1
    MAR_I 7
    ST_I 0
    MAR_I 8
    ST_I 0
    MAR_I 9
    ST_I 0
    MAR_I 10
    ST_I 1
    MAR_I 11
    ST_I 1
    MAR_I 12
    ST_I 1
    MAR_I 13
    ST_I 1
    MAR_I 14
    ST_I 1
    MAR_I 15
    ST_I 0
    MAR_I 32
    ST_I 0
    MAR_I 33
    ST_I 0
    MAR_I 34
    ST_I 0
    MAR_I 35
    ST_I 1
    MAR_I 36
    ST_I 1
    MAR_I 37
    ST_I 1
    MAR_I 38
    ST_I 1
    MAR_I 39
    ST_I 0
    MAR_I 40
    ST_I 0
    MAR_I 41
    ST_I 0

main_loop:
    MAR_I 40
    RAM>A
    A>MAR
    RAM>B
    SUBI 1
    ANDI 15
    A>MAR
    RAM>A
    SHL
    OR
    SHL
    A>B
    MAR_I 40
    RAM>A
    ADDI 1
    ANDI 15
    A>MAR
    RAM>A
    OR
    ADDI 32
    A>MAR
    RAM>B
    MAR_I 40
    RAM>A
    ADDI 16
    A>MAR
    B>RAM
    B>DISP
    MAR_I 41
    RAM>B
    MAR_I 40
    RAM>A
    PIXEL
    ADDI 1
    ANDI 15
    A>RAM
    JNZ continue_loop
    B>A
    ADDI 1
    MAR_I 41
    A>RAM
    CMPI 16
    JZ done
    MAR_I 16
    RAM>A
    MAR_I 0
    A>RAM
    MAR_I 17
    RAM>A
    MAR_I 1
    A>RAM
    MAR_I 18
    RAM>A
    MAR_I 2
    A>RAM
    MAR_I 19
    RAM>A
    MAR_I 3
    A>RAM
    MAR_I 20
    RAM>A
    MAR_I 4
    A>RAM
    MAR_I 21
    RAM>A
    MAR_I 5
    A>RAM
    MAR_I 22
    RAM>A
    MAR_I 6
    A>RAM
    MAR_I 23
    RAM>A
    MAR_I 7
    A>RAM
    MAR_I 24
    RAM>A
    MAR_I 8
    A>RAM
    MAR_I 25
    RAM>A
    MAR_I 9
    A>RAM
    MAR_I 26
    RAM>A
    MAR_I 10
    A>RAM
    MAR_I 27
    RAM>A
    MAR_I 11
    A>RAM
    MAR_I 28
    RAM>A
    MAR_I 12
    A>RAM
    MAR_I 29
    RAM>A
    MAR_I 13
    A>RAM
    MAR_I 30
    RAM>A
    MAR_I 14
    A>RAM
    MAR_I 31
    RAM>A
    MAR_I 15
    A>RAM
continue_loop:
    JMP main_loop

done:
    HALT
