10 REM Variable types demonstration
20 PRINT "Variable types in BASIC:"
30 REM Integer variables
40 COUNT% = 42
50 PRINT "Integer (COUNT%): "; COUNT%
60 REM String variables
70 MESSAGE$ = "Hello BASIC"
80 PRINT "String (MESSAGE$): "; MESSAGE$
90 REM Floating point variables
100 PI = 3.14159
110 PRINT "Float (PI): "; PI
120 REM Variables without type suffixes default to numeric
130 RESULT = COUNT% * PI
140 PRINT "Calculation result: "; RESULT
150 END