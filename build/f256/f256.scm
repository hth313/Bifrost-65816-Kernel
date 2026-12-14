(define memories
  '(
    ;; -----------------------------------------------------------------
    ;; Bank $00: Minimal presence (Direct Page, Stack, Vectors, JSL Gate)
    ;; Adjust ranges to avoid your Calypsi remote debugger stub region.
    ;; -----------------------------------------------------------------
    (memory DirectPage (address (#x000100 . #x0001ff))
            (section ztiny zdata zbss))

    ;; Dedicated direct-page slice for MS BASIC (isolated from C ztiny)
    (memory BasicZeroPage (address (#x000200 . #x0002ff))
            (section basic_zp))

    ;; Hardware stack (Shared or split between Kernel/C and MS BASIC)
    (memory Stack (address (#x000300 . #x0004ff))
            (section stack))

    ;; Fixed Bank $00 gateway for JSL jump table & 65816 hardware vectors
    ;; (Assuming RAM-loaded kernel during debug; move to #x00e000-#x00ffff for ROM)
    (memory Bank0Gate (address (#x000500 . #x0005ff))
            (section jumptable))

    (memory Vectors (address (#x00ffe0 . #x00ffff))
            (section vectors))

    ;; -----------------------------------------------------------------
    ;; Bank $01: Kernel Code + Kernel Data + MS BASIC (64K self-contained)
    ;; Compact code model (16-bit near calls inside Bank $01)
    ;; Medium data model (16-bit near data inside Bank $01, far pointers allowed)
    ;; -----------------------------------------------------------------
    (memory KernelBank (address (#x010000 . #x01ffff))
            (section
              ;; Startup & Kernel C/ASM code
              (startup #x010000)
              code
              cnear
              switch
              cdata
              data_init_table

              ;; MS BASIC placed inside its own namespace/sections in the same bank
              basic_code
              basic_data

              ;; Kernel & BASIC read-write data (RAM-resident; use scatter-load if ROM)
              near
              bss
              basic_bss
              (heap (#x01c000 . #x01ffff))))
  ))
