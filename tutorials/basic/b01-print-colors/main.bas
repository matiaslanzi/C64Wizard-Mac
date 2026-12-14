10 rem ==========================================
20 rem basic tutorial . part 1 . lesson 1
30 rem print, colors and the screen
40 rem ==========================================
50 rem what you will see: a cleared screen,
60 rem text in several colors, and a black
70 rem border and background.
80 rem
90 rem how to run it: press cmd+r. c64wizard
100 rem turns this file into a program with
110 rem petcat and runs it in vice.
120 rem
130 rem every line starts with a line number.
140 rem basic runs the lines in number order.
150 rem rem means remark: basic skips the rest
160 rem of the line. these rem lines are the
170 rem lesson. they cost memory and a little
180 rem time, so real programs keep them short.
190 rem
200 rem ------------------------------------------
210 rem step 1: clear the screen
220 rem ------------------------------------------
230 rem inside quotes, press shift+clr/home.
240 rem it shows as a reversed heart, and
250 rem printing it clears the screen. in this
260 rem file it is written as clr in braces.
270 print "{clr}"
280 rem
290 rem ------------------------------------------
300 rem step 2: border and background colors
310 rem ------------------------------------------
320 rem poke writes a number into memory.
330 rem 53280 is the border color register and
340 rem 53281 the background. 0 is black.
350 rem lesson 12 explains poke properly.
360 rem commodorenavigator.com/memory-map.html
370 rem   #/addr/d020 and #/addr/d021
380 poke 53280,0:poke 53281,0
390 rem a colon : puts two commands on one line
400 rem
410 rem ------------------------------------------
420 rem step 3: print in color
430 rem ------------------------------------------
440 rem ctrl+2 is white, ctrl+8 yellow, etc.
450 rem a color code changes the color of
460 rem everything printed after it.
470 print "{wht}hello, commodore 64!"
480 print
490 print "{yel}yellow {cyn}cyan {lgrn}light green"
500 print "{red}red {pur}purple {orng}orange"
510 print
520 rem
530 rem ------------------------------------------
540 rem step 4: ; and , between items
550 rem ------------------------------------------
560 rem ; prints the next item right after.
570 rem , jumps to the next 10-column zone.
580 rem a ; at the very end keeps the cursor on
590 rem the same line for the next print.
600 print "{lblu}one";"two";"three"
610 print "one","two","three"
620 print "numbers:";1;2;3
630 print "no new line here...";
640 print " ...it continues!"
650 print
660 rem
670 rem ------------------------------------------
680 rem step 5: reverse text and positions
690 rem ------------------------------------------
700 rem ctrl+9 turns reverse on, ctrl+0 off.
710 rem the cursor keys inside quotes move
720 rem the cursor when printed.
730 print "{grn}{rvon} reversed {rvof} normal"
740 print "{down}{down}{rght}{rght}{rght}{rght}{wht}moved!"
750 print
760 rem ------------------------------------------
770 rem try this
780 rem 1. print your name in your favourite
790 rem    color in the middle of the screen.
800 rem 2. change the border to 6 (blue).
810 rem 3. what does print "a"+"b" show?
815 rem 4. print chr$(147) also clears.
820 rem next: lesson 2, variables.
830 rem ------------------------------------------
840 end
