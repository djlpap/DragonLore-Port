; fx.s - drawing a scaled, masked character with VERA FX (see main.c).

        .export _Upload, _ScaleColumn, _MaskColumn, _ClearRows, _FxOff
        .export _upBank, _upPage, _upTiles
        .export _dstLo, _dstMid, _dstHi, _groups, _rows
        .export _startX, _startXHi, _stepX, _stepY, _startY
        .export _srcPtr, _srcBank, _stride, _width, _ReadChunk, _RamBanks, _chunkTo

RAM_BANK = $00
ADDR_L   = $9F20
ADDR_M   = $9F21
ADDR_H   = $9F22
DATA0    = $9F23
DATA1    = $9F24
CTRL     = $9F25
FX0      = $9F29            ; which four registers these are depends on DCSEL
FX1      = $9F2A
FX2      = $9F2B
FX3      = $9F2C

; VRAM: the character's tile map and tiles. main.c has the same addresses.
MAP_ADDR  = $1C000
TILE_ADDR = $1C800

        .zeropage
_srcPtr:   .res 2
_startX:   .res 2           ; 8.8 source column of the first pixel
_startXHi: .res 1           ; bits 8-10 of it (7 when negative)
_startY:   .res 2           ; 8.8 source row
_stepY:    .res 2
_rows:     .res 1
_groups:   .res 1           ; pixels a row / 4
_upTiles:  .res 1
jump:      .res 2

        .bss
_stepX:    .res 2           ; source pixels a screen pixel, 1/512ths
_upBank:   .res 1
_upPage:   .res 1
_dstLo:    .res 1
_dstMid:   .res 1
_dstHi:    .res 1
_srcBank:  .res 1
_stride:   .res 1           ; bytes a row of the mask
_width:    .res 1           ; and of the sprites it goes on
_chunkTo:  .res 2

        .code

; ---------------------------------------------------------------------------
; Copy upTiles (0: 256) x 64 bytes from upBank, page $A0 + upPage, to VRAM where ADDR0
; points (step 1). 8 cycles a byte: each of the 32 pages of the window has its
; own unrolled loop, so nothing is indirect.
_Upload:
        lda _upBank
        sta RAM_BANK
        lda _upPage
        asl
        tax
        ldy #0
        jmp (pages,x)

        .macro PageCopy P
        .local loop, more
loop:
        .repeat 64, K
        lda $A000 + P * 256 + K,y
        sta DATA0
        .endrepeat
        dec _upTiles
        bne more
        jmp uploaded
more:   tya
        clc
        adc #64
        tay
        .if P < 31
        beq .ident(.concat("page", .string(P + 1)))
        .else
        beq nextbank
        .endif
        jmp loop
        .endmacro

        .repeat 32, P
.ident(.concat("page", .string(P))):
        PageCopy P
        .endrepeat

nextbank:
        inc RAM_BANK
        jmp page0

uploaded:                   ; where the next call goes on from
        tya
        clc
        adc #64             ; (callers only continue from a page's end)
        rts

pages:
        .repeat 32, P
        .word .ident(.concat("page", .string(P)))
        .endrepeat

; ---------------------------------------------------------------------------
SetDest:                    ; ADDR0, 4 bytes a write; leaves DCSEL 0
        stz CTRL
        lda _dstLo
        sta ADDR_L
        lda _dstMid
        sta ADDR_M
        lda _dstHi
        ora #$30
        sta ADDR_H
        rts

; groups -> jump, into a run of code with `size` bytes a group, 16 groups
        .macro Entry table
        lda _groups
        asl
        tax
        lda table,x
        sta jump
        lda table+1,x
        sta jump+1
        .endmacro

