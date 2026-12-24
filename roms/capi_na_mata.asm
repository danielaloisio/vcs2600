; Capi na Mata - jogo original para Atari 2600 (4K NTSC)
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
REFP0	= $0B
REFP1	= $0C
RESM1	= $13
ENAM1	= $1E
; ---- RAM
PX	= $80
PY	= $81	; linha dos pes (1 = 2 linhas de TV)
PYF	= $82
VY	= $83
VYF	= $84
EX	= $85	; bicho
EY	= $86
EDIR	= $87
SCR	= $88	; tela 0-31
ROOM	= $89
STATE	= $8A	; 0 titulo 1 jogo 2 morrendo 3 fim 4 vitoria
WAITF	= $8B
LIVES	= $8C
FRAME	= $8D
TIME	= $8E
FRUIT	= $8F
FLAGS	= $90	; 4 bytes: frutas ja pegas
P0P	= $94
P1P	= $96
FX	= $98
FY	= $99
PLAT	= $9A
GPF1	= $9B
GPF2	= $9C
SKY	= $9D
MIST	= $9E
ECOL	= $9F
TRUNK	= $A0
TMP	= $A1
OLDY	= $A2
OLDF	= $A3
GROUND	= $A4
ENTX	= $A5
SND	= $A6	; som: tempo
SNDK	= $A7	; som: tipo
DIRF	= $A8
ETYPE	= $A9
POND	= $AA
COL	= $AB
SBUF	= $AC	; 10 bytes do placar
MOVE	= $B6

	org $F000
Start	sei
	cld
	ldx #0
	txa
clr	dex
	txs
	pha
	bne clr
	jsr Setup
	lda #0
	sta STATE
	sta PY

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
	lda SWCHB
	lsr
	bcs norst
	jsr Setup
norst	jsr Logic
	jsr Frame
vbw	lda INTIM
	bne vbw
	sta WSYNC
	sta VBLANK
; ==== placar
	ldx #4
	sta WSYNC
row	ldy #4
rl	sta WSYNC
	lda SBUF,x
	sta PF1
	ds 16,$EA
	lda SBUF+5,x
	sta PF1
	dey
	bne rl
	dex
	bpl row
	sta WSYNC
	lda #0
	sta PF1
	sta COLUP1
	ldx #3
	jsr Skip
	ldx LIVES
	lda LifeT,x
	sta WSYNC
	sta PF1
	sta WSYNC
	sta WSYNC
	sta WSYNC
	lda #0
	sta PF1
	lda SCR
	and #3
	clc
	adc #7
	tax
	ldy #8
; ==== copa das arvores, 24 linhas
	sta WSYNC
	lda #1
	sta CTRLPF
	lda SKY
	sta COLUBK
	lda #$D4
	sta COLUPF
	lda #$28
	sta COLUP0
	lda #$34
	sta COLUP1
can	lda #3
	sta TMP
cl	sta WSYNC
	lda C0,x
	sta PF0
	lda C1,x
	sta PF1
	lda C2,x
	sta PF2
	dec TMP
	bne cl
	dex
	dey
	bne can
	sta WSYNC
	lda #0
	sta PF0
	sta PF2
	lda TRUNK
	sta PF1
	lda #$F2
	sta COLUPF
	ldy #47
	ldx #0
	txa
; ==== area de jogo, 96 linhas
K	sta WSYNC
	sta GRP0
	stx PF2
	cpy #12
	bne ks
	lda MIST
	sta COLUBK
	lda ECOL
	sta COLUP1
ks	tya
	sec
	sbc EY
	cmp #8
	bcc ke
	lda #0
	beq kf
ke	lda (P1P),y
kf	sta WSYNC
	sta GRP1
	tya
	sec
	sbc FY
	cmp #3
	lda #0
	rol
	eor #1
	asl
	sta ENAM1
	dey
	lda PlatT,y
	and PLAT
	tax
	tya
	sec
	sbc PY
	cmp #8
	bcc kg
	lda #0
	beq kh
kg	lda (P0P),y
kh	cpy #$FF
	bne K
