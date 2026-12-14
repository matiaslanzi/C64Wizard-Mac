10 rem ==========================================
20 rem basic tutorial . part 5 . lesson 23
30 rem your first sound
40 rem ==========================================
50 rem what you will see and hear: a beep, then
60 rem a rising tone, then the notes of a scale.
70 rem
80 rem the sound chip is the sid. it has three
90 rem voices, each with its own registers. all
100 rem of them start at 54272 (hex d400):
110 rem commodorenavigator.com/memory-map.html
120 rem #/zone/sid
130 rem
140 rem voice 1:
150 rem 54272/54273  frequency, low and high
160 rem 54276        waveform and gate (on/off)
170 rem 54277        attack and decay
180 rem 54278        sustain and release
190 rem 54296        volume (low 4 bits), all voices
200 rem ------------------------------------------
210 rem step 1: clear the sid, volume up
220 rem ------------------------------------------
230 s=54272
240 for i=0 to 24:poke s+i,0:next i
250 poke s+24,15
260 print "{clr}{wht}a beep"
270 rem ------------------------------------------
280 rem step 2: one beep
290 rem ------------------------------------------
300 rem attack 0 (instant) decay 9. sustain 0.
310 poke s+5,9:poke s+6,0
320 rem frequency: 7493 = about 440 hz, the
330 rem note a. split it into two bytes.
340 f=7493:poke s,f and 255:poke s+1,int(f/256)
350 rem 17 = triangle wave (16) + gate on (1).
360 rem the gate starts the note.
370 poke s+4,17
380 for t=1 to 300:next t
390 rem gate off (16 alone): the note fades.
400 poke s+4,16
410 for t=1 to 300:next t
420 rem ------------------------------------------
430 rem step 3: a rising tone
440 rem ------------------------------------------
450 print "a rising tone"
460 poke s+5,0:poke s+6,240:rem sustain 15
470 poke s+4,33:rem 32 sawtooth + gate
480 for f=1000 to 20000 step 200
490 poke s,f and 255:poke s+1,int(f/256)
500 next f
510 poke s+4,32
520 rem ------------------------------------------
530 rem step 4: a scale
540 rem ------------------------------------------
550 rem the sid number for a note is
560 rem   hz * 16777216 / 985248
570 rem on a pal c64. these are c d e f g a b c.
580 print "a scale"
590 poke s+5,9:poke s+6,0
600 for n=1 to 8
610 read f
620 poke s,f and 255:poke s+1,int(f/256)
630 poke s+4,17
640 for t=1 to 150:next t
650 poke s+4,16
660 for t=1 to 50:next t
670 next n
680 data 4455,5001,5613,5947,6675,7493,8410,8910
690 poke s+24,0
700 rem ------------------------------------------
710 rem try this
720 rem 1. play the scale downwards.
730 rem 2. use waveform 33 (sawtooth) or 65
740 rem    (pulse; it also needs a pulse width in
750 rem    54274/54275, try 2048).
760 rem 3. double every number: one octave up.
770 rem next: lesson 24, envelopes and waveforms.
780 rem ------------------------------------------
