10 REM Temperature conversion program
20 PRINT "Temperature Conversion Examples:"
30 PRINT
40 REM Celsius to Fahrenheit examples
50 PRINT "Celsius to Fahrenheit:"
60 FOR C = 0 TO 100 STEP 25
70 F = C * 9 / 5 + 32
80 PRINT C; "C = "; F; "F"
90 NEXT C
100 PRINT
110 REM Fahrenheit to Celsius examples
120 PRINT "Fahrenheit to Celsius:"
130 FOR F = 32 TO 212 STEP 45
140 C = (F - 32) * 5 / 9
150 PRINT F; "F = "; C; "C"
160 NEXT F
170 END