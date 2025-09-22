10 REM Simple number guessing game (simplified version)
20 PRINT "Number Guessing Game!"
30 PRINT "I'm thinking of a number between 1 and 10."
40 SECRET = 7
50 PRINT "Let's try some guesses:"
60 GUESS = 3
70 PRINT "Your guess: "; GUESS
80 IF GUESS = SECRET THEN GOTO 140
90 IF GUESS < SECRET THEN PRINT "Too low!"
100 IF GUESS > SECRET THEN PRINT "Too high!"
110 GUESS = 7
120 PRINT "Your guess: "; GUESS
130 IF GUESS = SECRET THEN GOTO 140
140 PRINT "Correct! The number was "; SECRET
150 PRINT "Congratulations!"
160 END