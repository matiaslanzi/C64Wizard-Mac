10 rem ==========================================
20 rem basic tutorial . part 8 . lesson 34
30 rem project: a sprite arcade game
40 rem ==========================================
50 rem what you will see: "star catcher". you
60 rem fly a basket (sprite 0) left and right
70 rem with joystick port 2 or the a and d
80 rem keys. stars (sprite 1) fall; catch them
90 rem for points. miss three and it's over.
100 rem every 5 stars they fall faster.
110 rem
120 rem it uses: sprites (lesson 18-20), sound
130 rem (lesson 23-26), the keyboard and
140 rem joystick, and the speed tricks of
150 rem lesson 30. sprite registers are at
160 rem 53248 (v), see commodorenavigator.com/
170 rem memory-map.html#/zone/vic
180 rem ------------------------------------------
190 rem set up: the variables used most go first
200 rem (lesson 30)
210 rem ------------------------------------------
220 v=53248:x=160:sx=100:sy=50:sp=2:sc=0:li=3:j=0
230 s=54272:k$=""
240 poke 53280,0:poke 53281,0:print "{clr}"
250 rem the two sprite shapes from data, into
260 rem blocks 13 and 14 (832 and 896: blocks
265 rem are 64 bytes apart, a shape is 63)
270 for i=0 to 62:read d:poke 832+i,d:next
275 for i=0 to 62:read d:poke 896+i,d:next
280 poke 2040,13:poke 2041,14
290 poke v+39,7:poke v+40,1:rem yellow, white
300 poke v+21,3:rem sprites 0 and 1 on
310 poke v+1,220:rem the basket's y never changes
320 rem sid: voice 1 for the "catch" sound
330 for i=s to s+24:poke i,0:next:poke s+24,15
340 poke s+5,9:poke s+6,0
350 gosub 900:rem draw the score line
360 rem ------------------------------------------
370 rem the game loop
380 rem ------------------------------------------
390 rem move the basket: joystick bits 4 (left)
400 rem and 8 (right) are 0 when pushed
410 j=peek(56320):get k$
420 if (j and 4)=0 or k$="a" then x=x-6:if x<24 then x=24
430 if (j and 8)=0 or k$="d" then x=x+6:if x>320 then x=320
440 rem x above 255: the 9th bit goes to v+16
450 poke v,x and 255:poke v+16,(peek(v+16)and 254)or-(x>255)
460 rem the star falls
470 sy=sy+sp
480 poke v+2,sx:poke v+3,sy
490 rem caught? v+30 has bits 0 and 1 set when
500 rem sprites 0 and 1 touch. reading it
510 rem clears it (lesson 20).
520 if (peek(v+30)and 3)=3 then 600
530 if sy>235 then 700
540 goto 410
600 rem ------------------------------------------
610 rem a catch: points, a "ding", a new star
620 rem ------------------------------------------
630 sc=sc+1:if sc-int(sc/5)*5=0 then sp=sp+1
640 poke s+1,60:poke s+4,17:poke s+4,16
650 gosub 800:gosub 900:goto 410
700 rem ------------------------------------------
710 rem a miss: one life less, a low "buzz"
720 rem ------------------------------------------
730 li=li-1:poke s+1,6:poke s+4,33:poke s+4,32
740 gosub 800:gosub 900
750 if li>0 then 410
760 poke v+21,0:print "{clr}{wht}game over!"
770 print "{down}you caught";sc;"stars."
780 poke 53280,14:poke 53281,6:end
800 rem a new star, at a random x, at the top
810 sx=int(rnd(1)*230)+40:sy=50
815 x1=peek(v+30):rem clear old collisions
820 return
900 rem the score line
910 print "{home}{yel}stars:";sc;"  {red}lives:";li;" "
920 return
1000 rem ------------------------------------------
1010 rem sprite data: 63 bytes each (lesson 18)
1020 rem the basket
1030 data 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
1040 data 0,0,0,0,0,0,0,0,128,0,1,255,255,255,255,255,255,127,255,254,63
1050 data 255,252,31,255,248,15,255,240,0,0,0
1060 rem the star
1070 data 0,24,0,0,24,0,0,60,0,0,60,0,0,126,0,255,255,255,127,255,254,31
1080 data 255,248,7,255,224,3,255,192,7,255,224,15,231,240,31,0,248,56,0
1090 data 28,32,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
1160 rem ------------------------------------------
1170 rem try this
1180 rem 1. a second star: sprite 2, its own sx2
1190 rem    and sy2 variables.
1200 rem 2. a high score that stays between games.
1210 rem 3. the slowest part is basic itself.
1220 rem    move the star with a machine code
1230 rem    routine (lesson 31-32).
1240 rem next: lesson 35, a text adventure.
1250 rem ------------------------------------------
