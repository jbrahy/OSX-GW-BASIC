10 REM Fibonacci sequence generator
20 PRINT "Fibonacci sequence (first 10 numbers):"
30 A = 0
40 B = 1
50 PRINT A
60 PRINT B
70 FOR I = 3 TO 10
80 C = A + B
90 PRINT C
100 A = B
110 B = C
120 NEXT I
130 END