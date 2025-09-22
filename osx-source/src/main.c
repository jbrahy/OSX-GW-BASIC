/*
 * =================================================================
 * GW-BASIC C Implementation - Main Program
 * =================================================================
 *
 * This file implements the main program entry point and interactive
 * loop for the BASIC interpreter. It handles both interactive mode
 * (REPL - Read-Eval-Print Loop) and batch file execution.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This module corresponds to parts of GWMAIN.asm, particularly:
 * - Program initialization (INIT routine)
 * - Main command loop (similar to READY loop)
 * - File loading routines
 * - Interactive command processing
 *
 * 1. REPL (Read-Eval-Print Loop) architecture
 * 2. Command parsing and dispatch
 * 3. Program storage as linked lists
 * 4. Interactive vs. batch execution modes
 * 5. Error handling and user feedback
 *
 * BASIC INTERPRETER ARCHITECTURE:
 * The main program follows this flow:
 * 1. Initialize interpreter state
 * 2. Load program from file (if specified) OR enter interactive mode
 * 3. In interactive mode: read command, parse, execute, repeat
 * 4. Commands can be immediate (RUN, LIST) or program lines (10 PRINT "Hi")
 * 5. Clean up and exit
 */

#include "gwbasic.h"

/*
 * print_banner - Display startup information
 *
 * ORIGINAL ASM: Similar to the startup messages in GWMAIN.asm
 *
 *  Most interpreters display version info and basic
 * help to orient new users. This establishes the environment.
 */
static void print_banner(void) {
    printf("GW-BASIC C Implementation\n");
    printf("Based on Microsoft GW-BASIC (1983)\n");
    printf("Type HELP for assistance\n\n");
}

/*
 * print_help - Display available commands and usage examples
 *
 * ORIGINAL ASM: GW-BASIC had similar help functionality, though
 * it was more context-sensitive and built into the command processor.
 *
 *  Good interpreters provide discoverability - users
 * should be able to learn the system interactively.
 */
static void print_help(void) {
    printf("Commands:\n");
    printf("  RUN        - Execute the program\n");
    printf("  LIST       - List the program\n");
    printf("  NEW        - Clear the program\n");
    printf("  QUIT/EXIT  - Exit the interpreter\n");
    printf("  HELP       - Show this help\n\n");
    printf("Example program:\n");
    printf("  10 PRINT \"Hello, World!\"\n");
    printf("  20 END\n");
    printf("  RUN\n\n");
    printf("BASIC Language Features:\n");
    printf("  Variables: A, B$, COUNT%%\n");
    printf("  Math: +, -, *, /, ( )\n");
    printf("  Logic: =, <, >, IF...THEN\n");
    printf("  Loops: FOR...TO...NEXT\n");
    printf("  Control: GOTO, GOSUB, RETURN\n\n");
}

/*
 * interactive_mode - Main REPL (Read-Eval-Print Loop)
 *
 * This function implements the core interactive interpreter loop.
 * It reads user input, determines if it's a command or program line,
 * and executes appropriately.
 *
 * ORIGINAL ASM: This corresponds to the main command loop in GWMAIN.asm,
 * particularly the "READY" loop that waited for user input and dispatched
 * to appropriate handlers.
 *

 * 1. REPL Pattern: Read input -> Evaluate -> Print result -> Loop
 * 2. Command vs. Program Line Detection: Lines starting with numbers
 *    are program lines, others are immediate commands
 * 3. Program Storage: Numbered lines are stored in sorted order
 * 4. Immediate Execution: Commands like RUN execute immediately
 *
 * ALGORITHM:
 * 1. Display prompt ("Ok")
 * 2. Read a line of input
 * 3. If empty, continue loop
 * 4. If it's a command (RUN, LIST, etc.), execute immediately
 * 5. If it starts with a number, add/replace program line
 * 6. If it's a statement without number, execute immediately
 * 7. Repeat until QUIT
 *
 * @param interp: The interpreter state to operate on
 */
