10 rem ==========================================
20 rem basic tutorial . part 1 . lesson 5
30 rem for loops
40 rem ==========================================
50 rem what you will see: counting, a times
60 rem table, and a color bar made of loops.
70 rem
80 rem for i=1 to 10 ... next i  runs the lines
90 rem in between ten times, i = 1, 2 ... 10.
100 rem step changes how much i grows each time.
110 rem
120 print "{clr}{wht}for loops"
130 print
140 rem ------------------------------------------
150 rem step 1: count from 1 to 10
160 rem ------------------------------------------
170 print "{lblu}";
180 for i=1 to 10
190 print i;
200 next i
210 print:print
220 rem ------------------------------------------
230 rem step 2: step, counting by twos and down
240 rem ------------------------------------------
250 for i=0 to 20 step 2:print i;:next i
260 print
270 for i=10 to 1 step -1:print i;:next i
280 print "{yel}lift off!"
290 print
300 rem ------------------------------------------
310 rem step 3: a loop inside a loop
320 rem ------------------------------------------
330 rem the inner loop (c) runs completely for
340 rem every turn of the outer loop (r).
350 rem tab(n) moves to column n on the line.
360 print "{lgrn}times table"
370 for r=1 to 5
380 for c=1 to 5
390 print tab(c*5);r*c;
400 next c
410 print
420 next r
430 print
440 rem ------------------------------------------
450 rem step 4: chr$ in a loop: a color bar
460 rem ------------------------------------------
470 rem chr$(n) is the character with petscii
480 rem code n. color codes are characters too.
490 rem the 16 color codes are listed in the
500 rem data line below (read/data: lesson 9).
510 rem chr$(18) is reverse on, so a space
520 rem prints as a colored block.
530 for i=1 to 16
540 read c
550 print chr$(c);chr$(18);"  ";
560 next i
570 print chr$(146);"{lblu}"
580 data 144,5,28,159,156,30,31,158
590 data 129,149,150,151,152,153,154,155
600 rem ------------------------------------------
610 rem step 5: a loop as a delay
620 rem ------------------------------------------
630 rem an empty loop just wastes time: about
640 rem a second for 1000 rounds on a c64.
650 print:print "{wht}wait for it...";
660 for d=1 to 1000:next d
670 print " done!"
680 rem ------------------------------------------
690 rem try this
700 rem 1. print the 7 times table up to 7*12.
710 rem 2. draw a triangle of stars: 1 star on
720 rem    the first line, 2 on the next ... 10.
730 rem 3. flash the border 50 times using a
740 rem    loop and poke 53280,i.
750 rem next: lesson 6, gosub.
760 rem ------------------------------------------
770 end
