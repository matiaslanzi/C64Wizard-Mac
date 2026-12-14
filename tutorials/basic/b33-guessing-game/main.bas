10 rem ==========================================
20 rem basic tutorial . part 8 . lesson 33
30 rem project: a number guessing game
40 rem ==========================================
50 rem what you will see: the c64 thinks of a
60 rem number from 1 to 100. you guess; it
70 rem says higher or lower. it keeps the best
80 rem score (fewest guesses) while you play
90 rem again and again.
100 rem
110 rem this lesson puts parts 1 to 3 together
120 rem into a whole program. read it from the
130 rem top: each block says what it does.
140 rem a program plan in rem lines, before any
150 rem code, is a good habit:
160 rem   set up . pick a number . ask . check
170 rem   . win . play again?
180 rem ------------------------------------------
190 rem set up (once)
200 rem ------------------------------------------
210 poke 53280,0:poke 53281,0
220 be=0:rem best score, 0 = none yet
230 rem ------------------------------------------
240 rem a new game: pick a number
250 rem ------------------------------------------
260 rem rnd(1) is 0 to almost 1, so this gives
270 rem 1 to 100 (lesson 13). rnd(-ti) mixes in
280 rem the clock so every run is different.
290 x=rnd(-ti)
300 n=int(rnd(1)*100)+1:g=0
310 print "{clr}{yel}i'm thinking of a number"
320 print "from 1 to 100."
330 if be>0 then print "{lblu}best so far:";be;"guesses"
340 print
350 rem ------------------------------------------
360 rem ask, and check the answer is sensible
370 rem ------------------------------------------
380 print "{wht}your guess";:input a$
390 a=val(a$)
400 if a>=1 and a<=100 and a=int(a) then 410
405 print "{red}a whole number, 1 to 100.":goto 380
410 g=g+1
420 rem ------------------------------------------
430 rem higher, lower or right?
440 rem ------------------------------------------
450 if a<n then print "{cyn}higher!":goto 380
460 if a>n then print "{orng}lower!":goto 380
470 rem ------------------------------------------
480 rem a win
490 rem ------------------------------------------
500 print "{grn}yes! it was";n;". you took";g;"guesses."
510 if g<=7 then print "excellent: 7 guesses are always enough."
520 if be=0 or g<be then be=g:print "{yel}that's a new best score!"
530 rem ------------------------------------------
540 rem play again?
550 rem ------------------------------------------
560 print "{wht}{down}again (y/n)?"
570 get k$:if k$="" then 570
580 if k$="y" then 300
590 print "{clr}thanks for playing!"
600 poke 53280,14:poke 53281,6:print "{lblu}";
610 end
620 rem ------------------------------------------
630 rem why are 7 guesses always enough? each
640 rem clever guess (the middle of what's left)
650 rem halves the range: 100, 50, 25, 13, 7,
660 rem 4, 2, 1. that's "binary search", used
670 rem all over computing.
680 rem
690 rem try this
700 rem 1. make the range 1 to 1000. how many
710 rem    guesses are always enough now?
720 rem 2. let the c64 guess your number: you
730 rem    answer h, l or y. use binary search.
740 rem 3. save the best score to disk (lesson
750 rem    29) so it is kept after you switch off.
760 rem next: lesson 34, a sprite arcade game.
770 rem ------------------------------------------
