; sound.s - keeping VERA's audio FIFO fed, in the background.
;
; Two sounds: the place's own, a loop, and the farmer's step at a volume. They are
; signed 8-bit samples in banked RAM; the loop goes round and round LOOP_BANKS that
; main.c keeps filling from the card (LoopAdd says how much; without it, silence). VERA interrupts when
; fewer than 1024 bytes are left (a tenth of a second); each time 128 more go in, a
; short enough job not to upset the swapping of the pictures.
;
; While a film plays or the farmer talks, the frame's interrupt shows the pictures as
; they fall due. His voice is played as a step is, round and round a few banks that
; main.c keeps filling.
;
; It touches none of VERA's address or FX registers, so it can cut in anywhere.

        .export _SoundOn, _SoundOff, _StepSound, _HookIrq, _UnhookIrq, _StepLeft
        .export _ringFrom, _ringEnd, _filmLayer
        .export _LoopReset, _LoopAdd, _LoopFill
        .export _filmEach, _filmOn, _filmWait, _filmDue, _filmShown, _filmLoaded, _filmMaps, _filmTiles
        .export _MouseOn, _MouseNow, _CursorPicture, _pointer, _mouseX, _mouseY, _mouseHit
        .import _srcBank
        .export _loopBank, _stepBank, _stepPage, _stepBlocks, _tableBank, _tablePage

RAM_BANK   = $00
MOUSE_CONFIG = $FF68
MOUSE_GET  = $FF6B
VERA_L     = $9F20
VERA_M     = $9F21
VERA_H     = $9F22
VERA_DATA0 = $9F23
VERA_CTRL  = $9F25
FX_CTRL    = $9F29
CURSOR_AT  = $FC08          ; its 4 sprites, 64 x 8 each, of which the middle is where it points
IRQ_VECTOR = $0314
VERA_IEN   = $9F26
VERA_ISR   = $9F27
AUDIO_CTRL = $9F3B
AUDIO_RATE = $9F3C
AUDIO_DATA = $9F3D
L0_MAP     = $9F2E
L0_TILE    = $9F2F
AFLOW      = $08
LOOP_BANKS = 12             ; as main.c and convert.py have it
RATE       = 29             ; x 48828 / 128: 11063 a second. convert.py has it too

        .zeropage
loop:      .res 2
step:      .res 2
mouse:     .res 4           ; x, y
from48:    .res 2

        .bss
