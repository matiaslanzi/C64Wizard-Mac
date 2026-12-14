10 rem ==========================================
20 rem basic tutorial . part 4 . lesson 22
30 rem a hires bitmap
40 rem ==========================================
50 rem what you will see: the screen turns into
60 rem a 320 x 200 pixel drawing area. it fills
70 rem with stripes, clears (slowly: about 30
80 rem seconds), then draws axes, a sine curve
90 rem and a circle, one pixel at a time.
100 rem
110 rem in bitmap mode every pixel is one bit.
120 rem 320 x 200 / 8 = 8000 bytes. we put them
130 rem at 8192 (hex 2000). bit 5 of 53265 turns
140 rem bitmap mode on, bit 3 of 53272 moves the
150 rem bitmap to 8192.
160 rem commodorenavigator.com/memory-map.html
170 rem #/addr/d011
180 rem ------------------------------------------
190 rem step 1: protect the bitmap from basic
200 rem ------------------------------------------
210 rem top of basic memory to 32*256 = 8192
220 rem (lesson 21 did the same at 12288).
230 poke 52,32:poke 56,32:clr
240 b=8192
250 rem ------------------------------------------
260 rem step 2: bitmap mode on
270 rem ------------------------------------------
280 poke 53265,peek(53265) or 32
290 poke 53272,peek(53272) or 8
300 poke 53280,6
310 rem ------------------------------------------
320 rem step 3: colors
330 rem ------------------------------------------
340 rem screen memory (1024) no longer holds
350 rem characters. each byte gives the colors
360 rem of an 8 x 8 pixel cell: high 4 bits for
370 rem pixels that are on, low 4 bits for off.
380 rem yellow 7 on blue 6: 7*16+6 = 118.
390 for i=1024 to 2023:poke i,118:next i
400 rem ------------------------------------------
410 rem step 4: clear the bitmap
420 rem ------------------------------------------
430 rem whatever was in memory shows up as
440 rem stripes until we clear it. basic needs
450 rem a while for 8000 pokes.
460 for i=b to b+7999:poke i,0:next i
470 rem ------------------------------------------
480 rem step 5: plotting a pixel
490 rem ------------------------------------------
500 rem the bitmap is laid out in cells, like
510 rem characters: 8 bytes go down a cell, then
520 rem the next cell to the right. so for pixel
530 rem x,y the byte is:
540 rem  b + int(y/8)*320 + int(x/8)*8 + (y and 7)
550 rem and the bit inside it is 7-(x and 7).
560 rem the subroutine at 1000 plots x,y.
570 rem ------------------------------------------
580 rem step 6: draw
590 rem ------------------------------------------
600 for x=0 to 319:y=100:gosub 1000:next x
610 for y=0 to 199:x=160:gosub 1000:next y
620 for x=0 to 319
630 y=100-int(60*sin((x-160)/25)):gosub 1000
640 next x
650 for a=0 to 6.3 step .03
660 x=160+int(70*cos(a)):y=100+int(70*sin(a))
670 gosub 1000
680 next a
690 get k$:if k$="" then 690
700 rem ------------------------------------------
710 rem step 7: back to text
720 rem ------------------------------------------
730 poke 53265,peek(53265) and 223
740 poke 53272,peek(53272) and 247
750 poke 53280,14:print "{clr}"
760 end
1000 rem ------------------------------------------
1010 rem plot x,y
1020 rem ------------------------------------------
1030 p=b+int(y/8)*320+int(x/8)*8+(y and 7)
1040 poke p,peek(p) or 2^(7-(x and 7))
1050 return
1060 rem ------------------------------------------
1070 rem try this
1080 rem 1. write an unplot subroutine that turns
1090 rem    a pixel off with and 255-2^(...).
1100 rem 2. draw a line from x1,y1 to x2,y2.
1110 rem 3. give each half of the screen its own
1120 rem    colors through screen memory.
1130 rem next: part 5, lesson 23, sound.
1140 rem ------------------------------------------
