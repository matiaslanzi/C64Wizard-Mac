10 rem ==========================================
20 rem basic tutorial . part 5 . lesson 25
30 rem playing a tune
40 rem ==========================================
50 rem what you will see and hear: a short
60 rem original tune in two voices: a melody
70 rem and a bass line, with the note names on
80 rem the screen as they play.
90 rem
100 rem a tune is a list of notes and lengths.
110 rem we keep the sid numbers of one octave
120 rem in an array, and work out the other
130 rem octaves by halving or doubling: one
140 rem octave up is twice the frequency.
150 rem ti (lesson 16) keeps the timing steady.
160 rem ------------------------------------------
170 rem step 1: the notes of the top octave
180 rem ------------------------------------------
190 dim f(11),n$(11)
200 for i=0 to 11:read f(i),n$(i):next i
210 data 35641,"c",37760,"c#",40005,"d",42384,"d#"
220 data 44904,"e",47574,"f",50403,"f#",53401,"g"
230 data 56576,"g#",59940,"a",63504,"a#",67280,"b"
240 rem (67280 is too big for 2 bytes: we only
250 rem ever use octave 7 and lower, and halve.)
260 rem ------------------------------------------
270 rem step 2: set up two voices
280 rem ------------------------------------------
290 s=54272
300 for i=0 to 24:poke s+i,0:next i
310 poke s+24,15
320 rem voice 1, melody: pulse, a soft pluck
330 poke s+2,0:poke s+3,6:poke s+5,9:poke s+6,64
340 rem voice 2 (7 registers up), bass: saw
350 poke s+12,8:poke s+13,48
360 print "{clr}{wht}playing...{down}"
370 rem ------------------------------------------
380 rem step 3: the tune
390 rem ------------------------------------------
400 rem each data group: melody note, octave,
410 rem bass note, octave, length in 60ths of
420 rem a second. note -1 = rest, 99 = end.
430 read m,mo,b,bo,l
440 if m=99 then 660
450 if m<0 then 490
460 v=int(f(m)/2^(7-mo))
470 poke s,v and 255:poke s+1,int(v/256)
480 poke s+4,64:poke s+4,65:print n$(m);mo;" ";
490 if b<0 then 530
500 v=int(f(b)/2^(7-bo))
510 poke s+7,v and 255:poke s+8,int(v/256)
520 poke s+11,32:poke s+11,33
530 t=ti+l
540 if ti<t then 540
550 goto 430
560 rem the melody: notes are numbers, 0 = c,
570 rem 2 = d, 4 = e, 5 = f, 7 = g, 9 = a.
580 data 4,4,0,2,15, 7,4,-1,0,15, 9,4,5,2,15
590 data 7,4,-1,0,15, 4,4,7,2,15, 2,4,-1,0,15
600 data 0,4,0,2,30, 2,4,9,2,15, 4,4,-1,0,15
610 data 7,4,5,2,15, 4,4,-1,0,15, 2,4,7,2,15
620 data 0,4,-1,0,15, 2,4,7,2,30, -1,0,-1,0,15
630 data 4,4,0,2,15, 0,4,7,2,15, 2,4,7,2,15
640 data 0,4,0,2,45
650 data 99,0,0,0,0
660 for t=1 to 600:next t
670 poke s+4,64:poke s+11,32
680 for t=1 to 300:next t
690 poke s+24,0
700 print:print "{down}the end"
710 rem ------------------------------------------
720 rem try this
730 rem 1. write your own tune in the data lines.
740 rem 2. add a third voice (registers s+14 to
750 rem    s+20) playing the same notes an octave
760 rem    higher.
770 rem 3. change the 15s to 10s: faster tempo.
780 rem next: lesson 26, sound effects.
790 rem ------------------------------------------
