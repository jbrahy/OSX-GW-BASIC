10 REM Demonstration of different loop patterns
20 PRINT "Counting up:"
30 FOR I = 1 TO 5
40 PRINT "  "; I
50 NEXT I
60 PRINT "Counting by twos:"
70 FOR J = 2 TO 10 STEP 2
80 PRINT "  "; J
90 NEXT J
100 PRINT "Nested loops:"
110 FOR ROW = 1 TO 3
120 FOR COL = 1 TO 3
130 PRINT ROW; ","; COL; "  ";
140 NEXT COL
150 PRINT
160 NEXT ROW
170 END