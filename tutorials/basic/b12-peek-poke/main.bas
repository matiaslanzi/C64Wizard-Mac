10 rem ==========================================
20 rem basic tutorial . part 3 . lesson 12
30 rem peek and poke: the memory map from basic
40 rem ==========================================
50 rem what you will see: values read straight
60 rem from memory and the chips, a letter put
70 rem on the screen without print, and the
80 rem raster line changing as you watch.
90 rem
100 rem the c64 has 65536 memory addresses,
110 rem 0 to 65535. each holds a number from 0
120 rem to 255. peek(a) reads address a.
130 rem poke a,v writes value v to address a.
140 rem some addresses are ram, some rom, and
150 rem some are the chips: writing to them
160 rem changes the hardware.
170 rem the full map, with every address
180 rem explained, is in commodore navigator:
190 rem commodorenavigator.com/memory-map.html
200 rem
210 print "{clr}{wht}peek and poke"
220 print
230 rem ------------------------------------------
240 rem step 1: peek some interesting places
250 rem ------------------------------------------
260 rem 53281: background color (#/addr/d021).
270 rem the top 4 bits read as 1s, so and 15.
280 rem 646: the color print uses now.
290 rem 43,44: where your basic program
300 rem starts, low byte and high byte.
310 rem 40960: the first byte of basic rom.
320 print "{lblu}background color:";peek(53281)and15
330 print "text color:";peek(646)
340 print "program starts at";peek(43)+256*peek(44)
350 print "basic rom, 1st byte:";peek(40960)
360 print
370 rem ------------------------------------------
380 rem step 2: poke the screen directly
390 rem ------------------------------------------
400 rem screen memory starts at 1024: one byte
410 rem per character cell, 40 per row. color
420 rem memory starts at 55296, same layout.
430 rem the byte is a screen code: 1 is a, 2
440 rem is b ... not the same as chr$ codes!
450 rem cell for row r, column c: 1024+r*40+c
460 r=12:c=20
470 poke 1024+r*40+c,1
480 poke 55296+r*40+c,7
490 rem a yellow a in the middle of the screen
500 rem ------------------------------------------
510 rem step 3: a value that changes by itself
520 rem ------------------------------------------
530 rem 53266 (#/addr/d012) is the line the
540 rem video chip draws right now. it changes
550 rem 15000 times a second, so every peek
560 rem gives something different.
570 print "{yel}raster line: (any key stops)"
575 print
580 print "{up}";peek(53266);"  "
590 get k$:if k$="" then 580
600 print:print:print:print
610 rem ------------------------------------------
620 rem try this
630 rem 1. poke 53280,peek(53281): the border
640 rem    takes the background's color.
650 rem 2. fill the top row with screen code 81
660 rem    (a ball) using a for loop and poke.
670 rem 3. try poke 40960,0 then peek(40960).
680 rem    it didn't change: it is rom. (the
690 rem    poke went to the ram underneath.)
700 rem next: lesson 13, colors and color ram.
710 rem ------------------------------------------
720 end