; ---------------------------------------------------------------------------
; Draw `rows` rows of `groups` x 4 pixels of the scaled character, one row
; after another (a column of sprites). VERA steps through the source by
; itself: 4 reads fill its cache, one write stores it. 5 cycles a pixel.
_ScaleColumn:
        jsr SetDest
        lda #2 << 1
        sta CTRL
        lda #$63            ; affine reads on DATA1, cache fill, cache write
        sta FX0
        lda #((TILE_ADDR >> 9) & $FC) | 2   ; clip: outside the map is tile 0
        sta FX1
        lda #((MAP_ADDR >> 9) & $FC) | 2    ; 32 x 32
        sta FX2
        stz FX3             ; the cache's first byte
        lda #3 << 1
        sta CTRL
        lda _stepX
        sta FX0
        lda _stepX+1
        sta FX1
        stz FX2             ; a row never moves down the source
        stz FX3
        Entry scaleAt
scaleRow:
        lda #5 << 1         ; fractions first: the others start the read
        sta CTRL
        lda _startX
        sta FX0
        lda _startY
        sta FX1
        lda #4 << 1
        sta CTRL
        lda _startX+1
        sta FX0
        lda _startXHi
        sta FX1
        lda _startY+1
        sta FX2
        stz FX3
        jmp (jump)
scaleRun:
        .repeat 16
        lda DATA1
        lda DATA1
        lda DATA1
        lda DATA1
        stz DATA0           ; 0: all four pixels
        .endrepeat
        clc
        lda _startY
        adc _stepY
        sta _startY
        lda _startY+1
        adc _stepY+1
        sta _startY+1
        dec _rows
        beq scaled
        jmp scaleRow
scaled: rts
scaleAt:
        .repeat 17, G
        .word scaleRun + (16 - G) * 15
        .endrepeat

; ---------------------------------------------------------------------------
EmptyCache:                 ; cache writes only, of zeros
        lda #2 << 1
        sta CTRL
        lda #$40
        sta FX0
        lda #6 << 1
        sta CTRL
        stz FX0
        stz FX1
        stz FX2
        stz FX3
        rts

; Clear the pixels that scenery hides of `rows` x `groups` x 4, from the mask at srcPtr in srcBank
; (stride bytes a row). 11 cycles for 4 pixels.
_MaskColumn:
        jsr SetDest
        jsr EmptyCache
        lda _srcBank
        sta RAM_BANK
        Entry maskAt
maskRow:
        ldy #0
        jmp (jump)
maskRun:
        .repeat 16
        lda (_srcPtr),y
        sta DATA0
        iny
        .endrepeat
        clc
        lda _srcPtr
        adc _stride
        sta _srcPtr
        bcc :+
        inc _srcPtr+1
:       clc
        lda _dstLo
        adc _width
        sta _dstLo
        sta ADDR_L
        bcc :+
        inc _dstMid
:       lda _dstMid         ; (always: the row's writes may have moved it on)
        sta ADDR_M
        dec _rows
        beq masked
        jmp maskRow
masked: rts
maskAt:
        .repeat 17, G
        .word maskRun + (16 - G) * 6
        .endrepeat

; Clear `rows` rows (below the feet, to the end of the sprite).
_ClearRows:
        jsr SetDest
        jsr EmptyCache
        ldy _rows
clearRow:
        ldx _groups
:       stz DATA0
        dex
        bne :-
        dey
        bne clearRow
        rts

_FxOff:
        lda #2 << 1
        sta CTRL
        stz FX0
        stz CTRL
        rts

; ---------------------------------------------------------------------------
; unsigned ReadChunk(void): up to 512 bytes of the current input channel to
; chunkTo in the RAM window (and on into the next bank). Returns how many; 0 if
; the device can't.
_ReadChunk:
        lda #0
        ldx _chunkTo
        ldy _chunkTo+1
        clc
        jsr $FF44           ; MACPTR
        bcs :+
        txa                 ; cc65 returns in A and X
        phy
        plx
        rts
:       lda #0
        tax
        rts

_RamBanks:                  ; how many the machine has (0: 256)
        sec
        jsr $FF99           ; MEMTOP
        ldx #0
        rts
