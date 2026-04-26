# Two-Pass Assembler

A two-pass assembler written in C++ for a custom SAP-1 inspired 8-bit ISA.  
Converts `.asm` source files into binary `.bin` output files.

---

## Architecture Overview

| Property | Detail |
|---|---|
| Registers | R0, R1, R2, R3 (4 general purpose) |
| Memory | 256 bytes (addresses 0x00 to 0xFF) |
| Instruction size | Fixed 2 bytes (opcode + operand) |
| Flags | Zero flag, Carry flag |

---

## Instruction Set

| Mnemonic | Encoding | Description |
|---|---|---|
| `MOV Rd, #imm` | `[0x01\|(d<<6), imm]` | Rd = immediate value |
| `MOV Rd, Rs` | `[0x02, (d<<2)\|s]` | Rd = Rs (register copy) |
| `ADD Rd, Rs` | `[0x03, (d<<2)\|s]` | Rd = Rd + Rs |
| `SUB Rd, Rs` | `[0x04, (d<<2)\|s]` | Rd = Rd - Rs |
| `AND Rd, Rs` | `[0x05, (d<<2)\|s]` | Rd = Rd & Rs |
| `OR  Rd, Rs` | `[0x06, (d<<2)\|s]` | Rd = Rd \| Rs |
| `JMP addr` | `[0x07, addr]` | PC = addr |
| `JZ  addr` | `[0x08, addr]` | if zero_flag: PC = addr |
| `JC  addr` | `[0x09, addr]` | if carry_flag: PC = addr |
| `LOAD Rd, addr` | `[0x0A, (d<<6)\|(addr&0x3F)]` | Rd = mem[addr] |
| `STORE Rs, addr` | `[0x0B, (s<<6)\|(addr&0x3F)]` | mem[addr] = Rs |
| `PUSH Rs` | `[0x0C, s]` | stack push |
| `POP Rd` | `[0x0D, d]` | stack pop |
| `CALL addr` | `[0x0E, addr]` | push PC, jump to addr |
| `RET` | `[0x0F, 0x00]` | pop PC, return |
| `HALT` | `[0xFF, 0x00]` | stop execution |

Registers: `R0=0, R1=1, R2=2, R3=3`

---

## Assembler Directives

| Directive | Description |
|---|---|
| `.org N` | Set current address to N |
| `.db N` | Emit one raw byte N into output |
| `label:` | Define a label at the current address |
| `; comment` | Rest of line is ignored |

Numeric literals support decimal (`42`), hex (`0xFF`), and binary (`0b1010`).  
Immediate values are prefixed with `#` (e.g. `MOV R0, #5`).

---

## How It Works — Two Pass Design

### Why Two Passes?
When the assembler sees `JMP done` on line 1, it hasn't seen the label `done` yet and doesn't know its address. Two passes solve this:

**Pass 1 — Scout Run**
- Walk every line and count bytes without encoding anything
- Record every label and its byte address into a symbol table
- Every instruction = 2 bytes, `.db` = 1 byte, `.org` resets the counter

**Pass 2 — Emit Run**
- Walk every line again
- Now all labels are resolved — look up `done` in symbol table → get address → encode
- Push encoded bytes into the output vector
- Write output vector to `.bin` file

---

## Build

```bash
g++ -std=c++17 -o assembler assembler.cpp
```

---

## Usage

```bash
# assemble Program1.asm → output.bin
./assembler 1 output.bin

# assemble Program2.asm → output.bin
./assembler 2 output.bin

# verbose mode — prints symbol table and hex dump
./assembler 1 output.bin --verbose
./assembler 2 output.bin --verbose
```

---

## Example Programs

### Program1.asm — Arithmetic Loop
Computes the sum 1+2+3+4+5 = 15 using a countdown loop.  
Tests: `MOV`, `ADD`, `SUB`, `JZ`, `JMP`, `HALT`, forward and backward label resolution.

**Verbose output:**
```
-- Symbol Table --
  LOOP                0x04
  DONE                0x0e
------------------

-- Hex Dump --
Address | Bytes
0x00  |  01 00       MOV R0, #0
0x02  |  41 05       MOV R1, #5
0x04  |  03 01       ADD R0, R1
0x06  |  81 01       MOV R2, #1
0x08  |  04 06       SUB R1, R2
0x0a  |  08 0e       JZ  done
0x0c  |  07 04       JMP loop
0x0e  |  ff 00       HALT

[OK] 16 bytes written to output.bin
```

### Program2.asm — Subroutine + Data Section
Loads a value from memory, doubles it via a subroutine, stores the result back.  
Tests: `CALL`, `RET`, `LOAD`, `STORE`, `.db`, `.org`, subroutine flow.

**Verbose output:**
```
-- Symbol Table --
  DOUBLE              0x08
------------------

-- Hex Dump --
Address | Bytes
0x00  |  0a 20       LOAD  R0, 0x20
0x02  |  0e 08       CALL  double
0x04  |  0b 21       STORE R0, 0x21
0x06  |  ff 00       HALT
0x08  |  03 00       ADD R0, R0
0x0a  |  0f 00       RET
0x0c  |  00 00       (padding from .org 0x20)
...
0x20  |  07 00       .db 7 / .db 0

[OK] 34 bytes written to output.bin
```

---

## Error Handling

The assembler throws descriptive errors with line numbers:

```
[ERROR] Line 5: duplicate label 'LOOP'
[ERROR] Line 12: unknown mnemonic 'MVO'
[ERROR] Line 8: invalid register 'R5'
[ERROR] Line 3: literal out of byte range
[ERROR] Line 20: pc out of memory limits
```

---

## Project Structure

```
.
├── assembler.cpp    — full assembler source
├── Program1.asm     — example: arithmetic loop
├── Program2.asm     — example: subroutine + data section
└── README.md
```