static void interactive_mode(interpreter_t *interp) {
    char line[256]; /* Input buffer */
    program_line_t *prog_line; /* Parsed program line */

    print_banner();

    /* Main REPL loop */
    while (1) {
        printf("Ok\n"); /* The classic BASIC prompt */

        /* Read input from user */
        if (!fgets(line, sizeof(line), stdin)) {
            break; /* EOF - user wants to exit */
        }

        /* Remove trailing newline */
        line[strcspn(line, "\n")] = 0;

        /* Skip empty lines */
        if (strlen(line) == 0) {
            continue;
        }

        /*
         * Command Processing
         *
         * These are immediate commands that execute right away,
         * rather than being stored as program lines.
         *
         * ORIGINAL ASM: Similar command processing existed in
         * GWMAIN.asm's command dispatcher.
         */

        /* Exit commands */
        if (strcasecmp(line, "QUIT") == 0 || strcasecmp(line, "EXIT") == 0) {
            break;
        }
        /* Help system */
        else if (strcasecmp(line, "HELP") == 0) {
            print_help();
            continue;
        }
        /* Clear program memory */
        else if (strcasecmp(line, "NEW") == 0) {
            free_program(interp->program);
            interp->program = NULL;
            printf("Ready\n");
            continue;
        }
        /* List current program */
        else if (strcasecmp(line, "LIST") == 0) {
            program_line_t *curr = interp->program;
            while (curr) {
                printf("%d %s\n", curr->line_number, curr->text);
                curr = curr->next;
            }
            continue;
        }
        /* Execute current program */
        else if (strcasecmp(line, "RUN") == 0) {
            if (interp->program) {
                run_program(interp);
            } else {
                printf("No program loaded\n");
            }
            continue;
        }

        /*
         * Parse and Process Input
         *
         * If we get here, the input is either:
         * 1. A numbered program line (10 PRINT "Hello")
         * 2. An immediate statement (PRINT "Hello")
         *
         *  This demonstrates the dual nature of BASIC -
         * it can store programs for later execution AND execute
         * statements immediately for interactive calculation.
         */
        prog_line = parse_line(line);
        if (!prog_line) {
            printf("Syntax error\n");
            continue;
        }

        if (prog_line->line_number > 0) {
            /*
             * Program Line Storage
             *
             * Lines with numbers are stored in the program. The program
             * is kept as a sorted linked list by line number.
             *
             * ORIGINAL ASM: GWMAIN.asm had similar logic for inserting
             * program lines into the stored program.
             *
             * ALGORITHM:
             * 1. Find insertion point (keeping lines sorted)
             * 2. If line number exists, replace it
             * 3. Otherwise, insert new line at correct position
             */
            program_line_t **curr = &interp->program;

            /* Find insertion point */
            while (*curr && (*curr)->line_number < prog_line->line_number) {
                curr = &(*curr)->next;
            }

            /* Replace existing line or insert new one */
            if (*curr && (*curr)->line_number == prog_line->line_number) {
                /* Replace existing line */
                program_line_t *old = *curr;
                prog_line->next = old->next;
                *curr = prog_line;
                free(old->text);
                free_tokens(old->tokens, old->token_count);
                free(old);
            } else {
                /* Insert new line */
                prog_line->next = *curr;
                *curr = prog_line;
            }
        } else {
            /*
             * Immediate Execution
             *
             * Lines without numbers execute immediately. This allows
             * BASIC to be used as a calculator or for testing code.
             *
             *  This is a key feature of interactive
             * interpreters - you can test expressions and statements
             * without writing a full program.
             */
            execute_line(interp, prog_line);
            free(prog_line->text);
            free_tokens(prog_line->tokens, prog_line->token_count);
            free(prog_line);
        }
    }
}

/*
 * main - Program entry point
 *
 * Handles command line arguments and decides between batch and
 * interactive mode operation.
 *
 * ORIGINAL ASM: This corresponds to the initialization code in
 * GWMAIN.asm, which set up the interpreter state and decided
 * how to proceed based on startup parameters.
 *

 * 1. Batch vs. Interactive Execution: Modern interpreters support both
 * 2. Resource Management: Proper initialization and cleanup
 * 3. Error Handling: Graceful failure with meaningful messages
 * 4. File Loading: Reading programs from files vs. typing them in
 *
 * USAGE:
 *   ./gwbasic              -> Interactive mode
 *   ./gwbasic program.bas  -> Load and run file
 *
 * @param argc: Number of command line arguments
 * @param argv: Array of command line argument strings
 * @return: 0 on success, 1 on error
 */
int main(int argc, char **argv) {
    /* Initialize the interpreter */
    interpreter_t *interp = init_interpreter();
    if (!interp) {
        fprintf(stderr, "Failed to initialize interpreter\n");
        return 1;
    }

    if (argc > 1) {
        /*
         * Batch Mode - Load and Execute File
         *
         * When given a filename, load the entire program into memory
         * and then execute it. This is how BASIC programs were typically
         * distributed and run.
         *
         * ORIGINAL ASM: Similar functionality existed in the file
         * loading routines of the original GW-BASIC.
         */
        FILE *file = fopen(argv[1], "r");
        if (!file) {
            fprintf(stderr, "Cannot open file: %s\n", argv[1]);
            free_interpreter(interp);
            return 1;
        }

        char line[256];
        while (fgets(line, sizeof(line), file)) {
            line[strcspn(line, "\n")] = 0; /* Remove newline */

            program_line_t *prog_line = parse_line(line);
            if (prog_line && prog_line->line_number > 0) {
                /*
                 * Insert program line in sorted order
                 *
                 *  We maintain program lines in sorted
                 * order by line number, which allows for easy insertion
                 * of new lines and proper execution flow.
                 */
                program_line_t **curr = &interp->program;
                while (*curr && (*curr)->line_number < prog_line->line_number) {
                    curr = &(*curr)->next;
                }
                prog_line->next = *curr;
                *curr = prog_line;
            }
        }
        fclose(file);

        /* Execute the loaded program */
        run_program(interp);
    } else {
        /*
         * Interactive Mode - REPL
         *
         * No filename given, so enter interactive mode where the user
         * can type commands and program lines interactively.
         *
         *  This mode makes BASIC very approachable for
         * learning programming - you can experiment immediately.
         */
        interactive_mode(interp);
    }

    /* Clean up resources */
    free_interpreter(interp);
    return 0;
}