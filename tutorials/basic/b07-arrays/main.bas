10 rem ==========================================
20 rem basic tutorial . part 2 . lesson 7
30 rem arrays and dim
40 rem ==========================================
50 rem what you will see: five scores typed in
60 rem by you, then their total, average and
70 rem the best one, and a 3 x 3 grid.
80 rem
90 rem an array is one name for many values.
100 rem s(0), s(1), s(2) ... are separate
110 rem boxes. the number in brackets is the
120 rem index. it can be a variable: s(i).
130 rem
140 rem dim s(4) makes boxes 0 to 4: five of
150 rem them. without dim you get 0 to 10.
160 rem arrays work for all kinds: s(), s%(),
170 rem and s$() for strings.
180 rem
190 print "{clr}{wht}arrays"
200 print
210 dim s(4),n$(4)
220 rem ------------------------------------------
230 rem step 1: fill the arrays in a loop
240 rem ------------------------------------------
250 for i=0 to 4
260 print "{lblu}player";i+1;
270 input "name";n$(i)
280 input "  score";s(i)
290 next i
300 print
310 rem ------------------------------------------
320 rem step 2: walk through the array
330 rem ------------------------------------------
340 rem t adds up the total. b remembers the
350 rem index of the best score so far.
360 t=0:b=0
370 for i=0 to 4
380 t=t+s(i)
390 if s(i)>s(b) then b=i
400 next i
410 print "{yel}total:";t
420 print "average:";t/5
430 print "best: ";n$(b);" with";s(b)
440 print
450 rem ------------------------------------------
460 rem step 3: two dimensions
470 rem ------------------------------------------
480 rem g(r,c) has rows and columns, like a
490 rem board game or a map. dim g(2,2) gives
500 rem 3 rows of 3.
510 dim g(2,2)
520 for r=0 to 2:for c=0 to 2
530 g(r,c)=r*3+c+1
540 next c,r
550 rem next c,r closes both loops at once
560 print "{lgrn}grid:"
570 for r=0 to 2
580 for c=0 to 2:print g(r,c);:next c
590 print
600 next r
610 rem ------------------------------------------
620 rem try this
630 rem 1. find the lowest score as well.
640 rem 2. print the names in reverse order.
650 rem 3. add a second dim s(4) after line
660 rem    210. what error do you get? (an
670 rem    array can only be dimensioned once)
680 rem next: lesson 8, string functions.
690 rem ------------------------------------------
700 end