; ==== chao e lagos
	sta WSYNC
	ldx #$C8
	ldy #$96
	lda GPF1
	sta WSYNC
	stx COLUPF
	sty COLUBK
	sta PF1
	lda #$F0
	sta PF0
	lda GPF2
	sta PF2
	lda #0
	sta GRP0
	sta GRP1
	sta ENAM1
	ldx #4
	jsr Skip
	lda #$F4
	sta COLUPF
	lda #$94
	sta COLUBK
	ldx #8
	jsr Skip
	lda #$F2
	sta COLUPF
	lda #$92
	sta COLUBK
	ldx #29
	jsr Skip
	lda #2
	sta VBLANK
	lda #0
	sta PF0
	sta PF1
	sta PF2
	lda #35
	sta TIM64T
osw	lda INTIM
	bne osw
	jmp Main

Skip	sta WSYNC
	dex
	bne Skip
	rts

; ==== nova partida
Setup	ldx #3
	lda #0
su1	sta FLAGS,x
	dex
	bpl su1
	sta SCR
	sta FRUIT
	sta DIRF
	sta SND
	lda #$99
	sta TIME
	lda #3
	sta LIVES
	lda #1
	sta STATE
	lda #8
	sta ENTX
	lda #$00
	sta OLDF
; ==== renascer na entrada da tela
Respawn	lda ENTX
	sta PX
	lda #16
	sta PY
	lda #0
	sta PYF
	sta VY
	sta VYF
	sta GROUND
	lda #1
	sta STATE
; ==== monta a tela SCR
Enter	ldx SCR
	lda Rooms,x
	sta ROOM
	and #7
	sta POND
	tax
	lda Pond1,x
	sta GPF1
	lda Pond2,x
	sta GPF2
	lda ROOM
	lsr
	lsr
	lsr
	and #3
	sta ETYPE
	tax
	lda EYtab,x
	sta EY
	lda ECtab,x
	sta ECOL
	lda #1
	sta EDIR
	lda #80
	cpx #1
	bne en1
	lda #74
	ldx POND
	beq en1
	cpx #3
	beq en1
	lda #116
en1	sta EX
	lda #0
	sta PLAT
	ldx #14
	lda ROOM
	and #$20
	beq en2
	lda #$F0
	sta PLAT
	ldx #24
en2	stx FY
	lda #78
	sta FX
	lda ROOM
	and #$40
	beq nofr
	jsr FlagIx
	and FLAGS,x
	beq en3
nofr	lda #200
	sta FY
en3	lda SCR
	and #3
	tax
	lda TrunkT,x
	sta TRUNK
	lda SCR
	lsr
	lsr
	lsr
	tax
	lda SkyT,x
	sta SKY
	lda MistT,x
	sta MIST
	rts

; X = byte, A = mascara da fruta desta tela
FlagIx	lda SCR
	and #7
	tax
	lda HoleM,x
	pha
	lda SCR
	lsr
	lsr
	lsr
	tax
	pla
	rts

; ==== logica
Logic	lda STATE
	beq wait
	cmp #1
	beq Play
	cmp #2
	beq Dying
	cmp #4
	bne wait
	lda FRAME
	sta SKY
	asl
	sta MIST
wait	lda #0
	sta MOVE
	lda WAITF
	beq wa1
	dec WAITF
	rts
wa1	bit INPT4
	bmi wa2
	jmp Setup
wa2	rts

Dying	lda #0
	sta MOVE
	lda POND
	beq dy1
	lda FRAME
	and #3
	bne dy1
	lda PY
	bpl dy1
	cmp #$F8
	beq dy1
	dec PY
dy1	dec WAITF
	bne wa2
	dec LIVES
	beq over
	jmp Respawn
over	lda #3
	sta STATE
	lda #60
	sta WAITF
	rts

Play	lda #0
	sta MOVE
	lda SWCHA
	bmi nr
	inc PX
	inc MOVE
	lda #0
	sta DIRF
nr	lda SWCHA
	and #$40
	bne nl
	dec PX
	inc MOVE
	lda #8
	sta DIRF
nl	lda PX
	cmp #200
	bcs exl
	cmp #145
	bcc noex
	inc SCR
	lda #2
	sta PX
	lda #8
	bne exc
