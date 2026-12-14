10 rem ==========================================
20 rem basic tutorial . part 3 . lesson 14
30 rem drawing on the screen with poke
40 rem ==========================================
50 rem what you will see: a frame around the
60 rem screen, a box, and a ball bouncing
70 rem inside the frame.
80 rem
90 rem poking screen codes into screen memory
100 rem is faster than print and you can put a
110 rem character anywhere without moving the
120 rem cursor. useful codes:
130 rem 32 space   81 ball   160 solid block
140 rem 64 and 93  horizontal and vertical line
150 rem 85 73 74 75  rounded corners
160 rem
170 rem we keep the two base addresses in
180 rem variables: s for screen, k for color.
190 s=1024:k=55296
200 poke 53280,0:poke 53281,0
210 print "{clr}"
220 rem ------------------------------------------
230 rem step 1: a frame of blocks
240 rem ------------------------------------------
250 for x=0 to 39
260 poke s+x,160:poke k+x,14
270 poke s+960+x,160:poke k+960+x,14
280 next x
290 for y=1 to 23
300 poke s+y*40,160:poke k+y*40,14
310 poke s+y*40+39,160:poke k+y*40+39,14
320 next y
330 rem ------------------------------------------
340 rem step 2: a box with rounded corners
350 rem ------------------------------------------
360 rem a subroutine-like block: set r and c
370 rem (top left), w and h (size), then draw.
380 r=3:c=5:w=12:h=5
390 p=s+r*40+c
400 poke p,85:poke p+w-1,73
410 poke p+(h-1)*40,74:poke p+(h-1)*40+w-1,75
420 for x=1 to w-2
430 poke p+x,64:poke p+(h-1)*40+x,64
440 next x
450 for y=1 to h-2
460 poke p+y*40,93:poke p+y*40+w-1,93
470 next y
480 for y=0 to h-1:for x=0 to w-1
490 poke k+r*40+c+y*40+x,7
500 next x,y
510 rem ------------------------------------------
520 rem step 3: a bouncing ball
530 rem ------------------------------------------
540 rem x,y is the position, dx,dy the step.
550 rem when the ball reaches a wall, the step
560 rem turns around: dx=-dx.
570 x=20:y=12:dx=1:dy=1
580 for t=1 to 400
590 poke s+y*40+x,32
600 x=x+dx:y=y+dy
610 if x=1 or x=38 then dx=-dx
620 if y=1 or y=23 then dy=-dy
630 poke s+y*40+x,81:poke k+y*40+x,1
640 next t
650 rem ------------------------------------------
660 rem try this
670 rem 1. make the ball leave a trail: remove
680 rem    the poke of 32 in line 590.
690 rem 2. add a second ball with its own x2,y2.
700 rem 3. make the ball bounce off the box too:
710 rem    peek the cell it moves into, and turn
720 rem    around if it is not a space.
730 rem next: lesson 15, reading the joystick.
740 rem ------------------------------------------
750 print "{home}";:for i=1 to 21:print:next
760 end