_pointer:    .res 1         ; 1: the cursor's sprites go where the mouse is
_mouseX:     .res 2         ; as MouseNow found it, or where it was when a button went down
_mouseY:     .res 1
_mouseHit:   .res 1         ; 1: the left one has since the last time, 2: the right
buttons:     .res 1
hit:         .res 1
hitX:        .res 2
hitY:        .res 1
_loopBank:   .res 1         ; its first bank
read:        .res 2         ; how many 128s of it have been read from the card
played:      .res 2         ; and played (both go round)
_stepBank:   .res 1
_stepPage:   .res 1
alone:      .res 1         ; it is played without the loop
_stepBlocks: .res 2         ; how many 128s it has
_tableBank:  .res 1
_tablePage:  .res 1         ; the volume
bankNow:     .res 1         ; the loop's
stepNow:     .res 1         ; the step's
blocks:      .res 2         ; left of it
tableNow:    .res 1         ; which volume table[] is
oldVector:   .res 2
_ringFrom:   .res 1         ; after bank ringEnd - 1 the step goes on from this one
_ringEnd:    .res 1         ; (0: it doesn't)
_filmOn:     .res 1
_filmLayer:  .res 1         ; 0 for layer 0, 7 for layer 1
_filmWait:   .res 1         ; screen frames till the next picture is due
_filmDue:    .res 1         ; how many should have been shown,
_filmShown:  .res 1         ; have been
_filmLoaded: .res 1         ; and are in VRAM, in turn in 4 places:
_filmMaps:   .res 4         ; L0_MAP for each
_filmTiles:  .res 4         ; and L0_TILE
table:       .res 256       ; every sample at the step's volume

        .data
_filmEach:  .byte 4            ; screen frames a picture is shown: 15 a second

        .code

_HookIrq:
        php
        sei
        lda IRQ_VECTOR
        sta oldVector
        lda IRQ_VECTOR+1
        sta oldVector+1
        lda #<Handler
        sta IRQ_VECTOR
        lda #>Handler
        sta IRQ_VECTOR+1
        plp
        rts

_UnhookIrq:
        php
        sei
        lda oldVector
        sta IRQ_VECTOR
        lda oldVector+1
        sta IRQ_VECTOR+1
        plp
        rts

_MouseOn:                   ; over 320 x 200. The KERNAL moves sprite 0 with it: that one is empty
        lda #$FF
        ldx #40
        ldy #25
        jmp MOUSE_CONFIG

_MouseNow:
        php
        sei
        lda hit
        sta _mouseHit
        beq :+
        stz hit
        ldx #2
@was:   lda hitX,x
        sta _mouseX,x
        dex
        bpl @was
        plp
        rts
:       lda mouse
        sta _mouseX
        lda mouse+1
        sta _mouseX+1
        lda mouse+2
        sta _mouseY
        plp
        rts

Mouse:  ldx #mouse
        jsr MOUSE_GET
        and #3
        tax
        eor buttons
        stx buttons
        and buttons         ; those that have just gone down
        beq :+
        ldx hit
        bne :+              ; (the one before hasn't been seen to yet)
        sta hit
        lda mouse
        sta hitX
        lda mouse+1
        sta hitX+1
        lda mouse+2
        sta hitY
:       lda _pointer
        bne :+
        rts
:       lda VERA_CTRL       ; whatever was being written goes on as it was
        pha
        lda #2 << 1
        sta VERA_CTRL
        lda FX_CTRL
        pha
        stz FX_CTRL
        stz VERA_CTRL
        lda VERA_L
        pha
        lda VERA_M
        pha
        lda VERA_H
        pha
        lda #$11
        sta VERA_H
        lda #>CURSOR_AT
        sta VERA_M
        ldx #0
one:    lda lows,x
        sta VERA_L
        sec
        lda mouse
        sbc #32
        sta VERA_DATA0
        lda mouse+1
        sbc #0
        and #3
        sta VERA_DATA0
        clc
        lda mouse+2         ; - 16, + 8 for each one before
        adc ups,x
        sta VERA_DATA0
        lda #0
        adc upsHi,x
        and #3
        sta VERA_DATA0
        inx
        cpx #4
        bne one
        pla
        sta VERA_H
        pla
        sta VERA_M
        pla
        sta VERA_L
        lda #2 << 1
        sta VERA_CTRL
        pla
        sta FX_CTRL
        pla
        sta VERA_CTRL
        rts

lows:   .byte <CURSOR_AT + 2, <CURSOR_AT + 10, <CURSOR_AT + 18, <CURSOR_AT + 26
ups:    .byte <-16, <-8, 0, 8
upsHi:  .byte $FF, $FF, 0, 0

; Picture A (0-4, + 128: mirrored) of bank _srcBank, 48 x 32, to VRAM where the sprites have it.
_CursorPicture:
        sta flip+1
        and #7
        tax
        lda fives,x
        sta from48+1
        stz from48
        lda _srcBank
        sta RAM_BANK
        stz VERA_CTRL
        ldx #0
rows:   txa
        and #7
        bne :+
        txa
        lsr
        lsr
        lsr
        tay
        stz VERA_L          ; the next sprite's
        lda strips,y
        sta VERA_M
        lda stripsHi,y
        sta VERA_H
:       ldy #8
:       stz VERA_DATA0
        dey
        bne :-
flip:   lda #0
        bmi back
:       .repeat 4
        lda (from48),y
        sta VERA_DATA0
        iny
        .endrepeat
        cpy #48
        bne :-
        bra side
back:   ldy #48
:       dey
        lda (from48),y
        sta VERA_DATA0
        tya
        bne :-
side:   ldy #8
:       stz VERA_DATA0
        dey
        bne :-
        clc
        lda from48
        adc #48
        sta from48
        bcc :+
        inc from48+1
:       inx
        cpx #32
        bne rows
        rts
fives:  .byte $A0, $A6, $AC, $B2, $B8
strips: .byte $7E, $8E, $0E, $1E      ; as Held() in main.c has them
stripsHi: .byte $10, $10, $11, $11

_LoopReset:                 ; nothing is read yet
        php
        sei
        lda _loopBank
        sta bankNow
        stz loop
        lda #$A0
        sta loop+1
        stz read
        stz read+1
        stz played
        stz played+1
        plp
        rts

_LoopAdd:                   ; A more 128s are there
        php
        sei
        clc
        adc read
        sta read
        bcc :+
        inc read+1
:       plp
        rts

_LoopFill:                  ; how many are still to play
        php
        sei
        sec
        lda read
        sbc played
        tay
        lda read+1
        sbc played+1
        tax
        tya
        plp
        rts

_SoundOn:
        stz blocks
        stz blocks+1
        lda #$FF
        sta tableNow
        stz AUDIO_RATE
        lda #$8F            ; empty, 8-bit mono, full volume
        sta AUDIO_CTRL
        lda #RATE
        sta AUDIO_RATE
        lda #AFLOW
        tsb VERA_IEN
        rts

_SoundOff:
        lda #AFLOW
        trb VERA_IEN
        stz AUDIO_RATE
        lda #$80
        sta AUDIO_CTRL
        rts

_StepSound:                 ; his step, in place of the last one
        php
        sei
        stz blocks          ; (that one stops here, while the table changes)
        stz blocks+1
        plp
        lda _tablePage
        cmp tableNow
        beq :+
        sta tableNow
        sta from+2
        lda _tableBank
        sta RAM_BANK
        ldy #0
from:   lda $A000,y
        sta table,y
        iny
        bne from
:       stz step
        lda _stepPage
        sta step+1
        lda _stepBank
        sta stepNow
        php
        sei
        lda _stepBlocks
        sta blocks
        lda _stepBlocks+1
        sta blocks+1        ; from here the handler plays it
        plp
        rts

_StepLeft:                  ; how many blocks of it are still to play
        php
        sei
        lda blocks
        ldx blocks+1
        plp
        rts

Handler:                    ; the KERNAL has saved A, X and Y
        lda VERA_ISR
        and VERA_IEN
        and #AFLOW
        beq :+
        jsr Feed
        lda VERA_ISR
        lsr
        bcs screen          ; the frame's interrupt too
        ply
        plx
        pla
        rti
:       lda VERA_ISR
        lsr
        bcc notMine
screen: jsr Mouse
        lda _filmOn
        beq notMine
        dec _filmWait
        bne :+
        lda _filmEach
        sta _filmWait
        inc _filmDue
:       lda _filmDue        ; (they go round after 255)
        sec
        sbc _filmShown
        beq notMine
        bmi notMine
        lda _filmShown
        cmp _filmLoaded
        beq notMine         ; late: when it comes, then
        and #3
        tax
        ldy _filmLayer
        lda _filmMaps,x
        sta L0_MAP,y
        lda _filmTiles,x
        sta L0_TILE,y
        inc _filmShown
notMine:
        jmp (oldVector)

silence:
        stz AUDIO_DATA
        iny
        bpl silence
        rts

Feed:   ldy #0
        lda played
        cmp read
        bne :+
        lda played+1
        cmp read+1
        bne :+
        lda blocks          ; the loop has run out: a long film goes on without it
        ora blocks+1
        beq silence
        lda RAM_BANK
        pha
        lda stepNow
        sta RAM_BANK
        inc alone
        bra stepOnly
:       lda RAM_BANK
        pha
        lda blocks
        ora blocks+1
        bne both

        lda bankNow
        sta RAM_BANK
:       .repeat 8
        lda (loop),y
        sta AUDIO_DATA
        iny
        .endrepeat
        bpl :-
        bra next

stepOnly:
        lda (step),y
        tax
        lda table,x
        sta AUDIO_DATA
        iny
        bpl stepOnly
        bra stepped

both:   lda bankNow
        sta loopOf+1
        lda stepNow
        sta stepOf+1
stepOf: lda #0
        sta RAM_BANK
        lda (step),y
        tax
loopOf: lda #0
        sta RAM_BANK
        lda (loop),y
        clc
        adc table,x
        bvs over
put:    sta AUDIO_DATA
        iny
        bpl stepOf

stepped:
        lda blocks
        bne :+
        dec blocks+1
:       dec blocks
        lda step
        eor #$80
        sta step
        bne next
        inc step+1
        lda step+1
        cmp #$C0
        bcc next
        lda #$A0
        sta step+1
        inc stepNow
        lda stepNow
        cmp _ringEnd
        bne next
        lda _ringFrom
        sta stepNow

next:   lda alone
        beq :+
        stz alone
        bra fed
:       inc played
        bne :+
        inc played+1
:       lda loop
        eor #$80
        sta loop
        bne :+
        inc loop+1
        lda loop+1
        cmp #$C0
        bcc :+
        lda #$A0
        sta loop+1
        inc bankNow
        lda bankNow
        sec
        sbc _loopBank
        cmp #LOOP_BANKS
        bcc :+
        lda _loopBank
        sta bankNow
:
fed:    pla
        sta RAM_BANK
        rts

over:   bmi :+              ; too much for 8 bits: as far as they go
        lda #$80
        bra put
:       lda #$7F
        bra put
