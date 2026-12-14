10 rem ==========================================
20 rem basic tutorial . part 2 . lesson 8
30 rem string functions
40 rem ==========================================
50 rem what you will see: a word taken apart
60 rem and put back together in different ways,
70 rem and your name written backwards.
80 rem
90 rem left$(a$,n)   the first n characters
100 rem right$(a$,n)  the last n characters
110 rem mid$(a$,p,n)  n characters from p
120 rem len(a$)       how many characters
130 rem asc(a$)       code of the first char
140 rem chr$(n)       the character for code n
150 rem
160 print "{clr}{wht}string functions"
170 print
180 w$="commodore"
190 print "{lblu}w$ = ";w$
200 print "left$(w$,4)  = ";left$(w$,4)
210 print "right$(w$,4) = ";right$(w$,4)
220 print "mid$(w$,3,3) = ";mid$(w$,3,3)
230 print "len(w$)      =";len(w$)
240 print "asc(w$)      =";asc(w$)
250 print "chr$(65)     = ";chr$(65)
260 print
270 rem ------------------------------------------
280 rem step 1: one character at a time
290 rem ------------------------------------------
300 rem mid$(w$,i,1) is character number i.
310 rem the loop prints them with a space.
320 print "{yel}";
330 for i=1 to len(w$)
340 print mid$(w$,i,1);" ";
350 next i
360 print:print
370 rem ------------------------------------------
380 rem step 2: build a new string backwards
390 rem ------------------------------------------
400 input "{lgrn}your name";n$
410 r$=""
420 for i=len(n$) to 1 step -1
430 r$=r$+mid$(n$,i,1)
440 next i
450 print "backwards: ";r$
460 print
470 rem ------------------------------------------
480 rem step 3: count a letter
490 rem ------------------------------------------
500 c=0
510 for i=1 to len(n$)
520 if mid$(n$,i,1)="a" then c=c+1
530 next i
540 print "{cyn}your name has";c;"letter a's"
550 print
560 rem ------------------------------------------
570 rem step 4: codes and characters
580 rem ------------------------------------------
590 rem chr$(asc(x$)+1) is the next letter.
600 rem this is a tiny caesar code: every
610 rem letter moves one place on.
620 s$=""
630 for i=1 to len(n$)
640 s$=s$+chr$(asc(mid$(n$,i,1))+1)
650 next i
660 print "{wht}secret: ";s$
670 rem ------------------------------------------
680 rem try this
690 rem 1. print w$ as a triangle: c, co, com,
700 rem    comm ... using left$.
710 rem 2. decode the secret again (minus 1).
720 rem 3. check if a word reads the same
730 rem    backwards (a palindrome, like radar).
740 rem next: lesson 9, read and data.
750 rem ------------------------------------------
760 end
