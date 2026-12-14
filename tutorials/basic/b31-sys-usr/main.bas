10 rem ==========================================
20 rem basic tutorial . part 7 . lesson 31
30 rem machine code from basic: sys and usr
40 rem ==========================================
50 rem what you will see: the screen filled
60 rem with balls by a basic loop, then with
70 rem hearts by machine code, with the time
80 rem each took. then a few raster line
90 rem numbers read by a usr function.
100 rem
110 rem machine code is the cpu's own language:
120 rem bytes, no interpreter in between. data
130 rem lines can hold those bytes; poke puts
140 rem them in memory; sys runs them. the
150 rem assembly tutorial explains every byte.
160 rem
170 rem we use 49152 (hex c000): 4 kb that
180 rem basic never touches. commodore
190 rem navigator calls it the upper ram:
200 rem commodorenavigator.com/memory-map.html
210 rem #/zone/upper
220 rem ------------------------------------------
230 rem step 1: poke the bytes, with a checksum
240 rem ------------------------------------------
250 rem one wrong number in data can crash the
260 rem c64, so we add them all up and compare.
270 s=0
280 for i=0 to 28:read b:poke 49152+i,b:s=s+b:next
290 if s<>3372 then print "data error!":end
300 rem the fill routine, at 49152:
310 rem  lda 251       get the character
320 rem  ldx #0
330 rem  sta 1024,x    four stores fill 1000
340 rem  sta 1280,x    bytes of the screen
350 rem  sta 1536,x
360 rem  sta 1768,x
370 rem  inx           256 times round
380 rem  bne (back)
390 rem  rts           back to basic
400 data 165,251,162,0,157,0,4,157,0,5,157,0,6
410 data 157,232,6,232,208,241,96
420 rem the usr routine, at 49172:
430 rem  lda 53266     the raster line
440 rem  tay           low byte in y
450 rem  lda #0        high byte in a
460 rem  jmp 45969     rom: make it a number
470 data 173,18,208,168,169,0,76,145,179
480 rem ------------------------------------------
490 rem step 2: the race
500 rem ------------------------------------------
510 print "{clr}";
520 t=ti:for i=1024 to 2023:poke i,81:next:a=ti-t
530 poke 251,83:t=ti:sys 49152:b=ti-t
540 print "{home}{wht}basic:";a;"   sys:";b;"   (60ths)    "
550 rem ------------------------------------------
560 rem step 3: usr, a function in machine code
570 rem ------------------------------------------
580 rem usr(x) jumps to the address in 785/786
590 rem (low, high byte). 49172 = 20+192*256.
600 rem the routine hands back a number.
610 poke 785,20:poke 786,192
620 print "raster lines:";
630 for i=1 to 4:print usr(0);:next:print
640 rem ------------------------------------------
650 rem step 4: passing values. besides poking
660 rem them (like 251 above), sys loads the
670 rem cpu registers from 780 (a), 781 (x),
680 rem 782 (y) first. lesson 32 uses that.
690 rem ------------------------------------------
700 rem try this
710 rem 1. change 83 to 160: a solid screen.
720 rem 2. change the 1st data number to 169: now
730 rem    the routine always uses... what? (and
740 rem    fix the checksum!)
750 rem 3. why is usr(0) different every time?
760 rem next: lesson 32, mixing basic and
770 rem assembly.
780 rem ------------------------------------------
