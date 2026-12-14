10 rem ==========================================
20 rem basic tutorial . part 7 . lesson 32
30 rem mixing basic and assembly: a mini game
40 rem ==========================================
50 rem what you will see: a star field rushing
60 rem past your ship (the > on the left).
70 rem move with w and s (or joystick port 2)
80 rem and dodge the stars. after 300 steps
90 rem the game shows how often you were hit.
100 rem
110 rem the game logic is basic: easy to write
120 rem and change. the one slow job, moving
130 rem the whole screen one place left, is a
140 rem 47-byte machine code routine. that's
150 rem how many c64 games written in basic
160 rem got their speed.
170 rem ------------------------------------------
180 rem step 1: the routine, from data
190 rem ------------------------------------------
200 rem it copies screen bytes 1025-2023 one
210 rem place down, a times. a comes from
220 rem address 780: sys puts it in the cpu's
230 rem a register before it starts.
240 rem (the assembly tutorial, lesson 45, is
250 rem all about fast copying like this.)
260 s=0:for i=0 to 46:read b:poke 49152+i,b:s=s+b:next
270 if s<>6144 then print "data error!":end
280 data 133,251,162,0,189,1,4,157,0,4,232,208,247
290 data 189,1,5,157,0,5,232,208,247,189,1,6,157
300 data 0,6,232,208,247,189,1,7,157,0,7,232,224
310 data 231,208,245,198,251,208,212,96
320 rem ------------------------------------------
330 rem step 2: set up
340 rem ------------------------------------------
350 poke 53280,0:poke 53281,0:print "{clr}"
360 for i=55296 to 56295:poke i,1:next
370 y=12:h=0:sc=1024:x=sc+5
380 rem ------------------------------------------
390 rem step 3: the game loop
400 rem ------------------------------------------
405 rem (n counts the steps. not st: that name
406 rem is basic's disk status, lesson 27.)
410 for n=1 to 300
420 rem new stars at the right edge
430 for r=0 to 24:poke sc+r*40+39,32:next
440 for k=1 to 2:poke sc+int(rnd(1)*25)*40+39,46:next
450 rem scroll once: a=1 into 780, then sys
460 poke x+y*40,32:poke 780,1:sys 49152
470 rem move the ship
480 get k$:j=peek(56320)
490 if (k$="w" or (j and 1)=0) and y>0 then y=y-1
500 if (k$="s" or (j and 2)=0) and y<24 then y=y+1
510 rem a star where the ship goes? a hit.
520 if peek(x+y*40)=46 then h=h+1:poke 53280,2
530 poke x+y*40,62
540 if peek(53280)and 15 then poke 53280,0
550 next n
560 print "{clr}{wht}game over. you were hit";h;"times."
570 poke 53281,6:poke 53280,14
580 rem ------------------------------------------
590 rem try this
600 rem 1. scroll 2 places a step: poke 780,2.
610 rem 2. write the routine in c64wizard as an
620 rem    assembly project, build it, and load
630 rem    it with load"name",8,1 (lesson 29)
640 rem    instead of data lines.
650 rem 3. remove the sys and scroll in basic
660 rem    with a for loop. how slow is it?
670 rem next: part 8, lesson 33, projects.
680 rem ------------------------------------------
