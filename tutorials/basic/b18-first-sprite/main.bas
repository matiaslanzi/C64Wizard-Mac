10 rem ==========================================
20 rem basic tutorial . part 4 . lesson 18
30 rem your first sprite
40 rem ==========================================
50 rem what you will see: a small spaceship
60 rem appears in the middle of the screen, then
70 rem a second, bigger copy of it.
80 rem
90 rem a sprite is a 24 by 21 pixel picture the
100 rem vic-ii chip draws on top of the screen,
110 rem anywhere you like. there are eight.
120 rem each row is 24 pixels = 3 bytes, so one
130 rem sprite is 21 x 3 = 63 bytes.
140 rem
150 rem the sprite registers in commodore
160 rem navigator start at 53248 (hex d000):
170 rem commodorenavigator.com/memory-map.html
180 rem #/addr/d000
190 rem ------------------------------------------
200 rem step 1: the picture, drawn in data lines
210 rem a # is a pixel, a dot is empty. the
220 rem program turns each row into 3 bytes.
230 rem ------------------------------------------
240 data "...........#............"
250 data "..........###..........."
260 data "..........###..........."
270 data ".........#####.........."
280 data ".........##.##.........."
290 data ".........#...#.........."
300 data "........##...##........."
310 data "........#######........."
320 data "........#######........."
330 data ".......#########........"
340 data "......###########......."
350 data ".....#############......"
360 data "....###############....."
370 data "...#################...."
380 data "..###################..."
390 data "..#####.#######.#####..."
400 data "..####...#####...####..."
410 data "..###.....###.....###..."
420 data "..##.......#.......##..."
430 data ".........#...#.........."
440 data "........#.....#........."
450 rem ------------------------------------------
460 rem step 2: put the bytes in memory
470 rem ------------------------------------------
480 rem the vic-ii finds a sprite's picture in
490 rem 64-byte blocks. block 13 starts at
500 rem 13*64 = 832, in the cassette buffer,
510 rem free memory when you use a disk drive.
520 print "{clr}{wht}building the sprite..."
530 b=13*64
540 for r=0 to 20
550 read a$
560 for c=0 to 2
570 v=0
580 for p=1 to 8
590 v=v*2:if mid$(a$,c*8+p,1)="#" then v=v+1
600 next p
610 poke b+r*3+c,v
620 next c
630 next r
640 rem ------------------------------------------
650 rem step 3: switch sprite 0 on
660 rem ------------------------------------------
670 rem 2040: which block sprite 0 uses. the
680 rem eight pointers are at 2040 to 2047, the
690 rem last bytes of screen memory.
700 poke 2040,13
710 rem 53248/53249: x and y of sprite 0.
720 rem x 24 and y 50 is the top left corner of
730 rem the text area. 172,140 is the middle.
740 poke 53248,172:poke 53249,140
750 rem 53287: color of sprite 0.
760 poke 53287,7
770 rem 53269: one bit per sprite, 1 = on.
780 poke 53269,1
790 print "{clr}{wht}sprite 0, press a key"
800 get k$:if k$="" then 800
810 rem ------------------------------------------
820 rem step 4: a second sprite, expanded
830 rem ------------------------------------------
840 rem sprite 1 uses the same picture. its
850 rem registers are the next ones up.
860 poke 2041,13
870 poke 53250,100:poke 53251,160
880 poke 53288,3
890 rem 53277: double width, 53271: double
900 rem height. one bit per sprite again: bit 1
910 rem = value 2 = sprite 1.
920 poke 53277,2:poke 53271,2
930 poke 53269,3:rem bits 0 and 1 = 1+2
940 print "{clr}{wht}sprite 1 is doubled. press a key"
950 get k$:if k$="" then 950
960 poke 53269,0:rem all sprites off
970 rem ------------------------------------------
980 rem try this
990 rem 1. draw your own sprite in the data lines.
1000 rem 2. show all eight sprites in a row:
1010 rem    pointers 2040-2047, x at 53248+2*n,
1020 rem    y at 53249+2*n, color at 53287+n, and
1030 rem    poke 53269,255.
1040 rem 3. what happens with x above 255? the
1050 rem    next lesson explains it.
1060 rem next: lesson 19, moving sprites.
1070 rem ------------------------------------------
