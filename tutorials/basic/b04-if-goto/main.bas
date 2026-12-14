10 rem ==========================================
20 rem basic tutorial . part 1 . lesson 4
30 rem if, goto and making decisions
40 rem ==========================================
50 rem what you will see: a guessing game. the
60 rem c64 picks a number from 1 to 100 and
70 rem tells you higher or lower.
80 rem
90 rem goto 200  jumps to line 200.
100 rem if test then ...  does the rest of the
110 rem line only when the test is true.
120 rem tests: =  <>  <  >  <=  >=
130 rem and combine: and, or, not.
140 rem
150 print "{clr}{wht}guess my number (1-100)"
160 print
170 rem ------------------------------------------
180 rem step 1: pick a secret number
190 rem ------------------------------------------
200 rem rnd(1) gives a random number from 0 to
210 rem just under 1. times 100, int(), plus 1
220 rem makes it 1 to 100. (lesson 10)
223 rem rnd(-ti) first "seeds" it from the
225 rem clock, or every game would pick the
227 rem same numbers after switching on.
229 x=rnd(-ti)
230 s=int(rnd(1)*100)+1
240 t=0
250 rem t counts the tries
260 rem ------------------------------------------
270 rem step 2: ask, and compare
280 rem ------------------------------------------
290 input "{lblu}your guess";g
300 t=t+1
310 if g<1 or g>100 then print "{red}1 to 100, please!":goto 290
320 if g<s then print "{yel}higher!":goto 290
330 if g>s then print "{yel}lower!":goto 290
340 rem ------------------------------------------
350 rem step 3: we only get here when g=s
360 rem ------------------------------------------
370 rem every wrong guess jumped back to 290,
380 rem so reaching line 390 means: correct.
390 print "{lgrn}yes! it was";s
400 print "you needed";t;"tries."
410 if t<=7 then print "{wht}excellent!"
420 if t>7 and t<=10 then print "{wht}not bad."
430 if t>10 then print "{wht}keep practising."
440 print
450 rem ------------------------------------------
460 rem step 4: play again?
470 rem ------------------------------------------
480 print "{lblu}again? (y/n)"
490 get k$:if k$<>"y" and k$<>"n" then 490
500 if k$="y" then 150
510 print "{yel}thanks for playing!"
520 rem ------------------------------------------
530 rem try this
540 rem 1. make the range 1 to 1000. how many
550 rem    tries does a smart player need?
560 rem 2. after 10 wrong guesses, reveal the
570 rem    number and stop.
580 rem 3. change the border color to red for
590 rem    lower and green for higher (poke
600 rem    53280,2 and poke 53280,5).
610 rem next: lesson 5, for loops.
620 rem ------------------------------------------
630 end
