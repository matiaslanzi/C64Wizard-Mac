10 rem ==========================================
20 rem basic tutorial . part 1 . lesson 6
30 rem gosub and structuring a program
40 rem ==========================================
50 rem what you will see: a little menu. each
60 rem choice runs a subroutine and comes back.
70 rem
80 rem gosub 1000 jumps to line 1000 and
90 rem remembers where it came from. return
100 rem goes back to the command after gosub.
110 rem this is how big programs stay tidy:
120 rem one job per subroutine.
130 rem
140 rem ------------------------------------------
150 rem main program: the menu
160 rem ------------------------------------------
170 gosub 1000
180 rem draw the menu (subroutine at 1000)
190 get k$:if k$="" then 190
200 rem on k gosub jumps to the 1st, 2nd or
210 rem 3rd line number for k = 1, 2 or 3.
220 rem any other value just continues.
230 k=val(k$)
240 if k$="q" then 300
250 on k gosub 2000,3000,4000
260 goto 170
270 rem ------------------------------------------
280 rem the end. end stops the program here so
290 rem it does not run into the subroutines.
300 print "{clr}{yel}goodbye!":poke 53280,14:poke 53281,6
310 end
320 rem ------------------------------------------
1000 rem subroutine: draw the menu
1010 print "{clr}{wht}main menu"
1020 print
1030 print "{lblu}1 - change the border color"
1040 print "2 - print a box"
1050 print "3 - count to 20"
1060 print "q - quit"
1070 print
1080 print "{wht}press a key"
1090 return
1100 rem
2000 rem subroutine: next border color
2010 b=(b+1) and 15
2020 poke 53280,b
2030 return
2040 rem
3000 rem subroutine: a box, using another
3010 rem subroutine for each line (nesting)
3020 print "{clr}{yel}"
3030 gosub 3500
3040 for i=1 to 3:print "*        *":next i
3050 gosub 3500
3060 gosub 5000:return
3070 rem
3500 rem subroutine: a line of 10 stars
3510 print "**********"
3520 return
3530 rem
4000 rem subroutine: count to 20
4010 print "{clr}{lgrn}";
4020 for i=1 to 20:print i;:next i
4030 gosub 5000:return
4040 rem
5000 rem subroutine: wait for a key
5010 print:print "{wht}press a key for the menu"
5020 get k$:if k$="" then 5020
5030 return
5040 rem ------------------------------------------
5050 rem try this
5060 rem 1. add a menu item 4 that changes the
5070 rem    background color (poke 53281).
5080 rem 2. take out the end in line 310. what
5090 rem    happens when you quit, and why?
5100 rem    (?return without gosub error)
5110 rem 3. let the box subroutine draw a box of
5120 rem    any width: set w before gosub.
5130 rem this is the end of part 1. next: part 2,
5140 rem working with data, lesson 7: arrays.
5150 rem ------------------------------------------
