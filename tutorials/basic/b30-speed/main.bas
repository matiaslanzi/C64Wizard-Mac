1 goto 10:rem jump over the fast subroutine
5 return:rem used by test 4
10 rem ==========================================
20 rem basic tutorial . part 7 . lesson 30
30 rem making basic faster
40 rem ==========================================
50 rem what you will see: six small speed tests.
60 rem each does the same job two ways and
70 rem prints how long each took, in 60ths of
80 rem a second (ti, lesson 16). smaller is
90 rem faster.
100 rem
110 rem basic is interpreted: every time a line
120 rem runs, the interpreter reads its text
130 rem again, looks up each variable, and
140 rem turns every number from text into its
150 rem own format. most speed tricks just give
160 rem it less of that work to do.
170 rem
180 rem the variables a test uses are made
190 rem first, here: basic finds variables in
200 rem the order they were created, so the
210 rem first ones are found fastest.
220 i=0:x=0:y=0:t=0:c=1:n=500
230 print "{clr}{wht}speed tests (n =";n;")"
240 print
250 rem ------------------------------------------
260 rem test 1: a number in the text, or in a
270 rem variable? "1" must be converted every
280 rem time, c is ready to use.
290 rem ------------------------------------------
300 t=ti:for i=1 to n:x=x+1:next:a=ti-t
310 t=ti:for i=1 to n:x=x+c:next:b=ti-t
320 print "1 constant";a;"  variable";b
330 rem ------------------------------------------
340 rem test 2: integer variables (x%) are
350 rem slower in c64 basic! basic converts them
360 rem to floating point for every sum.
370 rem ------------------------------------------
380 x%=0
390 t=ti:for i=1 to n:x=x+c:next:a=ti-t
400 t=ti:for i=1 to n:x%=x%+c:next:b=ti-t
410 print "2 x       ";a;"  x%      ";b
420 rem ------------------------------------------
430 rem test 3: leave the variable off next.
440 rem "next" is faster than "next i": basic
450 rem doesn't have to check the name.
460 rem ------------------------------------------
470 t=ti:for i=1 to n:next i:a=ti-t
480 t=ti:for i=1 to n:next:b=ti-t
490 print "3 next i  ";a;"  next    ";b
500 rem ------------------------------------------
510 rem test 4: goto to a low line number. goto
520 rem searches from the start of the program
530 rem for lines before the current one.
540 rem subroutines used often belong at the
550 rem start of a program.
560 rem ------------------------------------------
570 t=ti:for i=1 to n:gosub 9000:next:a=ti-t
580 t=ti:for i=1 to n:gosub 5:next:b=ti-t
590 print "4 gosub hi";a;"  gosub lo";b
600 rem ------------------------------------------
610 rem test 5: spaces and remarks cost time,
620 rem because the interpreter reads past them
630 rem every time.
640 rem ------------------------------------------
650 t=ti:for i=1 to n:x = x + c  :  rem slow
660 next:a=ti-t
670 t=ti:for i=1 to n:x=x+c:next:b=ti-t
680 print "5 spaces  ";a;"  none    ";b
690 rem ------------------------------------------
700 rem test 6: work out once, use often.
710 rem ------------------------------------------
720 t=ti:for i=1 to n:y=sin(.5)*2:next:a=ti-t
730 s=sin(.5)*2
740 t=ti:for i=1 to n:y=s:next:b=ti-t
750 print "6 sin     ";a;"  stored  ";b
760 print "{down}times are 60ths of a second."
770 end
9000 return
9010 rem ------------------------------------------
9020 rem try this
9030 rem 1. make n bigger: the differences grow.
9040 rem 2. test 1 with "." instead of "0": a
9050 rem    lone dot is a fast way to write zero.
9060 rem 3. lesson 31 shows the real speed-up:
9070 rem    machine code called from basic.
9080 rem next: lesson 31, sys and usr.
9090 rem ------------------------------------------
