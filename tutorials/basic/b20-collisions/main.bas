10 rem ==========================================
20 rem basic tutorial . part 4 . lesson 20
30 rem sprite collisions
40 rem ==========================================
50 rem what you will see: a ship flies right
60 rem towards a second ship and a wall of
70 rem blocks. the border flashes when ship
80 rem touches ship, and the screen tells you
90 rem when a ship touches the wall.
100 rem
110 rem the vic-ii checks every pixel for you.
120 rem two registers remember what touched:
130 rem 53278 (hex d01e) sprite with sprite,
140 rem 53279 (hex d01f) sprite with text or
150 rem graphics. one bit per sprite. reading
160 rem the register clears it.
170 rem commodorenavigator.com/memory-map.html
180 rem #/addr/d01e
190 rem ------------------------------------------
200 rem step 1: sprite data (lesson 19) and
210 rem the wall
220 rem ------------------------------------------
230 data 0,16,0,0,56,0,0,56,0,0,124,0,0,108,0,0,68,0,0,198,0
240 data 0,254,0,0,254,0,1,255,0,3,255,128,7,255,192,15,255,224,31,255,240
250 data 63,255,248,62,254,248,60,124,120,56,56,56,48,16,24,0,68,0,0,130,0
260 for i=0 to 62:read d:poke 832+i,d:next i
270 print "{clr}{wht}collisions"
280 rem a wall of solid blocks at column 24
290 for r=5 to 20:poke 1024+r*40+24,160
300 poke 55296+r*40+24,10:next r
310 v=53248
320 poke 2040,13:poke 2041,13
330 poke v+39,7:poke v+40,5
340 poke v+21,3
350 rem sprite 1 waits in the middle
360 poke v+2,150:poke v+3,140
370 rem ------------------------------------------
380 rem step 2: fly and check
390 rem ------------------------------------------
400 for n=1 to 3
410 x=30:y=128+n*6
420 poke v+1,y
430 rem a read clears old collisions first
440 c=peek(v+30):c=peek(v+31)
450 poke v,x
460 s=peek(v+30):rem sprite with sprite
470 g=peek(v+31):rem sprite with the wall
480 if s and 1 then poke 53280,2:goto 500
490 poke 53280,14
500 if g and 1 then 540
510 x=x+2:if x<255 then 450
520 print "{home}{down}{down}missed the wall!":goto 560
540 print "{home}{down}{down}run";n;": hit the wall at x";x
550 for t=1 to 500:next t
560 next n
570 poke 53280,14
580 print "{down}press a key"
590 get k$:if k$="" then 590
600 poke v+21,0:print "{clr}"
610 rem ------------------------------------------
620 rem why does a hit come where it does?
630 rem only pixels that are set count. the
640 rem empty corners of a sprite never collide.
650 rem that is "pixel perfect" collision, free.
660 rem ------------------------------------------
670 rem try this
680 rem 1. move sprite 1 up and down with the
690 rem    joystick and avoid the other ship.
700 rem 2. which bits are set in s when sprites
710 rem    0 and 1 touch? print s.
720 rem 3. use a space instead of a block in
730 rem    the wall: a gap to fly through.
740 rem next: lesson 21, custom characters.
750 rem ------------------------------------------
