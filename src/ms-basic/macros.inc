; All macro definitions from m6502
; Manually converted to ca65 format

;.macro ROR WD
;    ROR WD
;.endmacro

ACRLF:        .macro
              .byte   13, 10
              .endm

SYNCHK:       .macro  Q
              LDA     # (\Q)
              JSR     .kbank SYNCHR
              .endm

DT:           .macro  Q
              .byte   \Q
              .endm

LDWD:         .macro  WD
              LDA     \WD
              LDY     \WD + 1
              .endm

LDWDI:        .macro  WD
              LDA     #.byte0 \WD
              LDY     #.byte1 \WD
              .endm

LDWX:         .macro  WD
              LDA     \WD
              LDX     \WD+1
              .endm

LDWXI:        .macro  WD
              LDA     #.byte0 \WD
              LDX     #.byte1 \WD
              .endm

LDXY:         .macro  WD
              LDX     \WD
              LDY     \WD+1
              .endm

LDXYI:        .macro  WD
              LDX     #.byte0 \WD
              LDY     #.byte1 \WD
              .endm

STWD:         .macro  WD
              STA     \WD
              STY     \WD+1
              .endm

STWX:         .macro  WD
              STA     \WD
              STX     \WD+1
              .endm

STXY:          .macro  WD
              STX     \WD
              STY     \WD+1
              .endm

CLR:          .macro  WD
              LDA     #0
              STA     \WD
              .endm

COM:          .macro  WD
              LDA     \WD
              EOR     #0xff
              STA     \WD
              .endm

PULWD:        .macro  WD
              PLA
              STA     \WD
              PLA
              STA     \WD+1
              .endm

PSHWD:        .macro  WD
              LDA     \WD+1
              PHA
              LDA     \WD
              PHA
              .endm

JEQ:          .macro  WD
              BNE     10$
              JMP     .kbank \WD
10$:
              .endm

JNE:          .macro  WD
              BEQ     10$
              JMP     .kbank \WD
10$:
              .endm

BCCA:         .macro  Q             ;BRANCHES THAT ALWAYS BRANCH
              BCC     \Q             ;THESE ARE USED ON THE 6502 BECAUSE
              .endm                 ;THERE IS NO UNCONDITIONAL BRANCH
BCSA:         .macro  Q
              BCS     \Q
              .endm
BEQA:         .macro  Q
              BEQ     \Q
              .endm
BNEA:         .macro  Q
              BNE     \Q
              .endm
BMIA:         .macro  Q
              BMI     \Q
              .endm
BPLA:         .macro  Q
              BPL     \Q
              .endm
BVCA:         .macro  Q
              BVC     \Q
              .endm
BVSA:         .macro  Q
              BVS     \Q
              .endm
INCW:         .macro  R
              INC     \R
              BNE     +
              INC     \R+1
+
              .endm

SKIP1:        .macro
              .byte   0x24          ; BIT ZERO PAGE TRICK.
              .endm

SKIP2:        .macro
              .byte   0x2c          ; BIT ABS TRICK.
              .endm

ADR:          .macro  WD
              .word   .word0 (\WD)
              .endm

; - On line 1250, DCE
