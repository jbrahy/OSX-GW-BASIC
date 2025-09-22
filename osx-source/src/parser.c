/*
 * =================================================================
 * GW-BASIC C Implementation - Parser (Syntactic Analyzer)
 * =================================================================
 *
 * This file implements the parser for BASIC source code. The parser takes
 * the tokens produced by the tokenizer and organizes them into program
 * structures that can be executed by the interpreter.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * The original GW-BASIC didn't have a separate parser module, but
 * parsing functionality was distributed across:
 * - Statement recognition routines in GWMAIN.asm
 * - Expression parsing in GWEVAL.asm
 * - Line number processing routines
 *
 * 1. Parsing Theory:
 *    - Converting token stream to Abstract Syntax Tree (AST)
 *    - Recognizing program structure (lines, statements)
 *    - Handling line numbers and program organization
 *
 * 2. BASIC Language Structure:
 *    - Programs consist of numbered lines
 *    - Each line can contain multiple statements separated by colons
 *    - Line numbers determine execution order
 *    - Special handling for immediate vs. stored statements
 *
 * 3. Error Handling:
 *    - Graceful handling of malformed input
 *    - Meaningful error messages for syntax errors
 *    - Recovery strategies for partial parsing
 *
 * BASIC PROGRAM STRUCTURE:
 * [line_number] statement [:statement]...
 *
 * Examples:
 * 10 PRINT "Hello"           - Simple numbered line
 * 20 X = 5 : Y = 10         - Multiple statements
 * PRINT "Hello"             - Immediate statement (no line number)
 * 30 FOR I = 1 TO 10        - Control structure
 *
 * PARSING ALGORITHM:
 * 1. Tokenize the input line
 * 2. Check for line number at start
 * 3. Parse remaining tokens as statements
 * 4. Create program_line_t structure
 * 5. Return parsed structure for storage or execution
 */

#include "gwbasic.h"

/*
 * parse_line - Parse a line of BASIC source code
 *
 * This is the main entry point for parsing. It takes a line of BASIC
 * source code and converts it into a program_line_t structure that
 * can be stored in the program or executed immediately.
 *
 * PARSING PROCESS:
 * 1. Tokenize the input line
 * 2. Detect if line starts with a number (program line vs. immediate)
 * 3. Store original text for listing purposes
 * 4. Store parsed tokens for fast execution
 * 5. Set line number for program organization
 *
 *  This demonstrates the difference between storing
 * source code for listing and storing parsed tokens for execution.
 * Most interpreters do both for efficiency.
 *
 * @param line: BASIC source code line to parse
 * @return: Parsed program line structure, or NULL on error
 */
program_line_t *parse_line(const char *line) {
    /* Validate input */
    if (!line || strlen(line) == 0) return NULL;

    /* Allocate program line structure */
    program_line_t *prog_line = malloc(sizeof(program_line_t));
    if (!prog_line) return NULL;

    /*
     * Initialize Program Line Structure
     *
     * We initialize all fields to safe defaults before parsing.
     * This ensures the structure is in a valid state even if
     * parsing fails partway through.
     */
    prog_line->line_number = 0; /* 0 = immediate statement */
    prog_line->text = strdup(line); /* Keep original for LIST command */
    prog_line->tokens = NULL; /* Will be filled by tokenizer */
    prog_line->token_count = 0; /* No tokens yet */
    prog_line->next = NULL; /* Not linked to anything yet */

    /*
     * Tokenization Phase
     *
     * Convert the source text into tokens. This is where lexical
     * analysis happens - we break the text into meaningful symbols.
     *
     *  Separating tokenization from parsing allows
     * each phase to focus on its specific concerns. The tokenizer
     * handles character-level details, while the parser handles
     * structure and meaning.
     */
    prog_line->tokens = tokenize(line, &prog_line->token_count);
    if (!prog_line->tokens && strlen(line) > 0) {
        /* Tokenization failed - cleanup and return error */
        free(prog_line->text);
        free(prog_line);
        return NULL;
    }

    /*
     * Line Number Detection
     *
     * In BASIC, lines that start with a number are program lines
     * that get stored. Lines without numbers are immediate statements
     * that execute right away.
     *
     *  This shows how language design affects parsing.
     * BASIC's line number system makes it easy to determine whether
     * a statement should be stored or executed immediately.
     */
    if (prog_line->token_count > 0 && prog_line->tokens[0].type == TOK_NUMBER) {
        /* Extract line number */
        prog_line->line_number = (int) prog_line->tokens[0].value.data.integer;

        /*
         * Propagate Line Number to All Tokens
         *
         * We set the line number in each token for error reporting.
         * This way, if there's an error during execution, we can
         * tell the user exactly which line caused the problem.
         */
        for (int i = 0; i < prog_line->token_count; i++) {
            prog_line->tokens[i].line_num = prog_line->line_number;
        }
    }

    return prog_line;
}

/*
 * free_program - Clean up entire program
 *
 * Deallocates all memory associated with a BASIC program, including
 * all program lines, their text, tokens, and the linked list structure.
 *
 * ALGORITHM:
 * 1. Traverse the linked list of program lines
 * 2. For each line, free its text and tokens
 * 3. Free the line structure itself
 * 4. Move to next line and repeat
 *
 *  This demonstrates proper cleanup of linked data
 * structures. We must be careful to save the 'next' pointer before
 * freeing each node, or we'll lose the rest of the list.
 *
 * @param program: Head of program line list (may be NULL)
 */
void free_program(program_line_t *program) {
    while (program) {
        program_line_t *next = program->next; /* Save next before freeing */

        /* Free components of this line */
        free(program->text); /* Original source text */
        free_tokens(program->tokens, program->token_count); /* Parsed tokens */
        free(program); /* Line structure */

        /* Move to next line */
        program = next;
    }
}