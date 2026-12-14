10 rem ==========================================
20 rem basic tutorial . part 4 . lesson 21
30 rem custom characters
40 rem ==========================================
50 rem what you will see: after a short wait,
60 rem normal text, but the @ sign has become a
70 rem smiley face, the [ a little man and the ]
80 rem a tree. a row of them walks across.
90 rem
100 rem the shapes of the letters live in the
110 rem character rom at 53248 (hex d000). the
120 rem vic-ii can read them from ram instead,
130 rem then we can change them. register 53272
140 rem (hex d018) says where they are:
150 rem commodorenavigator.com/memory-map.html
160 rem #/addr/d018
170 rem ------------------------------------------
180 rem step 1: keep basic away from 12288
190 rem ------------------------------------------
200 rem our characters go at 12288 (hex 3000).
210 rem 52 and 56 hold the top of basic's
220 rem memory. setting them to 48*256 = 12288
230 rem stops variables from growing over our
240 rem characters. clr makes basic notice.
250 poke 52,48:poke 56,48:clr
260 print "{clr}{wht}copying the characters..."
270 rem ------------------------------------------
280 rem step 2: copy 64 characters from rom
290 rem ------------------------------------------
300 rem the character rom is hidden under the
310 rem i/o chips. to read it: stop the
320 rem keyboard interrupt (56334), switch the
330 rem rom in with bit 2 of address 1, copy,
340 rem then switch everything back. 64
350 rem characters x 8 bytes = 512 bytes: the
360 rem letters, digits and signs.
370 poke 56334,peek(56334) and 254
380 poke 1,peek(1) and 251
390 for i=0 to 511:poke 12288+i,peek(53248+i):next i
400 poke 1,peek(1) or 4
410 poke 56334,peek(56334) or 1
420 rem ------------------------------------------
430 rem step 3: new shapes
440 rem ------------------------------------------
450 rem each character is 8 rows of 8 pixels:
460 rem 8 bytes. screen code 0 is @, 27 is [,
470 rem 29 is ]. code c starts at 12288+c*8.
480 for c=0 to 2
490 read s
500 for i=0 to 7:read b:poke 12288+s*8+i,b:next i
510 next c
520 rem smiley at code 0
530 data 0,60,126,219,255,189,195,126,60
540 rem a little man at code 27
550 data 27,24,24,126,24,24,36,66,0
560 rem a tree at code 29
570 data 29,16,56,124,254,56,124,254,16
580 rem ------------------------------------------
590 rem step 4: tell the vic-ii
600 rem ------------------------------------------
610 rem the low 4 bits of 53272 choose the
620 rem character memory, in 2048 byte steps:
630 rem 12 means 6*2048 = 12288.
640 poke 53272,(peek(53272) and 240) or 12
650 print "{clr}{wht}hello @ [ ]"
660 print "{down}{yel}@@@@ {lgrn}]]]] {cyn}[[[["
670 rem ------------------------------------------
680 rem step 5: walk
690 rem ------------------------------------------
700 for x=0 to 38
710 poke 1024+12*40+x,32:poke 1024+12*40+x+1,27
720 poke 55296+12*40+x+1,1
730 for t=1 to 30:next t
740 next x
750 print "{home}{down}{down}{down}{down}{wht}press a key"
760 get k$:if k$="" then 760
770 rem back to the rom characters
780 poke 53272,(peek(53272) and 240) or 4
790 print "{clr}"
800 rem ------------------------------------------
810 rem try this
820 rem 1. draw your own letter on squared paper
830 rem    and poke its 8 bytes.
840 rem 2. turn a into a solid triangle, then
850 rem    type a few a's on the screen.
860 rem 3. why is copying so slow? lesson 45
870 rem    of the assembly tutorial copies 2 kb
880 rem    in a few milliseconds.
890 rem next: lesson 22, a hires bitmap.
900 rem ------------------------------------------
