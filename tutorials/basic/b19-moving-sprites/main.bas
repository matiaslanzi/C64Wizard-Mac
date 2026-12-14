10 rem ==========================================
20 rem basic tutorial . part 4 . lesson 19
30 rem moving sprites
40 rem ==========================================
50 rem what you will see: a red ship flies all
60 rem the way across the screen and wraps
70 rem around, while a yellow ship follows your
80 rem joystick in port 2. q quits.
90 rem
100 rem what you will learn: moving a sprite by
110 rem changing its x and y, the 9th x bit for
120 rem the right side of the screen, and
130 rem reading the joystick (lesson 15).
140 rem
150 rem x bit 9, register 53264 (hex d010):
160 rem commodorenavigator.com/memory-map.html
170 rem #/addr/d010
180 rem ------------------------------------------
190 rem step 1: the ship from lesson 18, as
200 rem plain numbers this time: 63 bytes
210 rem ------------------------------------------
220 data 0,16,0,0,56,0,0,56,0,0,124,0,0,108,0,0,68,0,0,198,0
230 data 0,254,0,0,254,0,1,255,0,3,255,128,7,255,192,15,255,224,31,255,240
240 data 63,255,248,62,254,248,60,124,120,56,56,56,48,16,24,0,68,0,0,130,0
250 for i=0 to 62:read v:poke 832+i,v:next i
260 print "{clr}{wht}joystick in port 2 moves the yellow ship"
270 print "q quits"
280 v=53248:rem the base of the vic-ii
290 poke 2040,13:poke 2041,13
300 poke v+39,2:poke v+40,7:rem colors
310 poke v+21,3:rem sprites 0 and 1 on
320 rem ------------------------------------------
330 rem step 2: the 9th bit of x
340 rem ------------------------------------------
350 rem the screen with its border is 344
360 rem pixels wide, but one byte only goes to
370 rem 255. so each sprite has a 9th x bit,
380 rem all eight together in v+16 (53264).
390 rem for sprite 0 it is bit 0 (value 1),
400 rem for sprite 1 bit 1 (value 2).
410 rem ------------------------------------------
420 rem step 3: the main loop
430 rem ------------------------------------------
440 x=0:y=80:rem red ship
450 a=172:b=200:rem yellow ship
460 rem the red ship: one step right, wrap
470 rem around at 344.
480 x=x+3:if x>343 then x=0
490 rem low 8 bits into x, and the 9th bit
500 rem into v+16, leaving sprite 1's bit as
510 rem it is.
520 poke v,x and 255
530 m=peek(v+16) and 254
540 if x>255 then m=m or 1
550 rem the yellow ship: the joystick
560 j=peek(56320)
570 if (j and 1)=0 and b>50 then b=b-2
580 if (j and 2)=0 and b<229 then b=b+2
590 if (j and 4)=0 and a>24 then a=a-2
600 if (j and 8)=0 and a<320 then a=a+2
610 poke v+2,a and 255:poke v+3,b
620 m=m and 253:if a>255 then m=m or 2
630 poke v+16,m
640 poke v+1,y
650 get k$:if k$<>"q" then 480
660 poke v+21,0:print "{clr}"
670 rem ------------------------------------------
680 rem try this
690 rem 1. make the red ship move in a wave:
700 rem    y=80+30*sin(x/20).
710 rem 2. flip between two sprite pictures
720 rem    while the yellow ship moves (put the
730 rem    second one in block 14, at 896).
740 rem 3. why does the red ship flicker a bit
750 rem    when it crosses x=256? (the 9th bit is
760 rem    written a moment after the low byte.)
770 rem next: lesson 20, sprite collisions.
780 rem ------------------------------------------
