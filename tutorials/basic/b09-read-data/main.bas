10 rem ==========================================
20 rem basic tutorial . part 2 . lesson 9
30 rem read and data
40 rem ==========================================
50 rem what you will see: a table of planets
60 rem read from data lines, and a little
70 rem quiz that asks about them.
80 rem
90 rem data lines hold values inside the
100 rem program. read takes the next value
110 rem and puts it in a variable. basic keeps
120 rem a pointer to the next value to read.
130 rem restore moves it back to the start.
140 rem data lines can be anywhere: basic
150 rem skips them when it runs the program.
160 rem
170 print "{clr}{wht}planets"
180 print
190 rem ------------------------------------------
200 rem step 1: read a count, then the records
210 rem ------------------------------------------
220 read n
230 dim p$(n),d(n)
240 for i=1 to n
250 read p$(i),d(i)
260 next i
270 rem ------------------------------------------
280 rem step 2: show them as a table
290 rem ------------------------------------------
300 print "{lblu}planet","moons"
310 for i=1 to n
320 print p$(i),d(i)
330 next i
340 print
350 rem ------------------------------------------
360 rem step 3: a quiz using the same data
370 rem ------------------------------------------
380 x=rnd(-ti)
390 q=int(rnd(1)*n)+1
400 print "{yel}how many moons has ";p$(q);
410 input a
420 if a=d(q) then print "{lgrn}correct!":goto 450
430 print "{red}no, it has";d(q)
440 rem ------------------------------------------
450 print
460 print "{wht}another? (y/n)"
470 get k$:if k$="" then 470
480 if k$="y" then 390
490 rem ------------------------------------------
500 rem step 4: restore and read again
510 rem ------------------------------------------
520 rem restore starts reading from the first
530 rem data value again. here we just read
540 rem the count once more to show it.
550 restore:read m
560 print "{cyn}after restore, the first value is";m
570 end
580 rem ------------------------------------------
590 rem the data: first how many, then name and
600 rem moons for each planet. strings with
610 rem spaces or commas need quotes.
620 data 8
630 data mercury,0,venus,0,earth,1,mars,2
640 data jupiter,95,saturn,146,uranus,28
650 data neptune,16
660 rem ------------------------------------------
670 rem try this
680 rem 1. add a column: distance from the sun.
690 rem 2. remove the last data value and run.
700 rem    what error do you get?
710 rem 3. read music notes from data and poke
720 rem    them into the sid (lesson 26).
730 rem next: lesson 10, random numbers.
740 rem ------------------------------------------
