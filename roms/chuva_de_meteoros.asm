	processor 6502
VSYNC	= $00
VBLANK	= $01
WSYNC	= $02
NUSIZ0	= $04
NUSIZ1	= $05
COLUP0	= $06
COLUP1	= $07
COLUPF	= $08
COLUBK	= $09
CTRLPF	= $0A
PF0	= $0D
PF1	= $0E
PF2	= $0F
RESP0	= $10
AUDC0	= $15
AUDC1	= $16
AUDF0	= $17
AUDF1	= $18
AUDV0	= $19
AUDV1	= $1A
GRP0	= $1B
GRP1	= $1C
ENAM0	= $1D
HMP0	= $20
HMOVE	= $2A
CXCLR	= $2C
CXM0P	= $30
CXPPMM	= $37
INPT4	= $3C
SWCHA	= $280
SWCHB	= $282
INTIM	= $284
TIM64T	= $296

SHX	= $80	; ship
MX	= $81	; meteor x
MY	= $82	; meteor y
MYF	= $83
SPD	= $84
SX	= $85	; shot
SY	= $86
SCORE	= $87
LIVES	= $88
FRAME	= $89
RND	= $8A
STATE	= $8B
TMP	= $8C
SND0	= $8D
SND1	= $8E
WAITF	= $8F
SBUF	= $90
LBUF	= $95

	org $F000
Start	sei
	cld
	ldx #0
	txa
clr	dex
	txs
	pha
	bne clr
	lda #72
	sta SHX
	lda #$5D
	sta RND
	lda #60
	sta MX
	lda #60
	sta MY
	lda #200
	sta SY
	lda #$60
	sta SPD

Main	lda #2
	sta VBLANK
	sta VSYNC
	sta WSYNC
	sta WSYNC
	sta WSYNC
	lda #0
	sta VSYNC
	lda #43
	sta TIM64T
	inc FRAME
	jsr Rand
; ---- start / reset
	lda SWCHB
	lsr
	bcc newg
	lda STATE
	bne play
	lda WAITF
	beq cank
	dec WAITF
	jmp nofire
cank	bit INPT4
	bmi nofire
newg	lda #1
	sta STATE
	lda #0
	sta SCORE
	lda #3
	sta LIVES
	lda #$60
	sta SPD
	lda #200
	sta SY
	jsr NewMet
	jmp nofire
play	lda SWCHA
	asl
	bcs nor
	ldx SHX
	cpx #140
	bcs nor
	inc SHX
	inc SHX
nor	lda SWCHA
	and #$40
	bne nol
	ldx SHX
	cpx #8
	bcc nol
	dec SHX
	dec SHX
nol	lda SY
	cmp #200
	bne nofire
	bit INPT4
	bmi nofire
	lda SHX
	clc
	adc #8
	sta SX
	lda #10
	sta SY
	sta SND0
nofire
; ---- shot moves up
	lda SY
	cmp #200
	beq noshot
	clc
	adc #2
	cmp #80
	bcc sok
	lda #200
sok	sta SY
noshot
; ---- meteor falls
	lda MYF
	sec
	sbc SPD
	sta MYF
	bcs nofall
	dec MY
	bpl nofall
	jsr Lose
nofall
; ---- collisions from the previous frame
	bit CXM0P
	bpl nohit
	lda SY
	cmp #200
	beq nohit
	lda #200
	sta SY
	lda #15
	sta SND1
	sed
	lda SCORE
	clc
	adc #1
	sta SCORE
	cld
	lda SPD
	cmp #$F0
	bcs mx1
	adc #5
	sta SPD
mx1	jsr NewMet
	jmp colend
nohit	bit CXPPMM
	bpl colend
	jsr Lose
colend	sta CXCLR
; ---- sounds
	lda #4
	sta AUDC0
	lda #8
	sta AUDC1
	lda SND0
	beq s0
	dec SND0
s0	sta AUDV0
	eor #15
	sta AUDF0
	lda SND1
	beq s1
	dec SND1
s1	sta AUDV1
	lda #14
	sta AUDF1
; ---- score
	lda SCORE
	ldx #0
	jsr Digits
	lda LIVES
	ldx #5
	jsr Digits
; ---- positions
	lda SHX
	ldx #0
	jsr Pos
	lda MX
	ldx #1
	jsr Pos
	lda SX
	ldx #2
	jsr Pos
	sta WSYNC
	sta HMOVE
	lda #$15
	sta NUSIZ0
	sta NUSIZ1
	lda #2
	sta CTRLPF
	lda #$1E
	sta COLUP0
	lda #$9E
	sta COLUP1
