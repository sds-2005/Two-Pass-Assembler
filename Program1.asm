; ============================================================
;  program1.asm  —  Basic arithmetic + loop
;
;  What this does:
;    R0 = 0  (sum accumulator)
;    R1 = 5  (loop counter)
;  Loop: R0 = R0 + R1,  R1 = R1 - 1,  repeat until R1 == 0
;  Final result: R0 = 5+4+3+2+1 = 15
;
;  This tests: MOV, ADD, SUB, JZ, JMP, HALT
;              and forward+backward label resolution
; ============================================================

        MOV R0, #0      ; R0 = 0  (accumulator)
        MOV R1, #5      ; R1 = 5  (counter)

loop:
        ADD R0, R1      ; R0 = R0 + R1
        MOV R2, #1      ; R2 = 1  (we need a register to SUB by 1)
        SUB R1, R2      ; R1 = R1 - 1

        ; if R1 is now zero, jump to done
        JZ  done        ; <-- FORWARD REFERENCE: "done" not seen yet!
                        ;     Pass 1 already resolved this address.
        JMP loop        ; else keep looping

done:
        HALT