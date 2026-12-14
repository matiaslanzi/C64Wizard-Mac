10 rem ==========================================
20 rem rel demo . relative files from basic
30 rem ==========================================
40 rem part 1 writes 20 records of 32 bytes to
50 rem the rel file "scores", jumping about with
60 rem the p (position) command on channel 15,
70 rem then reads them back and checks them.
80 rem part 2 reads "planets", a rel file made
90 rem in c64 wizard's media manager (record
100 rem length 20, one planet name per record).
110 rem at the end it stores the result at
120 rem 49153 (1 = scores ok, 2 = planets ok,
130 rem 4 = no planets file) and 1 at 49152, so
140 rem a test can watch for it.
150 rem
160 print "{clr}{wht}rel demo"
170 ok=0
180 open 15,8,15
190 print#15,"s0:scores"
200 gosub 900
210 rem ------------------------------------------
220 rem part 1: write "scores" (record length 32)
230 rem ------------------------------------------
240 open 2,8,2,"scores,l,"+chr$(32)
250 gosub 900
260 print "writing 20 records"
270 for r=20 to 1 step -1
280 gosub 800
290 p$="p"+chr$(96+2)+chr$(r)+chr$(0)+chr$(1)
300 print#15,p$
310 gosub 900
320 print#2,d$
330 gosub 900
340 next
350 close 2
360 print "reading them back"
370 open 2,8,2,"scores"
380 g=1
390 for r=1 to 20
400 gosub 800
410 print#15,"p"+chr$(96+2)+chr$(r)+chr$(0)+chr$(1)
420 input#2,a$
430 if a$<>d$ then g=0:print "record";r;"is ";a$
440 next
450 close 2
460 if g then ok=ok or 1:print "{grn}scores: all 20 records ok{wht}"
470 rem ------------------------------------------
480 rem part 2: read "planets" (record length 20)
490 rem ------------------------------------------
500 open 3,8,3,"planets"
510 input#15,e,e$,t,s
520 if e=62 then ok=ok or 4:print "no planets file on this disk":goto 650
530 g=1
540 restore
550 for r=1 to 8
560 read n$
570 print#15,"p"+chr$(96+3)+chr$(r)+chr$(0)+chr$(1)
580 input#3,a$
590 print r;a$
600 if a$<>n$ then g=0:print "{red}expected ";n$;"{wht}"
610 next
620 if g then ok=ok or 2:print "{grn}planets: all 8 records ok{wht}"
650 close 3
660 close 15
670 poke 49153,ok:poke 49152,1
680 end
700 data mercury,venus,earth,mars
710 data jupiter,saturn,uranus,neptune
790 rem ------------------------------------------
800 rem the text of record r
810 d$="rec"+mid$(str$(r),2)+"="+mid$(str$(r*r),2)
820 return
890 rem ------------------------------------------
900 rem disk status: anything but 00 ok and
910 rem 50 record not present is an error
920 input#15,e,e$,t,s
930 if e<20 or e=50 then return
940 print "{red}disk error";e;e$;t;s;"{wht}"
950 return
