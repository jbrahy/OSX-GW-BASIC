/*
 * =================================================================
 * GW-BASIC C Implementation - Interpreter Core
 * =================================================================
 *
 * This file implements the core execution engine of the BASIC interpreter.
 * It manages program execution state, handles control flow, and dispatches
 * to appropriate statement handlers.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This module corresponds primarily to GWMAIN.asm, specifically:
 * - Main execution loop (NEWSTT routine)
 * - Statement dispatcher
 * - GOSUB/RETURN stack management
 * - FOR/NEXT loop stack management
 * - Error handling and program flow control
 *
 * 1. Interpreter Design Patterns:
 *    - Central execution loop with statement dispatch
 *    - Execution state management
 *    - Stack-based control flow (subroutines and loops)
 *
 * 2. Control Flow Implementation:
 *    - Sequential execution with line advancement
 *    - Jumps (GOTO) and conditional jumps (IF/THEN)
 *    - Subroutine calls with return address stack
 *    - Nested loop handling with loop state stack
 *
 * 3. Error Handling:
 *    - Graceful error reporting with line numbers
 *    - Program state preservation during errors
 *    - Recovery mechanisms
 *
 * EXECUTION MODEL:
 * The interpreter follows this execution cycle:
 * 1. Start at first program line
 * 2. Execute current line's statements
 * 3. Handle result: continue, jump, call subroutine, or terminate
 * 4. Advance to next line or jump target
 * 5. Repeat until END or error
 */

#include "gwbasic.h"

/*
 * init_interpreter - Initialize interpreter state
 *
 * Creates and initializes a new interpreter instance with empty
 * program, variable list, and control stacks.
 *
 * ORIGINAL ASM: Similar to the initialization routines in GWMAIN.asm
 * that set up the interpreter's working memory and stacks.
 *
 *  This shows proper initialization patterns for
 * complex data structures. All pointers are initialized to safe
 * values, and resources are allocated with error checking.
 *
 * @return: Pointer to initialized interpreter, or NULL on failure
 */
interpreter_t *init_interpreter(void) {
    interpreter_t *interp = malloc(sizeof(interpreter_t));
    if (!interp) return NULL;

    /* Initialize core state */
    interp->program = NULL; /* No program loaded initially */
    interp->current_line = NULL; /* Not executing */
    interp->variables = NULL; /* No variables defined */
    interp->running = 0; /* Not running */
    interp->error = 0; /* No error */
    interp->error_msg[0] = '\0'; /* Empty error message */

    /*
     * Initialize GOSUB/RETURN Call Stack
     *
     * BASIC subroutines use GOSUB to call and RETURN to return.
     * We maintain a stack of return addresses (program lines).
     *
     * ORIGINAL ASM: GWMAIN.asm had a similar stack for managing
     * subroutine calls, typically with a fixed size limit.
     */
    interp->call_stack_size = 64; /* Maximum nesting depth */
    interp->call_stack = malloc(sizeof(program_line_t *) * interp->call_stack_size);
    interp->call_stack_ptr = 0; /* Stack is empty */

    /*
     * Initialize FOR Loop Stack
     *
     * FOR loops can be nested (FOR I, FOR J inside FOR I, etc.)
     * We need to track each loop's state: variable, limit, step, return point.
     *
     * ORIGINAL ASM: Similar structures in GWSTS.asm for loop management.
     */
    interp->for_stack_size = 32; /* Maximum loop nesting */
    interp->for_stack = malloc(sizeof(*interp->for_stack) * interp->for_stack_size);
    interp->for_stack_ptr = 0; /* No active loops */

    /* Check for allocation failures */
    if (!interp->call_stack || !interp->for_stack) {
        free_interpreter(interp);
        return NULL;
    }

    return interp;
}

/*
 * free_interpreter - Clean up interpreter resources
 *
 * Properly deallocates all memory associated with the interpreter,
 * including the program, variables, and control stacks.
 *
 *  This demonstrates proper resource management -
 * every malloc() must have a corresponding free(), and we must
 * traverse linked structures to free all nodes.
 *
 * @param interp: Interpreter to free (may be NULL)
 */
