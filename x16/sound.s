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
        .export _filmOn, _filmWait, _filmDue, _filmShown, _filmLoaded, _filmMaps, _filmTiles
        .export _loopBank, _stepBank, _stepPage, _stepBlocks, _tableBank, _tablePage

RAM_BANK   = $00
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

        .bss
_loopBank:   .res 1         ; its first bank
read:        .res 2         ; how many 128s of it have been read from the card
played:      .res 2         ; and played (both go round)
_stepBank:   .res 1
_stepPage:   .res 1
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
screen: lda _filmOn
        beq notMine
        dec _filmWait
        bne :+
        lda #4              ; 15 a second
        sta _filmWait
        inc _filmDue
:       lda _filmShown
        cmp _filmDue
        bcs notMine
        cmp _filmLoaded
        bcs notMine         ; late: when it comes, then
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
        beq silence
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

next:   inc played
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
:       pla
        sta RAM_BANK
        rts

over:   bmi :+              ; too much for 8 bits: as far as they go
        lda #$80
        bra put
:       lda #$7F
        bra put
