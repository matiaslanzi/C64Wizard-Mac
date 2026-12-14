10 rem ==========================================
20 rem basic tutorial . part 5 . lesson 26
30 rem sound effects
40 rem ==========================================
50 rem what you will see and hear: a menu of
60 rem four game sounds. press 1 to 4 to play
70 rem one, q to quit.
80 rem
90 rem game sounds are notes that change while
100 rem they play: the frequency slides, the
110 rem waveform is noise, or the gate goes on
120 rem and off quickly. each sound below is a
130 rem small subroutine you can copy into your
140 rem own games.
150 rem ------------------------------------------
160 s=54272
170 for i=0 to 24:poke s+i,0:next i
180 poke s+24,15
190 print "{clr}{wht}sound effects{down}"
200 print " 1  laser"
210 print " 2  explosion"
220 print " 3  coin"
230 print " 4  siren"
240 print "{down} q  quit"
250 get k$:if k$="" then 250
260 if k$="1" then gosub 1000
270 if k$="2" then gosub 2000
280 if k$="3" then gosub 3000
290 if k$="4" then gosub 4000
300 if k$<>"q" then 250
310 poke s+24,0:end
1000 rem ------------------------------------------
1010 rem laser: a fast falling sawtooth
1020 rem ------------------------------------------
1030 poke s+5,0:poke s+6,240
1040 poke s+4,33
1050 for f=60 to 5 step -3
1060 poke s+1,f
1070 next f
1080 poke s+4,32
1090 return
2000 rem ------------------------------------------
2010 rem explosion: low noise with a long decay.
2020 rem the gate goes off at once: the release
2030 rem (11) lets the noise die away.
2040 rem ------------------------------------------
2050 poke s+5,8:poke s+6,11
2060 poke s,0:poke s+1,6
2070 poke s+4,129:poke s+4,128
2080 return
3000 rem ------------------------------------------
3010 rem coin: two quick high notes, b then e
3020 rem ------------------------------------------
3030 poke s+5,8:poke s+6,0
3040 poke s,104:poke s+1,131:rem b6 = 33640
3050 poke s+4,17
3060 for t=1 to 40:next t
3070 poke s+4,16
3080 poke s,104:poke s+1,175:rem e7 = 44904
3090 poke s+4,17
3100 for t=1 to 120:next t
3110 poke s+4,16
3120 return
4000 rem ------------------------------------------
4030 rem siren: a pulse wave sliding up and down
4040 rem twice
4050 rem ------------------------------------------
4060 poke s+2,0:poke s+3,8
4070 poke s+5,0:poke s+6,240
4080 poke s+4,65
4090 for r=1 to 2
4100 for f=20 to 50:poke s+1,f:next f
4110 for f=50 to 20 step -1:poke s+1,f:next f
4120 next r
4130 poke s+4,64
4140 return
4150 rem ------------------------------------------
4160 rem try this
4170 rem 1. make a jump sound: a quick rising
4180 rem    triangle.
4190 rem 2. use voice 3 for effects (registers
4200 rem    s+14 to s+20), so music on voices 1
4210 rem    and 2 can keep playing.
4220 rem 3. make the explosion longer with a
4230 rem    bigger release value.
4240 rem next: part 6, lesson 27, files on disk.
4250 rem ------------------------------------------
