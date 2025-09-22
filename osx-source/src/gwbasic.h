/*
 * GW-BASIC C Implementation Header File
 *
 * This is a C reimplementation of Microsoft's GW-BASIC interpreter from 1983.
 * The original was written in 8086 assembly language and this C version aims
 * to preserve the core architecture and behavior while being portable.
 * This code demonstrates how BASIC interpreters work internally, including:
 * - Tokenization and parsing of BASIC source code
 * - Expression evaluation with operator precedence
 * - Variable storage and type coercion
 * - Program flow control (loops, conditionals, subroutines)
 * - Interactive interpreter loop (REPL)
 *
 * ORIGINAL ASM STRUCTURE MAPPING:
 * The original GW-BASIC consisted of these key modules:
 * - GWMAIN.asm  -> main.c, interpreter.c (main execution loop)
 * - GWEVAL.asm  -> evaluator.c (expression evaluation engine)
 * - GWSTS.asm   -> statements.c (statement execution)
 * - GWDATA.asm  -> utilities.c (data type handling)
 * - BINTRP.h    -> gwbasic.h (core data structures)
 * - GIO*.asm    -> I/O handling (simplified in this version)
 *
 * BASIC LANGUAGE FEATURES IMPLEMENTED:
 * - Variables: integers, single/double precision floats, strings
 * - Expressions: arithmetic, comparison, string concatenation
 * - Statements: PRINT, LET, IF/THEN, FOR/NEXT, GOTO/GOSUB/RETURN
 * - Interactive commands: RUN, LIST, NEW, LOAD, SAVE
 */

#ifndef GWBASIC_H
#define GWBASIC_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

/*
 * BASIC Data Types
 *
 * GW-BASIC supported four main data types, which we preserve here:
 * - INTEGER: 16-bit signed integers (-32768 to 32767)
 * - SINGLE: 32-bit IEEE floating point (default for decimal numbers)
 * - DOUBLE: 64-bit IEEE floating point (double precision)
 * - STRING: Variable-length character strings
 *
 * In the original ASM code (GWDATA.asm), these were represented as
 * different memory layouts and conversion routines.
 */
typedef enum {
    TYPE_INTEGER, /* % suffix in BASIC, stored as 16-bit int */
    TYPE_SINGLE, /* ! suffix in BASIC, 32-bit float */
    TYPE_DOUBLE, /* # suffix in BASIC, 64-bit double */
    TYPE_STRING /* $ suffix in BASIC, null-terminated char array */
} value_type_t;

/*
 * Value Data Union
 *
 * This union stores the actual data for a BASIC value. The original
 * ASM code in GWDATA.asm used different memory layouts for each type.
 * We use a union for efficient memory usage and type flexibility.
 */
typedef union {
    int32_t integer; /* INTEGER values: whole numbers */
    float single; /* SINGLE precision: 32-bit IEEE 754 */
    double dbl; /* DOUBLE precision: 64-bit IEEE 754 */
    char *string; /* STRING values: dynamically allocated */
} value_data_t;

/*
 * BASIC Value Structure
 *
 * This represents any value in BASIC. The original GW-BASIC used
 * a similar tagged union approach in assembly. The type field
 * determines which member of the data union is valid.
 *
 *  This is a classic example of a "variant" or
 * "tagged union" - a common pattern in dynamic languages.
 */
typedef struct {
    value_type_t type; /* Which type is stored in data */
    value_data_t data; /* The actual value */
} value_t;

/*
 * Token Types for Lexical Analysis
 *
 * The tokenizer breaks BASIC source code into these token types.
 * This is the first stage of compilation/interpretation, converting
 * raw text into meaningful symbols.
 *
 * ORIGINAL ASM: The original GW-BASIC used similar token codes
 * but they were hardcoded constants rather than an enum.
 */
typedef enum {
    TOK_EOF = 0, /* End of input */
    TOK_NUMBER, /* Numeric literals: 123, 3.14, 1.5E10 */
    TOK_STRING, /* String literals: "Hello World" */
    TOK_IDENTIFIER, /* Variable names: A, X$, COUNT% */
    TOK_KEYWORD, /* BASIC keywords: PRINT, FOR, IF */
    TOK_OPERATOR, /* Operators: +, -, *, /, =, <, > */
    TOK_DELIMITER, /* Punctuation: , ; ( ) */
    TOK_NEWLINE, /* Line endings (significant in BASIC) */
    TOK_COLON /* Statement separator within lines */
} token_type_t;

/*
 * Token Structure
 *
 * Each token contains its type, the original text, line number for
 * error reporting, and a parsed value (for numbers, strings, keywords).
 *
 *  This structure allows the tokenizer to do most of the
 * heavy lifting in parsing - converting strings to numbers, recognizing
 * keywords, etc. The parser then works with these structured tokens.
 */
