10 rem hellotest: a basic v2 program for c64wizard
20 rem cmd+b converts it with petcat, cmd+r runs it in vice
30 print "{clr}{wht}hello from basic"
40 print
50 for i=1 to 10
60 print i;
70 next i
80 print:print
90 print "{cyn}squares:"
100 for i=1 to 5:print i*i;:next i
110 print:print
120 print "{yel}press a key to stop"
130 c=0
140 poke 53280,c:c=(c+1)and15
150 get k$:if k$="" then 140
160 poke 53280,14:print "{lblu}bye"
170 end