exl	dec SCR
	lda #143
	sta PX
	lda #136
exc	sta ENTX
	lda SCR
	and #31
	sta SCR
	jsr Enter
noex
; pulo
	lda INPT4
	and #$80
	tax
	cmp OLDF
	stx OLDF
	beq nj
	txa
	bne nj
	lda GROUND
	beq nj
	ldx #1
	stx VY
	dex
	stx VYF
	lda #12
	sta SND
	lda #0
	sta SNDK
nj
; mare: o lago abre e fecha
	lda POND
	cmp #4
	bne notide
	lda FRAME
	rol
	rol
	rol
	and #3
	tax
	lda Tide,x
	sta GPF2
notide
; gravidade
	lda PY
	sta OLDY
	lda VYF
	sec
	sbc #$0B
	sta VYF
	bcs gv1
	dec VY
gv1	lda PYF
	clc
	adc VYF
	sta PYF
	lda PY
	adc VY
	sta PY
	lda #0
	sta GROUND
; coluna sob o centro da capivara, espelhada
	lda PX
	clc
	adc #8
	lsr
	lsr
	cmp #20
	bcc cm
	eor #$FF
	adc #39
cm	sta COL
	lda VY
	bpl air
	lda PY
	bmi floor
	lda PLAT
	beq air
	lda OLDY
	cmp #10
	bcc air
	lda PY
	cmp #10
	bcs air
	lda COL
	cmp #16
	bcc air
	lda #10
	bne land
floor	lda COL
	sec
	sbc #4
	bcc solid
	tax
	lda HoleM,x
	cpx #8
	bcs f2
	and GPF1
	jmp f3
f2	and GPF2
f3	bne solid
	jmp Die
solid	lda #0
land	sta PY
	lda #0
	sta PYF
	sta VY
	sta VYF
	inc GROUND
air
; fruta
	lda FY
	cmp #200
	beq nof
	lda PX
	sec
	sbc FX
	clc
	adc #14
	cmp #18
	bcs nof
	lda FY
	sec
	sbc PY
	clc
	adc #2
	cmp #11
	bcs nof
	lda #200
	sta FY
	jsr FlagIx
	ora FLAGS,x
	sta FLAGS,x
	lda #24
	sta SND
	lda #1
	sta SNDK
	sed
	lda FRUIT
	clc
	adc #1
	sta FRUIT
	cld
	cmp #$16
	bne nof
	lda #4
	sta STATE
	lda #120
	sta WAITF
	rts
nof
; bichos
	ldx ETYPE
	beq noen
	cpx #2
	bne nroll
	dec EX
	bne mvd
	lda #143
	sta EX
nroll	cpx #3
	bne mvd
	lda EX
	clc
	adc EDIR
	sta EX
	cmp #20
	beq turn
	cmp #130
	bne mvd
turn	lda #0
	sec
	sbc EDIR
	sta EDIR
mvd	lda PX
	sec
	sbc EX
	clc
	adc #10
	cmp #20
	bcs noen
	lda PY
	sec
	sbc EY
	clc
	adc #6
	cmp #11
	bcc Die
noen
; relogio
	lda FRAME
	and #127
	bne pl9
	sed
	lda TIME
	sec
	sbc #1
	sta TIME
	cld
	bne pl9
	jmp over
pl9	rts

Die	lda #2
	sta STATE
	sta SNDK
	lda #60
	sta WAITF
	lda #40
	sta SND
	rts

; ==== prepara o quadro: sons, placar, ponteiros, posicoes
Frame	lda SND
	beq quiet
	dec SND
	ldx SNDK
	lda SndC,x
	sta AUDC0
	lda SND
	cpx #2
	bne sn1
	eor #$1F
sn1	lsr
	sta AUDF0
	lda #8
	bne sn2
quiet	lda #0
sn2	sta AUDV0
; batuque
	lda #15
	sta AUDC1
	lda FRAME
	lsr
	lsr
	lsr
	lsr
	and #7
	tax
	lda BeatF,x
	sta AUDF1
	lda FRAME
	and #15
	cmp #4
	lda #0
	bcs bt1
	lda STATE
	cmp #1
	beq bt2
	lda #0
	beq bt1
