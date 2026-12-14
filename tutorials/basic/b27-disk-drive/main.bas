10 rem ==========================================
20 rem basic tutorial . part 6 . lesson 27
30 rem talking to the disk drive
40 rem ==========================================
50 rem what you will see: the drive's status
60 rem message, then the disk's directory, read
70 rem and printed by this program.
80 rem
90 rem the 1541 drive is a computer of its own,
100 rem with its own 6502 and its own dos. the
110 rem c64 talks to it over the serial bus,
120 rem device 8, through numbered channels:
130 rem   0      loading (and reading "$")
140 rem   1      saving
150 rem   2-14   files you open yourself
160 rem   15     commands and the status message
170 rem the kernal routines that do the talking
180 rem are in commodore navigator:
190 rem commodorenavigator.com/memory-map.html
200 rem #/zone/kernal
205 rem you need a disk in drive 8. in vice:
206 rem file, attach disk image (or create one).
210 rem ------------------------------------------
220 rem step 1: the status message
230 rem ------------------------------------------
240 rem open file 15 on device 8, channel 15.
250 rem input# reads the drive's answer: a code,
260 rem a message, a track and a sector.
270 rem "00, ok,00,00" means all is well. "73"
280 rem after power-on is the dos version.
290 print "{clr}{wht}drive status:"
300 open 15,8,15
310 input#15,e,e$,t,s
320 print e;e$;t;s
330 rem ------------------------------------------
340 rem step 2: the directory, in a program
350 rem ------------------------------------------
360 rem load"$",8 then list shows it, but
370 rem replaces your program. here we read it
380 rem byte by byte instead. the directory
390 rem comes as a basic program: 2 bytes link,
400 rem 2 bytes line number (the file size in
410 rem blocks), the text, then a 0.
420 print "{down}directory:"
430 open 1,8,0,"$"
440 get#1,a$,a$:rem skip the load address
450 get#1,a$,a$:rem link to the next line
460 if st then 560
470 get#1,a$,b$:rem the "line number"
480 n=asc(a$+chr$(0))+256*asc(b$+chr$(0))
490 print n;
500 get#1,a$
510 if st then 560
520 if a$="" then print:goto 450
530 print a$;
540 goto 500
550 rem st is the status: 64 = end of file
560 close 1
570 close 15
580 rem ------------------------------------------
590 rem about asc(a$+chr$(0)): get# gives an
600 rem empty string for a 0 byte. asc of an
610 rem empty string is an error, so we add a
620 rem 0 byte to be safe.
630 rem ------------------------------------------
640 rem try this
650 rem 1. ask for a file that doesn't exist:
660 rem    open 2,8,2,"nofile" then read the
670 rem    status. you get 62, file not found.
680 rem 2. send a command on channel 15:
690 rem    print#15,"i" re-reads the disk.
700 rem 3. print only files bigger than 10
710 rem    blocks.
720 rem next: lesson 28, sequential files.
730 rem ------------------------------------------
