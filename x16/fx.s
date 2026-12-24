; fx.s - drawing a scaled, masked character with VERA FX (see main.c).

        .export _Upload, _Unpack, _ScaleColumn, _MaskColumn, _ClearRows, _FxOff
        .export _upBank, _upPage, _upTiles
        .export _dstLo, _dstMid, _dstHi, _groups, _rows
        .export _startX, _startXHi, _stepX, _stepY, _startY
        .export _srcPtr, _srcBank, _stride, _width, _ReadChunk, _RamBanks, _chunkTo
        .import _sprites
        .export _ArmsFrame, _HeadFrame, _headMap, _headMapHi, _headTileBank, _headTiles
        .import _headFirst, _headCount
        .export _StreamFrame, _StreamRam, _KeyWaiting, _FilmMap, _filmLeft, _filmTo
        .export _Stamp, _StampTables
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
fixed:     .res 1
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
keep:      .res 256         ; which of a byte's pixels are 0
_headMap:  .res 1           ; the head's map: its page and ADDR_H's bank bit
_headMapHi: .res 1
_headTileBank: .res 1
_headTiles: .res 2          ; in a frame
many:      .res 2
high:      .res 1
LIST_SIZE = 1000            ; most tiles a frame has: a screen
lows:      .res LIST_SIZE
highsAt:    .res 2           ; where their high bytes are:
FEW        = lows + 320     ; a weapon's here,
MANY       = $0400          ; a head's where main.c has the dog, who isn't there then

        .code

; ---------------------------------------------------------------------------
; Draw A tiles from srcBank, srcPtr (which goes on) over those in VRAM where ADDR0 and
; ADDR1 point, both: where a pixel is 0 the one below stays.
_Stamp:
        sta left
        lda _srcBank
        sta RAM_BANK
@tile:  ldy #0
@byte:  lda (_srcPtr),y
        beq @none
        tax
        lda DATA1
        and keep,x
        ora (_srcPtr),y
        sta DATA0
        iny
        cpy #32
        bne @byte
        bra @next
@none:  lda DATA1
        sta DATA0
        iny
        cpy #32
        bne @byte
@next:  clc
        lda _srcPtr
        adc #32
        sta _srcPtr
        bcc :+
        inc _srcPtr+1
        lda _srcPtr+1
        cmp #$C0                ; on in the next bank
        bne :+
        lda #$A0
        sta _srcPtr+1
        inc _srcBank
        inc RAM_BANK
:       dec left
        bne @tile
        rts

_StampTables:
        ldx #0
@each:  stz keep,x
        txa
        and #$0F
        bne :+
        lda #$0F
        sta keep,x
:       txa
        and #$F0
        bne :+
        lda keep,x
        ora #$F0
        sta keep,x
:       inx
        bne @each
        rts

; 256 bytes from `srcPtr` in this bank to where ADDR0 points, and srcPtr to what follows. First are two bytes with how
; long it is, then runs: 0-127, so many zeros + 1; 128-255, so many bytes - 127 that follow.
        .segment "CODE"
_Unpack:
        jsr skip
        jsr skip
        stz number              ; how many there are, 0: 256
unrun:  lda (_srcPtr)
        jsr skip
        cmp #128
        bcs bytes
        tax
        sec
        adc number
        sta number
:       stz DATA0
        dex
        bpl :-
        bra unmore
bytes:  and #127
        tax
        sec
        adc number
        sta number
:       lda (_srcPtr)
        sta DATA0
        inc _srcPtr
        bne :+
        inc _srcPtr + 1
:       dex
        bpl :--
unmore: lda number
        bne unrun
        rts

skip:   inc _srcPtr             ; (keeps A)
        bne :+
        inc _srcPtr + 1
:       rts

; ---------------------------------------------------------------------------
; Copy upTiles (0: 256) x 64 bytes from upBank, page $A0 + upPage, to VRAM where ADDR0
; points (step 1). About 9 cycles a byte: the loop is unrolled, and its 32 loads have the
; page written into them.
_Upload:
        lda _upBank
        sta RAM_BANK
        lda _upPage
        clc
        adc #$A0
setpage:
        .repeat 32, K
        sta loads + K * 6 + 2
        .endrepeat
        ldy #0
loads:
        .repeat 32, K
        lda $A000 + K,y
        sta DATA0
        .endrepeat
        tya
        clc
        adc #32
        tay
        and #32
        beq :+
        jmp loads           ; twice
:       dec _upTiles
        beq uploaded
        tya
        beq :+
        jmp loads
:       lda loads + 2       ; the next page
        inc a
        cmp #$C0
        beq :+
        jmp setpage
:       inc RAM_BANK
        lda #$A0
        jmp setpage
uploaded:
        rts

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
_StreamRam:                 ; or to chunkTo, where it goes on
        clc
        bcc :+
_StreamFrame:
        sec
