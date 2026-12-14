// Sprites from sprites.spriteproject, exported by C64Wizard
// Put them at a 64-byte boundary; pointer = address / 64.
// 8 sprites, 64 bytes each (63 bytes of pixels + 1 pad byte)
.label sprite_background = $06
.label sprite_multicolor1 = $0a
.label sprite_multicolor2 = $07
.label sprite_0_color = $01
.label sprite_0_multicolor = 0
.label sprite_1_color = $08
.label sprite_1_multicolor = 1
.label sprite_2_color = $08
.label sprite_2_multicolor = 1
.label sprite_3_color = $08
.label sprite_3_multicolor = 1
.label sprite_4_color = $08
.label sprite_4_multicolor = 1
.label sprite_5_color = $01
.label sprite_5_multicolor = 0
.label sprite_6_color = $01
.label sprite_6_multicolor = 0
.label sprite_7_color = $01
.label sprite_7_multicolor = 0
sprite_0:
  .byte $00,$18,$00,$00,$3c,$00,$00,$3c
  .byte $00,$00,$7e,$00,$00,$66,$00,$00
  .byte $66,$00,$00,$ff,$00,$00,$ff,$00
  .byte $01,$ff,$80,$03,$ff,$c0,$07,$ff
  .byte $e0,$0f,$ff,$f0,$1f,$ff,$f8,$3f
  .byte $ff,$fc,$3c,$ff,$3c,$38,$7e,$1c
  .byte $30,$3c,$0c,$00,$3c,$00,$00,$66
  .byte $00,$00,$c3,$00,$01,$81,$80,$00
sprite_1:
  .byte $00,$ff,$00,$0f,$aa,$f0,$3a,$aa
  .byte $ac,$3a,$96,$ac,$ea,$96,$ab,$ea
  .byte $96,$ab,$ea,$96,$ab,$ea,$96,$ab
  .byte $ea,$96,$ab,$ea,$96,$ab,$ea,$96
  .byte $ab,$ea,$96,$ab,$ea,$96,$ab,$ea
  .byte $96,$ab,$ea,$96,$ab,$3a,$96,$ac
  .byte $3a,$aa,$ac,$0f,$aa,$f0,$00,$ff
  .byte $00,$00,$00,$00,$00,$00,$00,$00
sprite_2:
  .byte $00,$3f,$00,$00,$ea,$c0,$03,$aa
  .byte $b0,$03,$a6,$b0,$0e,$a6,$ac,$0e
  .byte $a6,$ac,$0e,$a6,$ac,$0e,$a6,$ac
  .byte $0e,$a6,$ac,$0e,$a6,$ac,$0e,$a6
  .byte $ac,$0e,$a6,$ac,$0e,$a6,$ac,$0e
  .byte $a6,$ac,$0e,$a6,$ac,$03,$a6,$b0
  .byte $03,$aa,$b0,$00,$ea,$c0,$00,$3f
  .byte $00,$00,$00,$00,$00,$00,$00,$00
sprite_3:
  .byte $00,$3c,$00,$00,$3c,$00,$00,$eb
  .byte $00,$00,$eb,$00,$00,$e7,$00,$00
  .byte $e7,$00,$00,$e7,$00,$00,$e7,$00
  .byte $00,$e7,$00,$00,$e7,$00,$00,$e7
  .byte $00,$00,$e7,$00,$00,$e7,$00,$00
  .byte $e7,$00,$00,$e7,$00,$00,$e7,$00
  .byte $00,$eb,$00,$00,$3c,$00,$00,$3c
  .byte $00,$00,$00,$00,$00,$00,$00,$00
sprite_4:
  .byte $00,$fc,$00,$03,$ab,$00,$0e,$aa
  .byte $c0,$0e,$9a,$c0,$3a,$9a,$b0,$3a
  .byte $9a,$b0,$3a,$9a,$b0,$3a,$9a,$b0
  .byte $3a,$9a,$b0,$3a,$9a,$b0,$3a,$9a
  .byte $b0,$3a,$9a,$b0,$3a,$9a,$b0,$3a
  .byte $9a,$b0,$3a,$9a,$b0,$0e,$9a,$c0
  .byte $0e,$aa,$c0,$03,$ab,$00,$00,$fc
  .byte $00,$00,$00,$00,$00,$00,$00,$00
sprite_5:
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
sprite_6:
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
sprite_7:
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
  .byte $00,$00,$00,$00,$00,$00,$00,$00
