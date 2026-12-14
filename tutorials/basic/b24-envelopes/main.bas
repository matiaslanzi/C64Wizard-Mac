10 rem ==========================================
20 rem basic tutorial . part 5 . lesson 24
30 rem envelopes and waveforms
40 rem ==========================================
50 rem what you will see and hear: the four
60 rem waveforms one after another, then the
70 rem same note with four different envelopes:
80 rem a pluck, an organ, a swell and a bell.
90 rem
100 rem waveform: the shape of the sound wave.
110 rem bits 4-7 of 54276 pick it:
120 rem   16 triangle  soft, like a flute
130 rem   32 sawtooth  bright, like brass
140 rem   64 pulse     hollow, set the width too
150 rem  128 noise     hiss, drums, explosions
160 rem bit 0 is the gate: 1 starts the note.
170 rem
180 rem envelope (adsr): how loud the note is
190 rem over time. each part is 0-15.
200 rem  attack   time to rise to full volume
210 rem  decay    time to fall to the sustain level
220 rem  sustain  the level held while the gate is on
230 rem  release  time to fade after the gate is off
240 rem 54277 = attack*16+decay
250 rem 54278 = sustain*16+release
260 rem commodorenavigator.com/memory-map.html
270 rem #/addr/d405
280 rem ------------------------------------------
290 s=54272
300 for i=0 to 24:poke s+i,0:next i
310 poke s+24,15
320 rem pulse width for the pulse wave: 2048
330 rem is a square wave (half on, half off).
340 poke s+2,0:poke s+3,8
350 rem the note a, as in lesson 23
360 poke s,69:poke s+1,29
370 print "{clr}{wht}the four waveforms"
380 rem ------------------------------------------
390 rem step 1: waveforms, same envelope
400 rem ------------------------------------------
410 poke s+5,0:poke s+6,240:rem a0 d0 s15 r0
420 for w=1 to 4
430 read n$,v
440 print "  ";n$
450 poke s+4,v+1
460 for t=1 to 500:next t
470 poke s+4,v
480 for t=1 to 100:next t
490 next w
500 data "triangle",16,"sawtooth",32
510 data "pulse",64,"noise",128
520 rem ------------------------------------------
530 rem step 2: envelopes, same waveform
540 rem ------------------------------------------
550 print "{down}four envelopes, sawtooth"
560 for e=1 to 4
570 read n$,ad,sr,g
580 print "  ";n$
590 poke s+5,ad:poke s+6,sr
600 poke s+4,33
610 rem g = how long the gate stays on
620 for t=1 to g:next t
630 poke s+4,32
640 for t=1 to 700:next t
650 next e
660 rem pluck: a0 d9 s0 r0. organ: a0 d0 s15
670 rem r0. swell: a10 d0 s15 r9. bell: a0 d10
680 rem s0 r10, which keeps ringing after the
690 rem gate goes off.
700 data "pluck",9,0,400
710 data "organ",0,240,400
720 data "swell",160,249,600
730 data "bell",10,10,50
740 poke s+24,0
750 rem ------------------------------------------
760 rem try this
770 rem 1. make your own envelope: a slow attack
780 rem    with a fast release.
790 rem 2. change the pulse width (54274/54275)
800 rem    from 256 to 3840 while a pulse note
810 rem    plays. hear it change?
820 rem 3. play noise with a short pluck envelope:
830 rem    a drum.
840 rem next: lesson 25, playing a tune.
850 rem ------------------------------------------