:       ror fixed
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
        bit fixed
        sec
        bmi :+
        ldx _chunkTo
        ldy _chunkTo+1
        clc
:       jsr $FF44           ; MACPTR
        bcs @bad
        stx number
        sty left
        txa
        bit fixed
        bmi :+
        clc
        adc _chunkTo
        sta _chunkTo
        tya
        adc _chunkTo+1
        sta _chunkTo+1
        txa
:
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

; ---------------------------------------------------------------------------
; A frame of the talking head. srcPtr in srcBank: for its headTiles tiles the low bytes of
; their numbers, then the high ones, with 32 x the palette. The tiles, 256 to a bank, go
; where ADDR0 points, and the palettes into the map. About 430 cycles a tile.
_HeadFrame:
        lda #<MANY
        sta highsAt
        lda #>MANY
        sta highsAt+1
        jsr HeadTiles
        lda #>MANY          ; the map's high bytes
        sta pal+2
        stz high            ; of the tile's number in VRAM
        stz row
        ldx #0
headRow:   ldy row
        lda _headCount,y
        beq headNext
        sta left
        tya
        lsr                 ; 128 bytes a row
        php
        clc
        adc _headMap
        sta ADDR_M
        lda _headFirst,y
        asl
        inc
        plp
        bcc :+
        ora #$80
:       sta ADDR_L
        lda _headMapHi
        ora #$20
        sta ADDR_H
headCol:
pal:    lda MANY,x
        and #$60
        lsr
        ora high
        sta DATA0
        inx
        bne :+
        inc pal+2
        inc high
:       dec left
        bne headCol
headNext:  inc row
        lda row
        cmp #25
        bne headRow
        rts

; A picture of what is in your hand: as a head's, but all of the map is written, for it is another shape each time.
BLANK = 319                 ; the empty tile
_ArmsFrame:
        lda _headTiles
        ora _headTiles+1
        beq :+
        lda #<FEW
        sta highsAt
        lda #>FEW
        sta highsAt+1
        jsr HeadTiles
:       lda #>FEW
        sta armsPal+2
        stz number
        stz high
        stz row
        ldx #0
armsRow: lda row
        lsr                 ; 128 bytes a row
        php
        clc
        adc _headMap
        sta ADDR_M
        lda #0
        plp
        bcc :+
        lda #$80
:       sta ADDR_L
        lda _headMapHi
        ora #$10
        sta ADDR_H
        ldy row
        lda _headFirst,y
        jsr Blanks
        ldy row
        lda _headCount,y
        beq armsEnd
        sta left
armsCell: lda number
        sta DATA0
armsPal: lda FEW,x
        and #$60
        lsr
        ora high
        sta DATA0
        inx
        bne :+
        inc armsPal+2
:       inc number
        bne :+
        inc high
:       dec left
        bne armsCell
armsEnd: ldy row
        lda #40
        sec
        sbc _headFirst,y
        sbc _headCount,y
        jsr Blanks
        inc row
        lda row
        cmp #25
        bne armsRow
        rts
Blanks: tay
        beq :++
:       lda #<BLANK
        sta DATA0
        lda #>BLANK
        sta DATA0
        dey
        bne :-
:       rts

HeadTiles:
        lda _srcBank
        sta RAM_BANK
        lda #<lows
        sta put+1
        lda #>lows
        sta put+2
        jsr List
        lda highsAt
        sta put+1
        sta hi+1
        lda highsAt+1
        sta put+2
        jsr List

        lda #>lows
        sta low+2
        lda highsAt+1
        sta hi+2
        jsr Count
        ldx #0
headTile:
low:    lda lows,x
        tay
        lsr
        lsr
        lsr
        ora #$A0
        sta _srcPtr+1
        tya
        asl
        asl
        asl
        asl
        asl
        sta _srcPtr
hi:     lda $FF00,x
        and #$1F
        clc
        adc _headTileBank
        sta RAM_BANK
        ldy #0
        .repeat 32
        lda (_srcPtr),y
        sta DATA0
        iny
        .endrepeat
        inx
        bne :+
        inc low+2
        inc hi+2
:       dec many
        beq :+
        jmp headTile
:       dec many+1
        beq :+
        jmp headTile
:
        rts

Count:                      ; many = headTiles, to be counted down byte by byte
        lda _headTiles
        sta many
        ldx _headTiles+1
        cmp #0
        beq :+
        inx
:       stx many+1
        rts

List:                       ; headTiles bytes from srcPtr to where `put` has been made to point
        jsr Count
        ldy #0
        ldx #0
listMore:  lda (_srcPtr),y
put:    sta $FF00,x
        inx
        bne :+
        inc put+2
:       iny
        bne :+
        inc _srcPtr+1
:       dec many
        bne listMore
        dec many+1
        bne listMore
        clc
        tya
        adc _srcPtr
        sta _srcPtr
        bcc :+
        inc _srcPtr+1
:       rts
