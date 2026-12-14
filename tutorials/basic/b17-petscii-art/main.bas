10 rem ==========================================
20 rem basic tutorial . part 4 . lesson 17
30 rem petscii art
40 rem ==========================================
50 rem what you will see: a little night scene
60 rem drawn only with characters: a moon,
70 rem stars, a house with a lit window, hills
80 rem and a row of hearts.
90 rem
100 rem the c64 keyboard has graphics symbols
110 rem printed on the front of the keys. with
120 rem shift you get the right-hand symbol,
130 rem with the commodore key the left one.
140 rem together with reverse mode (ctrl-9 on,
150 rem ctrl-0 off) and the 16 colors, they
160 rem make petscii art.
170 rem
180 rem in this listing, a shifted letter shows
190 rem as a graphics symbol on the c64, or as a
200 rem capital letter in the editor. the
210 rem color and reverse codes are named in
220 rem braces in the editor: petcat turns them
230 rem into the real control characters.
240 rem ------------------------------------------
250 rem step 1: black sky
260 rem ------------------------------------------
270 poke 53280,0:poke 53281,0
280 print "{clr}";
290 rem ------------------------------------------
300 rem step 2: stars (dots, and shifted z is
310 rem a diamond) and a moon made
320 rem of reversed spaces
330 rem ------------------------------------------
340 print "{wht}   .        Z         .    {yel}{rvon}  {rvof}"
350 print "{wht}       .          .       {yel}{rvon}    {rvof}"
360 print "{lgrn}  Z        .      Z       {yel}{rvon}    {rvof}"
370 print "{wht}      .                    {yel}{rvon}  {rvof}"
380 print
390 rem ------------------------------------------
400 rem step 3: a house. a reversed space is a
410 rem solid block. shifted n and m are the
420 rem two diagonals of the roof.
430 rem ------------------------------------------
440 print "{red}          NM"
450 print "{red}         N  M"
460 print "{red}        N    M"
470 print "{red}       N      M"
480 print "{orng}       {rvon} {rvof}      {rvon} {rvof}"
490 print "{orng}       {rvon} {rvof} {yel}{rvon}  {rvof}{orng}   {rvon} {rvof}"
500 print "{orng}       {rvon} {rvof} {yel}{rvon}  {rvof}{orng}   {rvon} {rvof}"
510 print "{orng}       {rvon} {rvof}    {brn}{rvon} {rvof}{orng} {rvon} {rvof}"
520 print "{orng}       {rvon}        {rvof}"
530 rem ------------------------------------------
540 rem step 4: hills. reversed spaces again,
550 rem in two greens.
560 rem ------------------------------------------
570 print "{grn}{rvon}                                        ";
580 print "{lgrn}{rvon}                                        ";
590 print "{grn}{rvon}                                        {rvof}"
600 rem ------------------------------------------
610 rem step 5: hearts (shifted s) in a loop.
620 rem chr$ gives any character by its code:
630 rem 115 is a heart, 28 makes text red,
640 rem 158 yellow.
650 rem ------------------------------------------
660 for i=1 to 19
670 print chr$(28);chr$(115);chr$(158);chr$(115);
680 next i
690 print
700 rem ------------------------------------------
710 rem try this
720 rem 1. add a tree with shifted b (a line)
730 rem    and a reversed space for leaves.
740 rem 2. print every code from 161 to 191 with
750 rem    chr$ and find the graphics you like.
760 rem 3. the screen editor is a drawing tool:
770 rem    draw with the cursor keys, then put
780 rem    the lines in print statements.
790 rem next: lesson 18, your first sprite.
800 rem ------------------------------------------
810 get k$:if k$="" then 810
820 poke 53280,14:poke 53281,6:print "{lblu}{clr}"