typedef struct {
    token_type_t type; /* What kind of token this is */
    char *text; /* Original text from source code */
    int line_num; /* Line number for error reporting */
    value_t value; /* Parsed value (for literals and keywords) */
} token_t;

/*
 * BASIC Keywords
 *
 * These are the reserved words in BASIC that have special meaning.
 * Each keyword maps to a specific function in the interpreter.
 *
 * ORIGINAL ASM: In GWMAIN.asm and related files, these were implemented
 * as dispatch tables - arrays of function pointers indexed by keyword ID.
 * We use the same approach with our execute_* functions.
 *
 *  This enum demonstrates how interpreters recognize
 * language constructs. Each keyword triggers different execution logic.
 */
typedef enum {
    KW_PRINT = 1, /* Output text/values: PRINT "Hello", X */
    KW_LET, /* Variable assignment: LET X = 5 */
    KW_IF, /* Conditional execution: IF X > 0 THEN... */
    KW_THEN, /* Part of IF statement */
    KW_ELSE, /* Alternative branch: IF...ELSE... */
    KW_FOR, /* Loop start: FOR I = 1 TO 10 */
    KW_TO, /* Loop limit: FOR I = 1 TO 10 */
    KW_STEP, /* Loop increment: FOR I = 1 TO 10 STEP 2 */
    KW_NEXT, /* Loop end: NEXT I */
    KW_GOTO, /* Unconditional jump: GOTO 100 */
    KW_GOSUB, /* Subroutine call: GOSUB 1000 */
    KW_RETURN, /* Return from subroutine */
    KW_END, /* Program termination */
    KW_RUN, /* Execute program command */
    KW_LIST, /* Display program command */
    KW_NEW, /* Clear program command */
    KW_LOAD, /* Load program from file */
    KW_SAVE, /* Save program to file */
    KW_INPUT, /* Get user input: INPUT X */
    KW_DIM, /* Declare arrays: DIM A(10) */
    KW_DATA, /* Define data: DATA 1,2,3 */
    KW_READ, /* Read data: READ X,Y,Z */
    KW_RESTORE /* Reset data pointer */
} keyword_t;

/*
 * Program Line Structure
 *
 * BASIC programs are organized as numbered lines. Each line can contain
 * multiple statements separated by colons. This structure represents
 * one line of the program.
 *
 * ORIGINAL ASM: The original GW-BASIC stored programs in a similar
 * linked list structure, but in a more compact binary format.
 *
 *  This demonstrates how interpreters typically store
 * source code - as a combination of original text (for listing) and
 * parsed tokens (for fast execution).
 */
typedef struct program_line {
    int line_number; /* Line number (10, 20, 30, etc.) */
    char *text; /* Original source text */
    token_t *tokens; /* Parsed tokens for execution */
    int token_count; /* Number of tokens */
    struct program_line *next; /* Next line in program */
} program_line_t;

/*
 * Variable Structure
 *
 * BASIC variables can be simple scalars or multi-dimensional arrays.
 * Variables are dynamically typed - their type is determined by
 * their suffix (%, !, #, $) or by the first value assigned.
 *
 * ORIGINAL ASM: GWDATA.asm contained the variable storage and lookup
 * routines. Variables were stored in a hash table for fast access.
 *
 *  This shows how dynamic languages handle variables -
 * each variable is essentially a name-value pair with type information.
 */
typedef struct variable {
    char *name; /* Variable name (A, X$, COUNT%) */
    value_t value; /* Current value */
    int *dimensions; /* Array dimensions (NULL for scalars) */
    int dim_count; /* Number of dimensions */
    struct variable *next; /* Next variable in linked list */
} variable_t;

/*
 * Interpreter State Structure
 *
 * This contains all the runtime state of the BASIC interpreter.
 * It's essentially the "virtual machine" that executes BASIC programs.
 *
 * ORIGINAL ASM: The original GW-BASIC scattered this state across
 * many global variables in different ASM modules. We collect it
 * here for cleaner design and thread safety.
 *
 *  This structure shows what an interpreter needs
 * to track during execution:
 * - The program being executed
 * - Current execution position
 * - All variables and their values
 * - Control flow stacks (for subroutines and loops)
 * - Error handling state
 */
