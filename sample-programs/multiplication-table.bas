10 REM Multiplication table generator
20 PRINT "Multiplication Table (1-5):"
30 PRINT
40 REM Print header
50 PRINT "   ";
60 FOR COL = 1 TO 5
70 PRINT COL; "  ";
80 NEXT COL
90 PRINT
100 REM Print separator line
110 PRINT "   ";
120 FOR COL = 1 TO 5
130 PRINT "---";
140 NEXT COL
150 PRINT
160 REM Print table rows
170 FOR ROW = 1 TO 5
180 PRINT ROW; "|";
190 FOR COL = 1 TO 5
200 RESULT = ROW * COL
210 PRINT " "; RESULT; " ";
220 NEXT COL
230 PRINT
240 NEXT ROW
250 END