void free_interpreter(interpreter_t *interp) {
    if (!interp) return;

    /* Free the stored program */
    free_program(interp->program);

    /*
     * Free all variables
     *
     * Variables are stored in a linked list, so we traverse
     * and free each node, including the variable's name,
     * value, and array dimensions if applicable.
     */
    variable_t *var = interp->variables;
    while (var) {
        variable_t *next = var->next;
        free(var->name); /* Variable name */
        free_value(&var->value); /* Variable value */
        free(var->dimensions); /* Array dimensions (if any) */
        free(var); /* Variable structure */
        var = next;
    }

    /* Free control stacks */
    free(interp->call_stack);
    free(interp->for_stack);

    /* Free the interpreter structure itself */
    free(interp);
}

/*
 * find_line - Locate a program line by number
 *
 * Searches the program for a line with the specified line number.
 * Since lines are stored in sorted order, we can stop early if
 * we pass the target number.
 *
 * ORIGINAL ASM: Similar line lookup routines existed in GWMAIN.asm
 * for handling GOTO and GOSUB statements.
 *
 * This shows a simple linear search optimization -
 * we can stop early because the list is sorted.
 *
 * @param program: Head of program line list
 * @param line_number: Line number to find
 * @return: Pointer to line if found, NULL otherwise
 */
static program_line_t *find_line(program_line_t *program, int line_number) {
    program_line_t *curr = program;
    while (curr) {
        if (curr->line_number == line_number) {
            return curr; /* Found it */
        }
        if (curr->line_number > line_number) {
            break; /* Passed it - not in list */
        }
        curr = curr->next;
    }
    return NULL; /* Not found */
}

/*
 * execute_line - Execute a single program line
 *
 * This is the core statement dispatcher. It examines the tokens in a
 * program line, identifies the statement type, and calls the appropriate
 * execution function.
 *
 * ORIGINAL ASM: This corresponds to the main statement dispatcher in
 * GWMAIN.asm, which used jump tables to dispatch to statement handlers.
 *
 * 1. Statement Dispatching: How interpreters route different statement
 *    types to their appropriate handlers
 * 2. Return Code Conventions: Different return values indicate different
 *    control flow requirements
 * 3. Error Handling: How to gracefully handle malformed statements
 *
 * RETURN VALUES:
 * -1: Error occurred (check interp->error_msg)
 *  0: END statement or normal termination
 *  1: Continue to next line normally
 *  2: Current line was changed (GOTO, IF/THEN with line number)
 *
 * @param interp: Interpreter state
 * @param line: Program line to execute
 * @return: Execution result code
 */
int execute_line(interpreter_t *interp, program_line_t *line) {
    /* Validate input */
    if (!line || !line->tokens || line->token_count == 0) {
        return 0; /* Empty line - just continue */
    }

    token_t *tokens = line->tokens;
    int count = line->token_count;

    /*
     * Find the Statement Keyword
     *
     * BASIC statements start with a keyword (PRINT, FOR, IF, etc.)
     * We scan the tokens to find the first keyword, which tells us
     * what kind of statement this is.
     *
     *  This shows how parsers identify statement types.
     * The keyword determines which execution path to take.
     */
    int stmt_start = 0;
    while (stmt_start < count && tokens[stmt_start].type != TOK_KEYWORD) {
        stmt_start++;
    }

    if (stmt_start >= count) {
        strcpy(interp->error_msg, "No statement found");
        return -1;
    }

    /*
     * Statement Dispatch Table
     *
     * Once we know the keyword, we dispatch to the appropriate
     * handler function. This is a classic interpreter pattern.
     *
     * ORIGINAL ASM: GWMAIN.asm used similar dispatch logic with
     * jump tables indexed by keyword token values.
     */
    keyword_t keyword = (keyword_t) tokens[stmt_start].value.data.integer;

    switch (keyword) {
        case KW_PRINT:
            return execute_print(interp, tokens, stmt_start + 1, count);

        case KW_LET:
            return execute_let(interp, tokens, stmt_start + 1, count);

        case KW_IF:
            return execute_if(interp, tokens, stmt_start + 1, count);

        case KW_GOTO:
            return execute_goto(interp, tokens, stmt_start + 1, count);

        case KW_FOR:
            return execute_for(interp, tokens, stmt_start + 1, count);

        case KW_NEXT:
            return execute_next(interp, tokens, stmt_start + 1, count);

        /*
         * GOSUB - Subroutine Call
         *
         * GOSUB transfers control to a subroutine at the specified line
         * number. The current line is pushed onto the call stack so
         * RETURN can come back to the right place.
         *
         * ORIGINAL ASM: GWMAIN.asm had similar GOSUB handling with
         * a call stack to track return addresses.
         */
        case KW_GOSUB: {
            if (stmt_start + 1 >= count || tokens[stmt_start + 1].type != TOK_NUMBER) {
                strcpy(interp->error_msg, "Line number expected after GOSUB");
                return -1;
            }

            int target_line = (int) tokens[stmt_start + 1].value.data.integer;
            program_line_t *target = find_line(interp->program, target_line);
            if (!target) {
                snprintf(interp->error_msg, sizeof(interp->error_msg),
                         "Line %d not found", target_line);
                return -1;
            }

            /* Push return address onto call stack */
            if (interp->call_stack_ptr >= interp->call_stack_size) {
                strcpy(interp->error_msg, "Call stack overflow");
                return -1;
            }
            interp->call_stack[interp->call_stack_ptr++] = interp->current_line;
            interp->current_line = target;
            return 2; /* Line changed - don't advance normally */
        }

        /*
         * RETURN - Return from Subroutine
         *
         * RETURN pops the return address from the call stack and
         * continues execution from the line after the GOSUB.
         */
        case KW_RETURN: {
            if (interp->call_stack_ptr <= 0) {
                strcpy(interp->error_msg, "RETURN without GOSUB");
                return -1;
            }
            interp->current_line = interp->call_stack[--interp->call_stack_ptr];
            return 1; /* Continue normally (will advance to next line) */
        }

        case KW_END:
            return 0; /* Stop execution */

        default:
            snprintf(interp->error_msg, sizeof(interp->error_msg),
                     "Unknown statement: %s", tokens[stmt_start].text);
            return -1;
    }
}

