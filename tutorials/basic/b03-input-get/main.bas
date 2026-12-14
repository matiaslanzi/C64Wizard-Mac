10 rem ==========================================
20 rem basic tutorial . part 1 . lesson 3
30 rem input and get: talking to the user
40 rem ==========================================
50 rem what you will see: the c64 asks for
60 rem your name and age, answers, then shows
70 rem every key you press until you press q.
80 rem
90 rem input waits for a whole line and return.
100 rem get reads one key, and does not wait.
110 rem
120 print "{clr}{wht}input and get"
130 print
140 rem ------------------------------------------
150 rem step 1: input a string
160 rem ------------------------------------------
170 rem the text in quotes is the question, the
180 rem ; then the variable that gets the answer.
190 rem input adds a ? and waits for return.
200 input "{lblu}what is your name";n$
210 print "{yel}hello, ";n$;"!"
220 print
230 rem ------------------------------------------
240 rem step 2: input a number
250 rem ------------------------------------------
260 rem with a number variable, basic checks
270 rem the answer. type letters and it says
280 rem ?redo from start and asks again.
290 input "{lblu}how old are you";a
300 print "{yel}in ten years you will be";a+10
310 print
320 rem ------------------------------------------
330 rem step 3: get, one key at a time
340 rem ------------------------------------------
350 rem get k$ puts the key that was pressed in
360 rem k$, or "" (nothing) if no key is down.
370 rem so we loop until k$ is not empty.
380 rem asc() gives the key's petscii code.
390 print "{lgrn}press keys. q stops."
400 get k$:if k$="" then 400
410 if k$="q" then 460
420 print "{wht}you pressed ";k$;" code";asc(k$)
430 goto 400
440 rem (if and goto are lesson 4: line 400
450 rem  jumps back to itself until a key)
460 print "{yel}bye, ";n$
470 rem ------------------------------------------
480 rem try this
490 rem 1. ask for two numbers and print their
500 rem    sum.
510 rem 2. press return, space and the cursor
520 rem    keys. what codes do they have?
530 rem 3. input "a,b";x,y reads two values at
540 rem    once, typed with a comma. try it.
550 rem next: lesson 4, if, goto and decisions.
560 rem ------------------------------------------
570 end
