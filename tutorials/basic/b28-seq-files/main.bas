10 rem ==========================================
20 rem basic tutorial . part 6 . lesson 28
30 rem sequential files: a high score table
40 rem ==========================================
50 rem what you will see: five names and scores
60 rem written to a file on disk, then read
70 rem back, sorted and printed as a table.
80 rem
90 rem a sequential (seq) file is read and
100 rem written from start to end, like a tape.
110 rem print# writes, input# reads, just like
120 rem print and input on the screen.
125 rem you need a disk in drive 8. in vice:
126 rem file, attach disk image (or create one).
130 rem ------------------------------------------
140 rem step 1: write the file
150 rem ------------------------------------------
160 rem open 2,8,2,"name,s,w":
170 rem   2      our file number
180 rem   8      the drive
190 rem   2      the drive's channel (2-14)
200 rem   s,w    seq file, write
210 rem "@0:" in front replaces an old file of
220 rem the same name.
230 print "{clr}{wht}writing scores..."
240 open 15,8,15
250 open 2,8,2,"@0:scores,s,w"
260 gosub 700
270 for i=1 to 5
280 read n$,s
290 print#2,n$
300 print#2,s
310 next i
320 close 2
330 data "ada",4200,"bob",9100,"cat",1500
340 data "dan",7700,"eve",12000
345 rem ------------------------------------------
355 rem step 2: read it back
360 rem ------------------------------------------
370 print "reading scores..."
380 dim n$(5),s(5)
390 open 2,8,2,"scores,s,r"
400 gosub 700
410 c=0
420 c=c+1:input#2,n$(c),s(c)
430 if st=0 and c<5 then 420
440 close 2:close 15
450 rem ------------------------------------------
460 rem step 3: sort (biggest first) and show
470 rem ------------------------------------------
480 for i=1 to c-1:for j=i+1 to c
490 if s(j)>s(i) then t=s(i):s(i)=s(j):s(j)=t:t$=n$(i):n$(i)=n$(j):n$(j)=t$
500 next j,i
510 print "{down}{yel}  high scores"
520 for i=1 to c
530 print "  ";i;tab(8);n$(i);tab(16);s(i)
540 next i
550 end
700 rem ------------------------------------------
710 rem check the drive's status after opening.
720 rem anything but 0 is an error.
730 rem ------------------------------------------
740 input#15,e,e$,t,s
750 if e then print "{red}disk error";e;e$:close 2:close 15:end
760 return
770 rem ------------------------------------------
780 rem try this
790 rem 1. ask for a new name and score with
800 rem    input, add it, write the file again.
810 rem 2. append instead of rewriting: open
820 rem    with ",s,a".
830 rem 3. what does st become after the last
840 rem    input#? print it.
850 rem next: lesson 29, saving and loading data.
860 rem ------------------------------------------
