10 rem ==========================================
20 rem basic tutorial . part 2 . lesson 10
30 rem random numbers with rnd
40 rem ==========================================
50 rem what you will see: dice rolls, a count
60 rem of how often each number came up, and
70 rem random stars on the screen.
80 rem
90 rem rnd(1) gives a number from 0 to just
100 rem under 1, different each time.
110 rem int(rnd(1)*6)+1 gives 1 to 6:
120 rem   rnd(1)*6 is 0 to 5.999...
130 rem   int() cuts it to 0, 1, 2, 3, 4 or 5
140 rem   +1 makes it 1 to 6.
150 rem in general: int(rnd(1)*n)+first
160 rem
170 rem rnd(negative) starts a new sequence.
180 rem rnd(-ti) uses the clock, so each run is
190 rem different. without it, a freshly
200 rem started c64 always gives the same
210 rem "random" numbers.
220 rem
230 print "{clr}{wht}random numbers"
240 print
250 x=rnd(-ti)
260 rem ------------------------------------------
270 rem step 1: ten dice rolls
280 rem ------------------------------------------
290 print "{lblu}ten dice:";
300 for i=1 to 10
310 print int(rnd(1)*6)+1;
320 next i
330 print:print
340 rem ------------------------------------------
350 rem step 2: roll 600 times and count
360 rem ------------------------------------------
370 rem c(1) to c(6) count each result. with
380 rem fair dice each should be near 100.
390 print "{yel}rolling 600 times..."
400 dim c(6)
410 for i=1 to 600
420 d=int(rnd(1)*6)+1
430 c(d)=c(d)+1
440 next i
450 for d=1 to 6
460 print d;":";c(d)
470 next d
480 print
490 rem ------------------------------------------
500 rem step 3: random stars with poke
510 rem ------------------------------------------
520 rem 1024 is the start of screen memory
530 rem and 55296 color memory (lesson 12).
540 rem cells 600 to 999 are the lower part.
550 print "{wht}press a key for stars"
560 get k$:if k$="" then 560
570 for i=1 to 100
580 p=600+int(rnd(1)*400)
590 poke 1024+p,42
600 poke 55296+p,int(rnd(1)*15)+1
610 next i
620 rem ------------------------------------------
630 rem try this
640 rem 1. roll two dice and add them 1000
650 rem    times. which total comes up most?
660 rem 2. take out line 250 and restart vice
670 rem    twice. compare the ten dice.
680 rem 3. pick a random letter: chr$(65+...).
690 rem next: lesson 11, maths functions.
700 rem ------------------------------------------
710 end
