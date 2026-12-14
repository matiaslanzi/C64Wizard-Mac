10 rem ==========================================
20 rem basic tutorial . part 3 . lesson 16
30 rem timing with ti and ti$
40 rem ==========================================
50 rem what you will see: a clock, a reaction
60 rem test that measures how fast you press
70 rem a key, and a steady countdown.
80 rem
90 rem ti counts up 60 times a second from
100 rem switching on (jiffies). ti$ is the
110 rem same clock as text: hhmmss. you can
120 rem set ti$ (ti$="120000") but not ti.
130 rem the clock lives at addresses 160-162
140 rem (#/addr/a0 in commodore navigator).
150 rem
160 print "{clr}{wht}timing with ti"
170 print
180 rem ------------------------------------------
190 rem step 1: show the clock
200 rem ------------------------------------------
210 ti$="000000"
220 print "{lblu}clock started. press a key."
230 print "{down}";
240 print "{up}";mid$(ti$,1,2);":";mid$(ti$,3,2);":";right$(ti$,2);" ti=";ti
250 get k$:if k$="" then 240
260 print
270 rem ------------------------------------------
280 rem step 2: a reaction test
290 rem ------------------------------------------
300 rem wait a random time, then flash the
310 rem border. the time between the flash and
320 rem your key press is your reaction time.
330 print "{yel}press a key when the border flashes"
340 x=rnd(-ti)
350 w=ti+60+int(rnd(1)*180)
360 if ti<w then 360
370 rem empty the keyboard buffer: no cheating
380 get k$:if k$<>"" then 380
390 poke 53280,1:t=ti
400 get k$:if k$="" then 400
410 r=ti-t:poke 53280,14
420 print "you took";r;"jiffies =";int(r/60*1000);"ms"
430 print
440 rem ------------------------------------------
450 rem step 3: a countdown that keeps time
460 rem ------------------------------------------
470 rem waiting for ti, not using a for loop,
480 rem gives exactly one second per step on
490 rem any c64, however long the rest takes.
500 print "{lgrn}countdown:"
510 for n=5 to 1 step -1
520 print n;
530 t=ti+60
540 if ti<t then 540
550 next n
560 print "{wht} go!"
570 rem ------------------------------------------
580 rem try this
590 rem 1. play the reaction test five times and
600 rem    print the average.
610 rem 2. set ti$ to the real time and make an
620 rem    alarm clock.
630 rem 3. time a for loop of 1000 rounds with
640 rem    ti. then do the same with a rem line
650 rem    inside the loop. slower?
660 rem this is the end of part 3. next: part 4,
670 rem graphics, lesson 17: petscii art.
680 rem ------------------------------------------
690 end
