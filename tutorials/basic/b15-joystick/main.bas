10 rem ==========================================
20 rem basic tutorial . part 3 . lesson 15
30 rem reading the joystick
40 rem ==========================================
50 rem what you will see: a ball you move with
60 rem a joystick in port 2. fire changes its
70 rem color. in vice, set up a joystick in
80 rem settings, input devices, joystick.
90 rem
100 rem peek(56320) reads joystick port 2.
110 rem (#/addr/dc00 in commodore navigator.)
120 rem each direction is one bit, and a bit
130 rem is 0 while it is pressed:
140 rem   bit 0 = 1  up       bit 1 = 2  down
150 rem   bit 2 = 4  left     bit 3 = 8  right
160 rem   bit 4 = 16 fire
170 rem so j=peek(56320) and (j and 1)=0 means
180 rem up is pressed. nothing pressed: 127.
190 rem
200 s=1024:k=55296
210 poke 53280,0:poke 53281,11
220 print "{clr}{wht}joystick in port 2. q quits."
230 x=20:y=12:c=7
240 rem ------------------------------------------
250 rem the game loop
260 rem ------------------------------------------
270 j=peek(56320)
280 ox=x:oy=y
290 if (j and 1)=0 and y>2 then y=y-1
300 if (j and 2)=0 and y<24 then y=y+1
310 if (j and 4)=0 and x>0 then x=x-1
320 if (j and 8)=0 and x<39 then x=x+1
330 if (j and 16)=0 then c=(c+1) and 15
340 rem only redraw when something changed
350 if x=ox and y=oy and (j and 16)<>0 then 400
360 poke s+oy*40+ox,32
370 poke s+y*40+x,81:poke k+y*40+x,c
380 rem show the raw value on the top line
390 print "{home}{down}{lblu}value:";j;"  "
400 get k$:if k$<>"q" then 270
410 print "{clr}":poke 53281,6:poke 53280,14
420 rem ------------------------------------------
430 rem try this
440 rem 1. move two steps at a time when fire is
450 rem    held.
460 rem 2. read joystick port 1 at 56321. why do
470 rem    keys on the keyboard also change it?
480 rem 3. draw a trail in the ball's color.
490 rem next: lesson 16, timing with ti and ti$.
500 rem ------------------------------------------
510 end