/*
 * run_program - Execute the stored BASIC program
 *
 * This is the main execution loop that runs a BASIC program from start
 * to finish. It manages program flow, handles control statements, and
 * processes errors.
 *
 * ORIGINAL ASM: This corresponds to the main program execution loop in
 * GWMAIN.asm, often called the "NEWSTT" (new statement) loop.
 *

 * 1. Fetch-Execute Cycle: The fundamental loop of program execution
 * 2. Control Flow Handling: How interpreters manage jumps and branches
 * 3. Error Recovery: How to handle errors gracefully during execution
 * 4. Program State Management: Tracking execution state across statements
 *
 * EXECUTION ALGORITHM:
 * 1. Start at first program line
 * 2. Execute current line
 * 3. Based on result:
 *    - Error: Stop and report
 *    - END: Stop normally
 *    - Continue: Advance to next line
 *    - Jump: Current line was changed, continue from there
 * 4. Repeat until program ends or error occurs
 *
 * @param interp: Interpreter with program to execute
 * @return: 0 on success, -1 on error
 */
int run_program(interpreter_t *interp) {
    /* Validate we have a program to run */
    if (!interp->program) {
        strcpy(interp->error_msg, "No program to run");
        return -1;
    }

    /* Initialize execution state */
    interp->running = 1;
    interp->current_line = interp->program; /* Start at first line */

    /*
     * Main Execution Loop
     *
     * This is the heart of the interpreter - the fetch-execute cycle.
     * We repeatedly execute the current line and handle the result.
     *
     *  This pattern is common to all interpreters and
     * virtual machines - fetch next instruction, execute it, handle result.
     */
    while (interp->running && interp->current_line) {
        int result = execute_line(interp, interp->current_line);

        /*
         * Handle Execution Results
         *
         * Different statements can affect program flow in different ways:
         * - PRINT: Just continue to next line
         * - GOTO: Jump to different line
         * - END: Stop execution
         * - Error: Stop with error message
         */
        if (result < 0) {
            /* Error occurred */
            printf("Error in line %d: %s\n",
                   interp->current_line->line_number,
                   interp->error_msg);
            interp->running = 0;
            return -1;
        } else if (result == 0) {
            /* END statement or normal termination */
            interp->running = 0;
            break;
        } else if (result == 1) {
            /* Continue to next line normally */
            if (interp->current_line) {
                interp->current_line = interp->current_line->next;
            }
        } else if (result == 2) {
            /*
             * Line was changed by control flow statement
             *
             * Statements like GOTO, GOSUB, or IF/THEN can change
             * the current execution line. In this case, we don't
             * advance to the next line - we continue from wherever
             * the statement set current_line to.
             */
            /* Don't advance - current_line was already set */
        }
    }

    /* Clean up execution state */
    interp->running = 0;
    return 0;
}