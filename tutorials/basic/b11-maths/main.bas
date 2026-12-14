10 rem ==========================================
20 rem basic tutorial . part 2 . lesson 11
30 rem maths functions and number formatting
40 rem ==========================================
50 rem what you will see: the built-in maths
60 rem functions at work, a sine wave drawn
70 rem with stars, and prices lined up.
80 rem
90 rem int  abs  sgn  sqr  sin  cos  tan  atn
100 rem exp  log  and the number pi (the pi
110 rem key, shown as a symbol on the c64).
120 rem angles are in radians: 360 degrees is
130 rem 2 times pi.
140 rem
150 print "{clr}{wht}maths functions"
160 print
170 print "{lblu}int(-3.5) =";int(-3.5);"  abs(-7) =";abs(-7)
180 print "sgn(-2) =";sgn(-2);"  sqr(144) =";sqr(144)
190 print "2^10 =";2^10;"  log(10) =";log(10)
200 print "exp(1) =";exp(1)
210 print
220 rem note: int rounds down, so int(-3.5)
230 rem is -4, not -3. to round to the
240 rem nearest whole number: int(x+.5)
250 rem ------------------------------------------
260 rem step 1: a sine wave
270 rem ------------------------------------------
280 rem sin() goes from -1 to 1. times 15
290 rem plus 17 gives a column from 2 to 32.
300 rem tab() moves there before the star.
310 print "{yel}";
320 for a=0 to 6.3 step .7
330 print tab(sin(a)*15+17);"*"
340 next a
350 print
360 rem ------------------------------------------
370 rem step 2: lining up numbers
380 rem ------------------------------------------
390 rem basic prints a space before positive
400 rem numbers (for the minus sign) and none
410 rem for cents. str$ and right$ fix both:
420 rem build a fixed-width string and print
430 rem it, so the points line up.
440 print "{lgrn}prices:"
450 for i=1 to 4
460 read p
470 c=int(p*100+.5)
480 rem c is the price in cents, rounded
490 e$=mid$(str$(int(c/100)),2)
500 s$=right$(str$(100+c-int(c/100)*100),2)
510 l$=right$("      "+e$,6)
520 print l$;".";s$
530 next i
540 data 3.5,12.25,0.99,149
550 rem ------------------------------------------
560 rem try this
570 rem 1. draw a cosine wave next to the sine.
580 rem 2. work out the distance between two
590 rem    points: sqr((x2-x1)^2+(y2-y1)^2).
600 rem 3. turn 90 degrees into radians and
610 rem    print sin of it. is it exactly 1?
620 rem this is the end of part 2. next: part 3,
630 rem talking to the hardware, lesson 12.
640 rem ------------------------------------------
650 end
