10 if a=1 then 600
20 rem ==========================================
30 rem basic tutorial . part 6 . lesson 29
40 rem saving and loading data
50 rem ==========================================
60 rem what you will see: the spaceship sprite
70 rem from lesson 18 is saved to disk as a
80 rem file, wiped from memory, then loaded back
90 rem with load and shown.
100 rem
110 rem you need a disk in drive 8. in vice:
120 rem file, attach disk image (or create one).
130 rem
140 rem a program file (prg) starts with 2
150 rem bytes: the address it belongs at, low
160 rem byte first. load"name",8,1 puts the
170 rem rest back at that address. we write
180 rem such a file ourselves, byte by byte.
190 rem ------------------------------------------
200 rem step 1: the sprite in memory (block 13)
210 rem ------------------------------------------
220 for i=0 to 62:read v:poke 832+i,v:next i
230 data 0,16,0,0,56,0,0,56,0,0,124,0,0,108,0,0,68,0,0,198,0
240 data 0,254,0,0,254,0,1,255,0,3,255,128,7,255,192,15,255,224,31,255,240
250 data 63,255,248,62,254,248,60,124,120,56,56,56,48,16,24,0,68,0,0,130,0
260 rem ------------------------------------------
270 rem step 2: write it as a prg file
280 rem ------------------------------------------
290 print "{clr}{wht}saving the sprite..."
300 open 15,8,15
310 open 2,8,2,"@0:ship,p,w"
320 rem the address 832 = 64 + 3*256
330 print#2,chr$(64);chr$(3);
340 for i=0 to 62
350 print#2,chr$(peek(832+i));
360 next i
370 close 2
380 input#15,e,e$:close 15
390 print "status:";e;e$
400 rem ------------------------------------------
410 rem step 3: wipe it and load it back
420 rem ------------------------------------------
430 for i=0 to 62:poke 832+i,0:next i
440 print "wiped. loading..."
450 rem a load inside a program starts the
460 rem program again from the first line, but
470 rem keeps the variables. so line 10 checks
480 rem a: the second time round, a is 1 and we
490 rem jump straight to the end.
500 a=1:load"ship",8,1
600 rem ------------------------------------------
610 rem step 4: show it
620 rem ------------------------------------------
630 print "loaded! here it is:"
640 poke 2040,13:poke 53248,172:poke 53249,140
650 poke 53287,7:poke 53269,1
660 rem ------------------------------------------
670 rem the same file can be loaded by any
680 rem program, also by assembly programs, or
690 rem by typing load"ship",8,1 yourself.
700 rem the kernal's save routine at 65496
710 rem (hex ffd8) can save any memory range;
720 rem the assembly tutorial uses it.
730 rem ------------------------------------------
740 rem try this
750 rem 1. save the colors of the screen
760 rem    (55296-56295) and load them back.
770 rem 2. save a character set from lesson 21.
780 rem 3. what does a=1 do if you remove it?
790 rem next: part 7, lesson 30, going faster.
800 rem ------------------------------------------
