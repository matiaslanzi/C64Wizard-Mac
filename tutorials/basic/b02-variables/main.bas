10 rem ==========================================
20 rem basic tutorial . part 1 . lesson 2
30 rem variables, numbers and strings
40 rem ==========================================
50 rem what you will see: sums worked out by
60 rem the c64, and text glued together.
70 rem
80 rem a variable is a name for a value that
90 rem can change. basic has three kinds:
100 rem   a    a number with decimals (float)
110 rem   a%   a whole number, -32768 to 32767
120 rem   a$   a string: text, up to 255 chars
130 rem
140 rem names can be long, but basic only looks
150 rem at the first two letters: score and sc
160 rem are the same variable! names must not
170 rem contain keywords (to, if, on, or ...).
180 rem
190 print "{clr}{wht}variables"
200 print
210 rem ------------------------------------------
220 rem step 1: numbers and arithmetic
230 rem ------------------------------------------
240 rem + - * / work as usual. the up arrow key
250 rem is "to the power of". brackets first.
260 a=7:b=3
270 print "{lblu}a=";a;" b=";b
280 print "a+b=";a+b;" a-b=";a-b
290 print "a*b=";a*b;" a/b=";a/b
300 print "a to the power b=";a^b
310 print "2+3*4=";2+3*4;" (2+3)*4=";(2+3)*4
320 print
330 rem ------------------------------------------
340 rem step 2: whole numbers with %
350 rem ------------------------------------------
360 rem storing in a % variable drops the part
370 rem after the point. int() does the same
380 rem for normal numbers.
390 c%=a/b
400 print "{yel}7/3 as a whole number:";c%
410 print "int(7.9)=";int(7.9)
420 print
430 rem ------------------------------------------
440 rem step 3: strings with $
450 rem ------------------------------------------
460 rem + glues strings together. len() counts
470 rem the characters. str$() turns a number
480 rem into a string, val() goes back.
490 n$="commodore":m$="64"
500 t$=n$+" "+m$
510 print "{lgrn}";t$;" has";len(t$);"characters"
520 print "val(m$)+1=";val(m$)+1
530 print "str$(99)=";str$(99)
540 print
550 rem ------------------------------------------
560 rem step 4: changing a variable
570 rem ------------------------------------------
580 rem x=x+1 means: take x, add 1, store it
590 rem back in x. it is not an equation!
600 x=10
610 x=x+1
620 print "{cyn}x is now";x
630 print
640 rem ------------------------------------------
650 rem step 5: variables you never set are 0
660 rem ------------------------------------------
670 print "{wht}q is";q;"and q$ is empty: [";q$;"]"
680 print
690 rem ------------------------------------------
700 rem try this
710 rem 1. work out how many seconds there are
720 rem    in a day and print it.
730 rem 2. set score=5, then sc=9, then print
740 rem    score. surprised? (two letters!)
750 rem 3. type print fre(0) in vice to see how
760 rem    much memory is left for variables.
770 rem next: lesson 3, input and get.
780 rem ------------------------------------------
790 end