vbw	lda INTIM
	bne vbw
	sta WSYNC
	sta VBLANK
	sta COLUBK
	ldx #5
tp	sta WSYNC
	dex
	bne tp
; ---- score, 20 lines
	ldx #4
row	ldy #4
rl	sta WSYNC
	lda SBUF,x
	sta PF1
	ds 14,$EA
	ds 2,$EA
	lda LBUF,x
	sta PF1
	dey
	bne rl
	dex
	bpl row
	sta WSYNC
	lda #0
	sta PF1
	lda FRAME
	lsr
	lsr
	and #7
	ora #$38
	sta COLUP1
	lda #$9C
	sta COLUP0
	ldy #79
	lda #0
	ldx #0
; ---- playfield, 160 lines
K	sta WSYNC
	sta GRP0
	stx COLUBK
	tya
	sec
	sbc MY
	cmp #8
	bcs n1
	tax
	lda Met,x
	bcc k1
n1	lda #0
k1	sta WSYNC
	sta GRP1
	tya
	sec
	sbc SY
	cmp #4
	lda #0
	rol
	eor #1
	asl
	sta ENAM0
	dey
	tya
	lsr
	lsr
	lsr
	tax
	lda Sky,x
	sta TMP
	tya
	sec
	sbc #2
	cmp #8
	bcs n2
	tax
	lda Ship,x
	bcc k2
n2	lda #0
k2	ldx TMP
	cpy #$FF
	bne K
; ---- ground
	sta WSYNC
	lda #0
	sta GRP0
	sta GRP1
	sta ENAM0
	lda #$D6
	sta COLUBK
	sta WSYNC
	sta WSYNC
	lda #$D4
	sta COLUBK
	sta WSYNC
	sta WSYNC
	sta WSYNC
	lda #$D2
	sta COLUBK
	sta WSYNC
	sta WSYNC
	sta WSYNC
	lda #2
	sta WSYNC
	sta VBLANK
	lda #33
	sta TIM64T
osw	lda INTIM
	bne osw
	jmp Main

Lose	lda STATE
	beq NewMet
	lda #15
	sta SND0
	sta SND1
	dec LIVES
	bne NewMet
	lda #0
	sta STATE
	lda #90
	sta WAITF
NewMet	lda #79
	sta MY
	jsr Rand
	and #$7F
	adc #8
	sta MX
	rts

Rand	lda RND
	lsr
	bcc r1
	eor #$B4
r1	sta RND
	rts

Pos	sta WSYNC
	sec
d15	sbc #15
	bcs d15
	eor #7
	asl
	asl
	asl
	asl
	sta HMP0,x
	sta RESP0,x
	rts

; A = BCD, X = destination (0 or 5)
Digits	pha
	lsr
	lsr
	lsr
	lsr
	sta TMP
	asl
	asl
	adc TMP
	tay
	lda #5
	sta TMP
dg1	lda Font,y
	and #$F0
	sta SBUF,x
	iny
	inx
	dec TMP
	bne dg1
	pla
	and #15
	sta TMP
	asl
	asl
	adc TMP
	tay
	txa
	sec
	sbc #5
	tax
	lda #5
	sta TMP
dg3	lda Font,y
	and #$0F
	ora SBUF,x
	sta SBUF,x
	iny
	inx
	dec TMP
	bne dg3
	rts

	org $FF00
Ship	.byte $C3,$E7,$FF,$FF,$7E,$3C,$18,$18
Met	.byte $38,$7C,$FE,$DF,$FB,$7F,$3E,$1C
Sky	.byte $66,$64,$62,$62,$60,$60,$00,$00,$00,$00
; digits from bottom to top
Font	.byte $EE,$AA,$AA,$AA,$EE
	.byte $EE,$44,$44,$CC,$44
	.byte $EE,$88,$EE,$22,$EE
	.byte $EE,$22,$66,$22,$EE
	.byte $22,$22,$EE,$AA,$AA
	.byte $EE,$22,$EE,$88,$EE
	.byte $EE,$AA,$EE,$88,$EE
	.byte $22,$22,$22,$22,$EE
	.byte $EE,$AA,$EE,$AA,$EE
	.byte $EE,$22,$EE,$AA,$EE
	org $FFFC
	.word Start
	.word Start
