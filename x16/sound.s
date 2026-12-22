; sound.s - keeping VERA's audio FIFO fed, in the background.
;
; Two sounds: the farm's own, a loop, and the farmer's step at a volume. They are
; signed 8-bit samples in banked RAM (convert.py's SOUND.BIN). VERA interrupts when
; fewer than 1024 bytes are left (a tenth of a second); each time 128 more go in, a
; short enough job not to upset the swapping of the pictures.
;
; It touches none of VERA's address or FX registers, so it can cut in anywhere.

        .export _SoundOn, _SoundOff, _StepSound
        .export _loopBank, _loopEnd, _stepBank, _stepPage, _stepBlocks, _tableBank, _tablePage

RAM_BANK   = $00
IRQ_VECTOR = $0314
VERA_IEN   = $9F26
VERA_ISR   = $9F27
AUDIO_CTRL = $9F3B
AUDIO_RATE = $9F3C
AUDIO_DATA = $9F3D
AFLOW      = $08
RATE       = 29             ; x 48828 / 128: 11063 a second. convert.py has it too

        .zeropage
loop:      .res 2
step:      .res 2

        .bss
_loopBank:   .res 1         ; its first bank; it ends with a bank's end or at loopEnd
_loopEnd:    .res 3         ; the bank and address (low, high) after its last block
_stepBank:   .res 1
_stepPage:   .res 1
_stepBlocks: .res 1         ; how many 128s it has
_tableBank:  .res 1
_tablePage:  .res 1         ; the volume
bankNow:     .res 1         ; the loop's
stepNow:     .res 1         ; the step's
blocks:      .res 1         ; left of it
tableNow:    .res 1         ; which volume table[] is
oldVector:   .res 2
table:       .res 256       ; every sample at the step's volume

        .code

_SoundOn:                   ; start the loop
        lda _loopBank
        sta bankNow
        stz loop
        lda #$A0
        sta loop+1
        stz blocks
        lda #$FF
        sta tableNow
        stz AUDIO_RATE
        lda #$8F            ; empty, 8-bit mono, full volume
        sta AUDIO_CTRL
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
        lda #RATE
        sta AUDIO_RATE
        lda #AFLOW
        tsb VERA_IEN
        plp
        rts

_SoundOff:
        php
        sei
        lda #AFLOW
        trb VERA_IEN
        stz AUDIO_RATE
        lda #$80
        sta AUDIO_CTRL
        lda oldVector
        sta IRQ_VECTOR
        lda oldVector+1
        sta IRQ_VECTOR+1
        plp
        rts

_StepSound:                 ; his step, in place of the last one
        stz blocks          ; (that one stops here, while the table changes)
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
        lda _stepBlocks
        sta blocks          ; last: from here the handler plays it
        rts

Handler:                    ; the KERNAL has saved A, X and Y
        lda VERA_ISR
        and VERA_IEN
        and #AFLOW
        beq notMine
        jsr Feed
        lda VERA_ISR
        and #1              ; the frame's interrupt too?
        bne notMine
        ply
        plx
        pla
        rti
notMine:
        jmp (oldVector)

Feed:   lda RAM_BANK
        pha
        ldy #0
        lda blocks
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

        dec blocks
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

next:   lda loop
        eor #$80
        sta loop
        bne :+
        inc loop+1
:       lda loop+1
        cmp #$C0
        bcc :+
        lda #$A0
        sta loop+1
        inc bankNow
:       lda bankNow         ; at its end?
        cmp _loopEnd
        bne :+
        lda loop+1
        cmp _loopEnd+2
        bne :+
        lda loop
        cmp _loopEnd+1
        bne :+
        lda _loopBank
        sta bankNow
        stz loop
        lda #$A0
        sta loop+1
:       pla
        sta RAM_BANK
        rts

over:   bmi :+              ; too much for 8 bits: as far as they go
        lda #$80
        bra put
:       lda #$7F
        bra put