typedef struct {
    /* Program storage and execution state */
    program_line_t *program; /* Head of program line list */
    program_line_t *current_line; /* Currently executing line */
    variable_t *variables; /* Head of variable list */
    int running; /* 1 if program is executing */
    int error; /* Error flag */
    char error_msg[256]; /* Error message buffer */

    /*
     * GOSUB/RETURN Call Stack
     *
     * BASIC subroutines use GOSUB to call and RETURN to return.
     * We need a stack to track return addresses.
     *
     * ORIGINAL ASM: GWMAIN.asm handled this with a similar stack
     * mechanism, storing return line numbers.
     */
    program_line_t **call_stack; /* Stack of return addresses */
    int call_stack_ptr; /* Current stack position */
    int call_stack_size; /* Maximum stack size */

    /*
     * FOR Loop Stack
     *
     * FOR loops can be nested, so we need a stack to track
     * loop variables, limits, steps, and continuation points.
     *
     * ORIGINAL ASM: GWSTS.asm contained similar loop tracking
     * logic using a stack-like structure.
     */
    struct {
        variable_t *var; /* Loop variable */
        value_t limit; /* End value (TO value) */
        value_t step; /* Increment (STEP value) */
        program_line_t *next_line; /* Line after FOR statement */
    } *for_stack;

    int for_stack_ptr; /* Current loop nesting level */
    int for_stack_size; /* Maximum nesting depth */
} interpreter_t;

/*
 * =================================================================
 * FUNCTION PROTOTYPES
 * =================================================================
 *
 * These functions implement the core functionality of the BASIC
 * interpreter. Each module corresponds to a major component of
 * the original GW-BASIC implementation.
 */

/*
 * main.c - Main Program and Interactive Loop
 *
 * ORIGINAL ASM: GWMAIN.asm contained the main interpreter loop
 * and initialization code.
 */
int main(int argc, char **argv);

/*
 * tokenizer.c - Lexical Analysis
 *
 * Converts BASIC source code into tokens (numbers, strings, keywords, etc.)
 * This is the first phase of interpretation.
 *
 * ORIGINAL ASM: Similar functionality was scattered across multiple
 * ASM files, particularly in the input processing routines.
 */
token_t *tokenize(const char *line, int *token_count);

void free_tokens(token_t *tokens, int count);

keyword_t get_keyword(const char *text);

/*
 * parser.c - Syntactic Analysis
 *
 * Converts tokenized input into program structures that can be executed.
 * Handles line numbers and program organization.
 */
program_line_t *parse_line(const char *line);

void free_program(program_line_t *program);

/*
 * interpreter.c - Execution Engine
 *
 * The core interpreter that executes BASIC programs. Manages program
 * flow, calls statement handlers, and maintains execution state.
 *
 * ORIGINAL ASM: This corresponds to the main execution loop in
 * GWMAIN.asm and the statement dispatch logic.
 */
interpreter_t *init_interpreter(void);

void free_interpreter(interpreter_t *interp);

int execute_line(interpreter_t *interp, program_line_t *line);

int run_program(interpreter_t *interp);

/*
 * evaluator.c - Expression Evaluation
 *
 * Evaluates mathematical and logical expressions using operator
 * precedence parsing. This is where arithmetic happens.
 *
 * ORIGINAL ASM: GWEVAL.asm contained similar expression evaluation
 * logic, but implemented with assembly language math routines.
 */
value_t evaluate_expression(interpreter_t *interp, token_t *tokens, int start, int end);

value_t get_variable_value(interpreter_t *interp, const char *name);

void set_variable_value(interpreter_t *interp, const char *name, value_t value);

/*
 * statements.c - BASIC Statement Implementation
 *
 * Each BASIC statement (PRINT, FOR, IF, etc.) has its own execution
 * function. These implement the semantics of the BASIC language.
 *
 * ORIGINAL ASM: GWSTS.asm contained the statement execution routines.
 */
int execute_print(interpreter_t *interp, token_t *tokens, int start, int end);

int execute_let(interpreter_t *interp, token_t *tokens, int start, int end);

int execute_if(interpreter_t *interp, token_t *tokens, int start, int end);

int execute_goto(interpreter_t *interp, token_t *tokens, int start, int end);

int execute_for(interpreter_t *interp, token_t *tokens, int start, int end);

int execute_next(interpreter_t *interp, token_t *tokens, int start, int end);

/*
 * utilities.c - Value System and Type Operations
 *
 * Functions for creating, manipulating, and converting BASIC values.
 * Implements the type system and arithmetic operations.
 *
 * ORIGINAL ASM: GWDATA.asm contained the data type handling and
 * MATH1.asm/MATH2.asm contained the arithmetic routines.
 */
value_t create_integer(int32_t val);

value_t create_single(float val);

value_t create_double(double val);

value_t create_string(const char *str);

void free_value(value_t *val);

int value_to_bool(value_t val);

value_t value_add(value_t a, value_t b);

value_t value_subtract(value_t a, value_t b);

value_t value_multiply(value_t a, value_t b);

value_t value_divide(value_t a, value_t b);

int value_compare(value_t a, value_t b);

double value_to_double(value_t val);

void print_value(value_t val);

#endif /* GWBASIC_H */