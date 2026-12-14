(define memories
  '(
    ;; -----------------------------------------------------------------
    ;; MS BASIC uses the 6502 0100 stack page.
    ;; -----------------------------------------------------------------

    ;; -----------------------------------------------------------------
    ;; Kernel direct page at 200, shared with MS BASIC
    ;; -----------------------------------------------------------------
    (memory DirectPage (address (#x000200 . #x0002ff)) (type ram)
            (section registers basicTiny zdata))

    ;; Fixed Bank $00 gateway for JSL jump table & 65816 hardware vectors
    ;; (Assuming RAM-loaded kernel during debug; move to #x00e000-#x00ffff for ROM)
    (memory Bank0Gate (address (#x000300 . #x0003ff))
            (section jumptable code))

    ;; Hardware stack (Shared or split between Kernel/C and MS BASIC)
    (memory Stack (address (#x000400 . #x0006ff))
            (section stack))

    (memory Vectors (address (#x00ffe0 . #x00ffff))
            (section vectors))

    ;; -----------------------------------------------------------------
    ;; Bank $01: Kernel Data
    ;; Bank $02: Kernel Code
    ;; Bank $03: MS BASIC (64K self-contained)
    ;; Compact code model (16-bit near calls inside same bank)
    ;; Medium data model (16-bit near data inside same bank)
    ;; -----------------------------------------------------------------
    (memory KernelData (address (#x010000 . #x01ffff)) (type any) (qualifier near)
            (placement-group KernelData-bits (section cnear))
            (placement-group KernelData-nobits (section znear heap)))
    (memory KernelCode  (address (#x020000 . #x02ffff)) (type rom)
            (section compactcode inear))
    (memory BasicBank (address  (#x030000 . #x03ffff))
            (placement-group Basic-nobits (section page1))
            (placement-group Basic-bits (section basic_code)))
    (base-address _DirectPageStart DirectPage 0)
    (base-address _NearBaseAddress KernelData 0)
  ))
