; ============================================================
;  program2.asm  —  Subroutine call + data section
;
;  Demonstrates: CALL, RET, PUSH, POP, LOAD, STORE, .db, .org
;
;  What this does:
;    1. Loads a value from memory address 0x20 into R0
;    2. Calls a "double" subroutine (R0 = R0 + R0)
;    3. Stores result back to address 0x21
;    4. HALTs
; ============================================================

.org 0x00               ; start at address 0

        LOAD  R0, 0x20  ; R0 = mem[0x20]  (load the value we stored below)
        CALL  double    ; call subroutine — pushes return address, jumps
        STORE R0, 0x21  ; mem[0x21] = R0  (store result)
        HALT

; ── subroutine ───────────────────────────────────────────────
;  "double": doubles R0 (R0 = R0 + R0), then returns
double:
        ADD R0, R0      ; R0 = R0 * 2
        RET             ; pop return address, jump back

; ── data section ─────────────────────────────────────────────
.org 0x20               ; jump forward in address space to 0x20
.db  7                  ; mem[0x20] = 7  (the input value)
.db  0                  ; mem[0x21] = 0  (result will be stored here)