bt2	lda #4
bt1	sta AUDV1
	lda FRUIT
	ldx #0
	jsr Digits
	lda TIME
	ldx #5
	jsr Digits
; animacao
	lda #$EE
	ldx GROUND
	beq an1
	lda MOVE
	beq an0
	lda PX
	and #4
	beq an1
an0	lda #$E0
	bne an2
an1	lda #$E8
an2	sec
	sbc PY
	sta P0P
	ldx #$FE
	stx P0P+1
	stx P1P+1
	ldy ETYPE
	lda EGfx,y
	sec
	sbc EYtab,y
	sta P1P
	lda DIRF
	sta REFP0
	lda FRAME
	lsr
	and #8
	sta REFP1
	lda PX
	ldx #0
	jsr Pos
	lda EX
	ldx #1
	jsr Pos
	lda FX
	ldx #3
	jsr Pos
	sta WSYNC
	sta HMOVE
	lda #5
	sta NUSIZ0
	lda #$25
	sta NUSIZ1
	lda #2
	sta CTRLPF
	lda #$36
	sta COLUP0
	lda #$1C
	sta COLUP1
	lda #0
	sta COLUBK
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

; A = BCD, X = destino
Digits	pha
	lsr
	lsr
	lsr
	lsr
	jsr Mul5
dg1	lda Font,y
	and #$F0
	sta SBUF,x
	iny
	inx
	dec TMP
	bne dg1
	txa
	sec
	sbc #5
	tax
	pla
	and #15
	jsr Mul5
dg3	lda Font,y
	and #$0F
	ora SBUF,x
	sta SBUF,x
	iny
	inx
	dec TMP
	bne dg3
	rts
Mul5	sta TMP
	asl
	asl
	adc TMP
	tay
	lda #5
	sta TMP
	rts

	org $FD00
; lago(0-2) + bicho*8 + galho $20 + fruta $40
Rooms	.byte $40,$01,$48,$61,$03,$50,$02,$49
	.byte $18,$64,$0B,$70,$04,$4A,$19,$62
	.byte $13,$0C,$68,$11,$5B,$02,$74,$18
	.byte $4B,$11,$0C,$72,$43,$1C,$68,$0A
PlatT	ds 8,0
	.byte $FF,$FF
	ds 38,0
Pond1	.byte $FF,$FF,$FF,$F0,$FF
Pond2	.byte $FF,$1F,$0F,$FF,$FF
Tide	.byte $FF,$3F,$0F,$3F
HoleM	.byte $80,$40,$20,$10,$08,$04,$02,$01
	.byte $01,$02,$04,$08,$10,$20,$40,$80
EYtab	.byte 200,0,0,7
ECtab	.byte 0,$34,$04,$00
EGfx	.byte $C0,$C0,$C8,$D0
TrunkT	.byte $18,$60,$0C,$C3
SkyT	.byte $9A,$54,$82,$0A
MistT	.byte $CA,$5A,$76,$CC
LifeT	.byte $00,$80,$A0,$A8
SndC	.byte $04,$0C,$03
BeatF	.byte 12,20,12,16,12,20,16,24
C0	.byte $00,$80,$10,$50,$D0,$F0,$F0,$F0,$F0,$F0,$F0
C1	.byte $10,$18,$3C,$7E,$7E,$EF,$FF,$FF,$FF,$FF,$FF
C2	.byte $02,$43,$47,$E7,$EF,$FE,$FF,$FF,$FF,$FF,$FF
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
; desenhos, de baixo para cima
	org $FEC0
Snake	.byte $7E,$FF,$C0,$7C,$06,$06,$0F,$0D
Roll	.byte $3C,$7E,$DB,$B5,$AD,$DB,$7E,$3C
Bat	.byte $18,$3C,$FF,$DB,$81,$00,$00,$00
	org $FEE0
Capi1	.byte $66,$66,$7E,$FF,$FF,$FD,$0F,$04
Capi2	.byte $C3,$42,$7E,$FF,$FF,$FD,$0F,$04
	org $FFFC
	.word Start
	.word Start
