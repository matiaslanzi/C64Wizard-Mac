10 rem {{title}}
20 print chr$(147);chr$(14);"Hello World!"
30 for i=1 to 10
40 print i;
50 next i
60 print
70 poke 40748,c:c=(c+1) and 255
80 for d=1 to 2000:next d
90 goto 70
