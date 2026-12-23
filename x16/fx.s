; fx.s - drawing a scaled, masked character with VERA FX (see main.c).

        .export _Upload, _ScaleColumn, _MaskColumn, _ClearRows, _FxOff
        .export _upBank, _upPage, _upTiles
        .export _dstLo, _dstMid, _dstHi, _groups, _rows
        .export _startX, _startXHi, _stepX, _stepY, _startY
        .export _srcPtr, _srcBank, _stride, _width, _ReadChunk, _RamBanks, _chunkTo
        .import _sprites
        .export _StreamFrame, _KeyWaiting, _FilmMap, _filmLeft, _filmTo
        .export _CopySprites, _CopyFrame, _CopyMap, _CopyPalettes, _setPage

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
number:    .res 1
left:      .res 1
page:      .res 1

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
_setPage:  .res 1           ; the page of the sets' tables: 8 x (left pixel, right pixel)
counts:    .res 8
_filmLeft: .res 2
_filmTo:   .res 2           ; the map, in $1xxxx
row:       .res 1
twos:      .res 120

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
; Copy the frame at upBank, page $A0 + upPage, to MAP_ADDR and TILE_ADDR, making
; 8 bits a pixel of its 4 by the tables of each tile's set. 10 cycles a pixel:
; the code for a tile is unrolled, and the pages it reads are written into it.
MAP_W  = 18
MAP_H  = 23
HEADER = 448

_CopyFrame:
        stz CTRL
        lda _upBank
        sta RAM_BANK
        stz _srcPtr
        clc
        lda _upPage
        adc #$A0
        sta _srcPtr+1
        sta page
        stz ADDR_L          ; the map: 18 of its 32 columns, the rest are always empty
        lda #>MAP_ADDR
        sta ADDR_M
        lda #$10 | ^MAP_ADDR
        sta ADDR_H
        lda #MAP_H
        sta left
mapRow: ldy #0
        .repeat MAP_W
        lda (_srcPtr),y
        sta DATA0
        iny
        .endrepeat
        clc
        lda _srcPtr
        adc #MAP_W
        sta _srcPtr
        bcc :+
        inc _srcPtr+1
        clc
:       lda ADDR_L
        adc #32 - MAP_W
        sta ADDR_L
        bcc :+
        inc ADDR_M
:       dec left
        beq :+
        jmp mapRow
:       ldy #7              ; how many tiles of each set
:       lda (_srcPtr),y
        sta counts,y
        dey
        bpl :-

        lda #<(TILE_ADDR + 64)      ; tile 0 is there already
        sta ADDR_L
        lda #>(TILE_ADDR + 64)
        sta ADDR_M
        inc page
        jsr SetPage
        ldy #<HEADER
        stz number
nextSet:
        ldx number
        lda counts,x
        bne :+
        jmp noTiles
:       sta left
        txa
        asl
        clc
        adc _setPage
        .repeat 32, K
        sta tile + K * 15 + 5
        .endrepeat
        inc a
        .repeat 32, K
        sta tile + K * 15 + 11
        .endrepeat
tile:
        .repeat 32, K
        ldx $A000 + K,y     ; + 0
        lda $FF00,x         ; + 3
        sta DATA0
        lda $FF00,x         ; + 9
        sta DATA0
        .endrepeat
        tya
        clc
        adc #32
        tay
        bne :+
        inc page
        jsr SetPage
:       dec left
        beq noTiles
        jmp tile
noTiles:
        inc number
        lda number
        cmp #8
        beq :+
        jmp nextSet
:       rts

SetPage:                    ; tiles come from `page`, or the next bank's first
        lda page
        cmp #$C0
        bne :+
        inc RAM_BANK
        lda #$A0
        sta page
:
        .repeat 32, K
        sta tile + K * 15 + 2
        .endrepeat
        rts

; ---------------------------------------------------------------------------
; A picture's tile map, 25 rows of 40, to where ADDR0 points: tiles 0-999 in
; order, and at srcPtr in srcBank their high bytes.
_CopyMap:
        lda _srcBank
        sta RAM_BANK
        stz number
        lda #25
        sta left
picRow: ldx #40
        ldy #0
:       lda number
        sta DATA0
        lda (_srcPtr),y
        sta DATA0
        inc number
        iny
        dex
        bne :-
        clc
        lda _srcPtr
        adc #40
        sta _srcPtr
        bcc :+
        inc _srcPtr+1
        clc
:       lda ADDR_L          ; 64 columns wide
        adc #(64 - 40) * 2
        sta ADDR_L
        bcc :+
        inc ADDR_M
:       dec left
        bne picRow
        rts

; The picture's 12 palettes, from $A400 of srcBank to where ADDR0 points.
_CopyPalettes:
        lda _srcBank
        sta RAM_BANK
        ldy #0
:       lda $A400,y
        sta DATA0
        iny
        bne :-
:       lda $A500,y
        sta DATA0
        iny
        bpl :-
        rts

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

_CopySprites:               ; A bytes of sprites[] to where ADDR0 points
        sta left
        ldx #0
:       cpx left
        bcs :+
        .repeat 8, K
        lda _sprites + K,x
        sta DATA0
        .endrepeat
        txa
        clc
        adc #8
        tax
        bra :-
:       rts

; ---------------------------------------------------------------------------
; A film's frame, filmLeft bytes from the open file straight to where ADDR0 points:
; MACPTR can put them all in one place, VERA's port. A: 0 if they didn't all come.
_StreamFrame:
@more:  ldx _filmLeft
        lda _filmLeft+1
        beq @last           ; ask for exactly what's left
        ldx #255
        cmp #2
        bcc @last
        ldx #0              ; to the end of the sector
@last:  txa
        ldx #<DATA0
        ldy #>DATA0
        sec
        jsr $FF44           ; MACPTR
        bcs @bad
        stx number
        sty left
        txa
        ora left
        beq @bad
        sec
        lda _filmLeft
        sbc number
        sta _filmLeft
        lda _filmLeft+1
        sbc left
        sta _filmLeft+1
        ora _filmLeft
        bne @more
        lda #1
        ldx #0
        rts
@bad:   lda #0
        tax
        rts

; Its tiles' palettes, two to a byte where ADDR0 points, into the high bytes of the map
; at filmTo: 12 rows of 20, and a 13th that mirrors the last.
_FilmMap:
        ldx #0
:       lda DATA0
        sta twos,x
        inx
        cpx #120
        bne :-
        lda _filmTo
        inc
        sta ADDR_L
        lda _filmTo+1
        sta ADDR_M
        lda #$21            ; every other byte
        sta ADDR_H
        ldx #0
        lda #12
        sta row
@row:   ldy #10
@two:   lda twos,x
        and #$F0
        sta DATA0
        lda twos,x
        asl
        asl
        asl
        asl
        sta DATA0
        inx
        dey
        bne @two
        clc
        lda ADDR_L          ; past the 12 columns out of sight
        adc #24
        sta ADDR_L
        bcc :+
        inc ADDR_M
:       dec row
        bne @row
        ldx #110
        ldy #10
@end:   lda twos,x
        and #$F0
        ora #8              ; upside down
        sta DATA0
        lda twos,x
        asl
        asl
        asl
        asl
        ora #8
        sta DATA0
        inx
        dey
        bne @end
        rts

_KeyWaiting:
        jsr $FEBD           ; KBDBUF_PEEK: how many, in X
        txa
        ldx #0
        rts
