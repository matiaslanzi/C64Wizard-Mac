10 rem ==========================================
20 rem basic tutorial . part 8 . lesson 35
30 rem project: a text adventure
40 rem ==========================================
50 rem what you will see: a tiny adventure in
60 rem five places. type commands like:
70 rem   n  s  e  w  (or go north ...)
80 rem   take lamp  drop lamp  i (what you
90 rem   carry)  l (look)  q (quit)
100 rem find the gold and bring it home.
110 rem
120 rem the whole world is data: the places,
130 rem their exits and the things in them.
140 rem the program only reads commands and
150 rem changes a few numbers. to make your
160 rem own adventure, change the data lines.
170 rem ------------------------------------------
180 rem the world
190 rem ------------------------------------------
200 rem r$(n) describes place n. e(n,0..3) are
210 rem its exits north, south, east, west: the
220 rem place you get to, or 0 for no exit.
230 rem i$(n) names a thing, il(n) is where it
240 rem is: a place, or 0 = you carry it.
250 dim r$(5),e(5,3),i$(2),il(2)
260 for i=1 to 5:read r$(i),e(i,0),e(i,1),e(i,2),e(i,3):next
270 for i=1 to 2:read i$(i),il(i):next
280 p=1:d$="nsew"
290 poke 53280,0:poke 53281,0
300 print "{clr}{yel}the lost gold{wht}"
310 print "your grandfather hid his gold in a cave."
320 print "find it and bring it home!"
330 rem ------------------------------------------
340 rem describe the place you are in
350 rem ------------------------------------------
360 print:print "{cyn}";r$(p)
370 for i=1 to 2:if il(i)=p then print "{grn}you see: ";i$(i)
380 next
390 print "{lgrn}exits:";
400 for i=0 to 3:if e(p,i) then print " ";mid$(d$,i+1,1);
410 next:print
420 if p=1 and il(2)=0 then 1000
430 rem ------------------------------------------
440 rem read a command: verb and noun
450 rem ------------------------------------------
460 rem "take lamp": v$ = "take", n$ = "lamp".
470 rem everything before the first space is
480 rem the verb, everything after it the noun.
490 print "{wht}";:input c$
500 v$=c$:n$=""
510 for i=1 to len(c$)
520 if mid$(c$,i,1)=" " then v$=left$(c$,i-1):n$=mid$(c$,i+1):i=len(c$)
530 next
540 rem ------------------------------------------
550 rem a direction? ("go north" = "n")
560 rem ------------------------------------------
570 if v$="go" then v$=left$(n$,1)
580 dr=-1:for i=0 to 3:if v$=mid$(d$,i+1,1) then dr=i
590 next
600 if dr<0 then 700
610 if e(p,dr)=0 then print "you can't go that way.":goto 490
620 if e(p,dr)=5 and il(1)<>0 then print "it's too dark to go in.":goto 490
630 p=e(p,dr):goto 360
700 rem ------------------------------------------
710 rem other verbs
720 rem ------------------------------------------
730 if v$="l" or v$="look" then 360
740 if v$="q" or v$="quit" then end
750 if v$="i" then 900
760 rem take and drop: which thing is meant?
770 j=0:for i=1 to 2:if i$(i)=n$ then j=i
780 next
790 if v$="take" then 820
800 if v$="drop" then 860
810 print "i don't understand that.":goto 490
820 if j=0 then print "take what?":goto 490
830 if il(j)<>p then print "there's no ";n$;" here.":goto 490
840 il(j)=0:print "you take the ";n$;"."
850 goto 490
860 if j=0 then print "drop what?":goto 490
870 if il(j)<>0 then print "you don't have it.":goto 490
880 il(j)=p:print "dropped.":goto 490
900 print "you carry:";:c=0
910 for i=1 to 2:if il(i)=0 then print " ";i$(i);:c=1
920 next:if c=0 then print " nothing";
930 print:goto 490
1000 print "{yel}{down}you're home with the gold. you win!"
1010 poke 53280,14:poke 53281,6:print "{lblu}":end
1100 rem ------------------------------------------
1110 rem the places: description, n, s, e, w
1120 rem (descriptions with commas need quotes)
1130 rem ------------------------------------------
1140 data "you are in your cottage.",2,0,0,0
1150 data "a forest path. birds sing.",4,1,3,0
1160 data "an old well, dry and deep.",0,0,0,2
1170 data "a cave mouth, black inside.",5,2,0,0
1180 data "the cave hall. something glitters!",0,4,0,0
1190 rem the things: name, place
1200 data lamp,3,gold,5
1210 rem ------------------------------------------
1220 rem try this
1230 rem 1. add a sixth place: a new data line,
1240 rem    change dim r$(5) and e(5,3), and make
1250 rem    an exit lead to it.
1260 rem 2. a rope that's needed to climb down
1270 rem    the well (like the lamp for the cave).
1280 rem 3. count the moves and show them at the
1290 rem    end.
1300 rem this is the last basic lesson: well done!
1310 rem the assembly tutorial goes on from here.
1320 rem ------------------------------------------
