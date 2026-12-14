10 rem ==========================================
20 rem basic tutorial . part 3 . lesson 13
30 rem border, background and color ram
40 rem ==========================================
50 rem what you will see: all 16 colors with
60 rem their numbers, the border flashing, and
70 rem a text recolored without reprinting it.
80 rem
90 rem 53280 border color   (#/addr/d020)
100 rem 53281 background      (#/addr/d021)
110 rem 646   text color for print
120 rem 55296 color ram: one color for each
130 rem       cell, 55296 to 56295
140 rem the c64 colors, 0 to 15:
150 rem 0 black 1 white 2 red 3 cyan 4 purple
160 rem 5 green 6 blue 7 yellow 8 orange
170 rem 9 brown 10 light red 11 dark grey
180 rem 12 grey 13 light green 14 light blue
190 rem 15 light grey
200 rem
210 poke 53280,0:poke 53281,0
220 print "{clr}{wht}the 16 colors"
230 print
240 rem ------------------------------------------
250 rem step 1: a bar for every color
260 rem ------------------------------------------
270 rem poke 646 sets the color of the next
280 rem print, like the color keys do.
290 for c=0 to 15
300 poke 646,c
310 print "{rvon}    {rvof}";
320 poke 646,1
330 print c
340 next c
350 rem ------------------------------------------
360 rem step 2: flash the border
370 rem ------------------------------------------
380 for i=1 to 50
390 poke 53280,i and 15
400 next i
410 poke 53280,0
420 rem ------------------------------------------
430 rem step 3: recolor text through color ram
440 rem ------------------------------------------
450 rem the words below are printed once. then
460 rem color ram changes their colors,
470 rem cycling, without printing again.
480 print "{home}";tab(20);"{wht}color ram!"
490 for t=1 to 64
500 for x=0 to 10
510 poke 55296+20+x,(x+t) and 15
520 next x
530 next t
540 rem ------------------------------------------
550 rem try this
560 rem 1. make the background color follow the
570 rem    border as it flashes.
580 rem 2. recolor the whole top row in red with
590 rem    one loop over color ram.
600 rem 3. what happens if you poke color ram
610 rem    with 16? or 255? (only 4 bits count)
620 rem next: lesson 14, drawing with poke.
630 rem ------------------------------------------
640 end
