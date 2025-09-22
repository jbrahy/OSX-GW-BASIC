10 REM Pattern printing program
20 PRINT "Creating patterns with loops:"
30 PRINT
40 REM Triangle pattern
50 PRINT "Triangle:"
60 FOR I = 1 TO 5
70 FOR J = 1 TO I
80 PRINT "*";
90 NEXT J
100 PRINT
110 NEXT I
120 PRINT
130 REM Square pattern
140 PRINT "Square:"
150 FOR ROW = 1 TO 4
160 FOR COL = 1 TO 6
170 PRINT "#";
180 NEXT COL
190 PRINT
200 NEXT ROW
210 END