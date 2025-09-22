10 REM Subroutine demonstration with GOSUB/RETURN
20 PRINT "Main program starting"
30 GOSUB 100
40 PRINT "Back in main program"
50 GOSUB 200
60 PRINT "Program complete"
70 END
100 REM Subroutine 1
110 PRINT "  In subroutine 1"
120 RETURN
200 REM Subroutine 2
210 PRINT "  In subroutine 2"
220 FOR I = 1 TO 3
230 PRINT "    Loop"; I
240 NEXT I
250 RETURN