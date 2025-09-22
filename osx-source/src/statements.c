/*
 * =================================================================
 * GW-BASIC C Implementation - Statement Execution
 * =================================================================
 *
 * This file implements the execution logic for BASIC statements.
 * Each BASIC statement (PRINT, FOR, IF, etc.) has its own execution
 * function that implements the statement's semantics.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This module corresponds primarily to GWSTS.asm, which contained:
 * - Statement execution routines for each BASIC keyword
 * - Control flow management (FOR/NEXT, IF/THEN, GOTO)
 * - I/O statement handling (PRINT, INPUT)
 * - Variable assignment (LET)
 *
 * 1. Language Semantics Implementation:
 *    - How programming language constructs are implemented
 *    - Statement vs. expression distinction
 *    - Side effects and state modification
 *
 * 2. Control Flow Mechanisms:
 *    - Unconditional jumps (GOTO)
 *    - Conditional execution (IF/THEN)
 *    - Structured loops (FOR/NEXT)
 *    - Subroutines (GOSUB/RETURN)
 *
 * 3. I/O and Variables:
 *    - Output formatting (PRINT statement)
 *    - Variable assignment with type coercion
 *    - Expression evaluation in statement context
 *
 * BASIC STATEMENT CATEGORIES:
 * - Assignment: LET variable = expression
 * - Output: PRINT expressions and strings
 * - Control: IF/THEN, FOR/NEXT, GOTO, GOSUB/RETURN
 * - Termination: END
 *
 * STATEMENT EXECUTION MODEL:
 * Each statement function:
 * 1. Parses its arguments from token stream
 * 2. Validates syntax and semantics
 * 3. Performs the statement's action
 * 4. Returns execution status (continue, jump, error, end)
 */

#include "gwbasic.h"

/*
 * find_line - Locate a program line by number
 *
 * This utility function searches the program for a line with the
 * specified line number. Used by GOTO, GOSUB, and IF/THEN statements.
 *
 * This is the same function as in interpreter.c,
 * but duplicated here to keep modules more independent. In a larger
 * system, this would be moved to a utilities module.
 */
static program_line_t *find_line(program_line_t *program, int line_number) {
    program_line_t *curr = program;
    while (curr) {
        if (curr->line_number == line_number) {
            return curr;
        }
        if (curr->line_number > line_number) {
            break; /* Passed target - not found */
        }
        curr = curr->next;
    }
    return NULL;
}

/*
 * execute_print - Execute PRINT statement
 *
 * The PRINT statement outputs values to the console. It can print
 * multiple expressions separated by commas or semicolons, with
 * different formatting behavior for each separator.
 *
 * ORIGINAL ASM: This corresponds to the PRINT statement handler
 * in GWSTS.asm and I/O routines in GIO*.asm files.
 *
 * PRINT STATEMENT SYNTAX:
 * PRINT                    - Print blank line
 * PRINT expression         - Print expression and newline
 * PRINT expr1, expr2       - Print with tab separation
 * PRINT expr1; expr2       - Print with no separation
 * PRINT expr1; expr2,      - Mixed separators
 *
 * SEPARATOR SEMANTICS:
 * - Comma (,): Insert tab character between values
 * - Semicolon (;): No separation between values
 * - End of statement: Print newline (unless last separator was ;)
 *
 * - Statement parsing with multiple expressions
 * - Delimiter handling and formatting
 * - Expression evaluation in statement context
 * - Output formatting control
 *
 * @param interp: Interpreter state
 * @param tokens: Token array starting after PRINT keyword
 * @param start: Start of arguments
 * @param end: End of arguments
 * @return: 1 to continue execution
 */
int execute_print(interpreter_t *interp, token_t *tokens, int start, int end) {
    /* Empty PRINT statement - just print newline */
    if (start >= end) {
        printf("\n");
        return 1;
    }

    int pos = start;
    bool need_newline = true; /* Track if we need final newline */

    /*
     * Parse Print List
     *
     * PRINT statements can have multiple expressions separated
     * by commas or semicolons. We parse each expression and
     * its separator, handling the formatting appropriately.
     */
    while (pos < end) {
        /*
         * Find Expression Boundaries
         *
         * We need to find where the current expression ends,
         * which is at a comma or semicolon that's not inside
         * parentheses. This respects operator precedence.
         */
        int expr_end = pos;
        int paren_depth = 0;

        while (expr_end < end) {
            if (tokens[expr_end].type == TOK_OPERATOR) {
                if (tokens[expr_end].text[0] == '(') {
                    paren_depth++;
                } else if (tokens[expr_end].text[0] == ')') {
                    paren_depth--;
                }
            } else if (paren_depth == 0 && tokens[expr_end].type == TOK_DELIMITER) {
                if (tokens[expr_end].text[0] == ',' ||
                    tokens[expr_end].text[0] == ';') {
                    break; /* Found separator at top level */
                }
            }
            expr_end++;
        }

        /*
         * Evaluate and Print Expression
         *
         * If we found an expression (pos < expr_end), evaluate
         * it and print the result.
         */
        if (expr_end > pos) {
            value_t val = evaluate_expression(interp, tokens, pos, expr_end);
            print_value(val);
            free_value(&val);
        }

        /*
         * Handle Print Separators
         *
         * The separator determines how the next value will be
         * positioned relative to this one.
         */
        if (expr_end < end && tokens[expr_end].type == TOK_DELIMITER) {
            if (tokens[expr_end].text[0] == ',') {
                /*
                 * Comma Separator: Tab to next print zone
                 *
                 * Traditional BASIC has "print zones" at regular
                 * intervals. We simplify this to just a tab.
                 */
                printf("\t");
                need_newline = true;
            } else if (tokens[expr_end].text[0] == ';') {
                /*
                 * Semicolon Separator: No spacing
                 *
                 * Values are printed with no separation. If the
                 * statement ends with a semicolon, no newline
                 * is printed (cursor stays on same line).
                 */
                need_newline = (expr_end < end - 1); /* No newline if last */
            }
            pos = expr_end + 1; /* Move past separator */
        } else {
            break; /* No more separators */
        }
    }

    /* Print final newline unless suppressed by trailing semicolon */
    if (need_newline) {
        printf("\n");
    }

    return 1; /* Continue execution */
}

/*
 * execute_let - Handle LET statement (variable assignment)
 *
 * Implements variable assignment in BASIC. The LET statement assigns
 * a value to a variable, creating the variable if it doesn't exist.
 *
 * SYNTAX: LET variable = expression
 * Examples: LET A = 5
 *          LET NAME$ = "Hello"
 *          LET X = Y + Z * 2
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This corresponds to the LET statement handler in GWSTS.asm, which
 * parsed variable names and called the expression evaluator before
 * storing the result in the variable table.
 *
 * 1. Token parsing and validation
 * 2. Expression evaluation and type handling
 * 3. Variable creation and update
 * 4. Error handling with meaningful messages
 *
 * ALGORITHM:
 * 1. Validate input tokens (must have variable name and expression)
 * 2. Find the assignment operator (=)
 * 3. Extract variable name from left side
 * 4. Evaluate expression on right side
 * 5. Store result in variable (creating if necessary)
 *
 * ASM-TO-C EVOLUTION:
 * - ASM: Manual token scanning with offset arithmetic
 * - C: Structured token array with bounds checking
 * - ASM: Direct memory manipulation for variables
 * - C: Function calls with type safety (set_variable_value)
 *
 * @param interp: Interpreter state containing variables and error handling
 * @param tokens: Array of tokens representing the LET statement
 * @param start: Start index in token array (after LET keyword)
 * @param end: End index in token array
 * @return: 1 on success, -1 on error
 */
int execute_let(interpreter_t *interp, token_t *tokens, int start, int end) {
    if (start >= end) {
        strcpy(interp->error_msg, "Variable name expected");
        return -1;
    }

    /* Find the assignment operator */
    int equals_pos = -1;
    for (int i = start; i < end; i++) {
        if (tokens[i].type == TOK_OPERATOR && tokens[i].text[0] == '=') {
            equals_pos = i;
            break;
        }
    }

    if (equals_pos == -1) {
        strcpy(interp->error_msg, "Assignment operator '=' expected");
        return -1;
    }

    if (equals_pos == start) {
        strcpy(interp->error_msg, "Variable name expected before '='");
        return -1;
    }

    /* Get variable name */
    if (tokens[start].type != TOK_IDENTIFIER) {
        strcpy(interp->error_msg, "Variable name expected");
        return -1;
    }

    char *var_name = tokens[start].text;

    /* Evaluate the expression on the right side */
    value_t value = evaluate_expression(interp, tokens, equals_pos + 1, end);
    set_variable_value(interp, var_name, value);

    return 1;
}

/*
 * execute_if - Handle IF/THEN conditional statement
 *
 * Implements conditional execution in BASIC. Evaluates a boolean
 * expression and executes the THEN clause if true.
 *
 * SYNTAX: IF condition THEN statement_or_line_number
 * Examples: IF X > 5 THEN PRINT "Large"
 *          IF A = B THEN 100
 *          IF NAME$ = "TEST" THEN X = Y + 1
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This corresponds to the IF statement handler in GWSTS.asm, which
 * evaluated boolean expressions and performed conditional jumps
 * using the 8086's conditional jump instructions (JZ, JNZ, etc.).
 *
 * 1. Boolean expression evaluation
 * 2. Conditional control flow
 * 3. GOTO vs. statement execution
 * 4. Type conversion (any value can be tested for "truthiness")
 *
 * ALGORITHM:
 * 1. Find the THEN keyword to separate condition from action
 * 2. Evaluate the condition expression as a boolean
 * 3. If true:
 *    - If THEN is followed by a number, treat as line number (GOTO)
 *    - Otherwise, execute the statement(s) after THEN
 * 4. If false, continue to next statement
 *
 * ASM-TO-C EVOLUTION:
 * - ASM: Used processor flags and conditional jumps (JZ, JNZ)
 * - C: Uses structured if/else with explicit boolean conversion
 * - ASM: Manual expression evaluation and flag testing
 * - C: Function calls for expression evaluation and type conversion
 *
 * MEMORY MANAGEMENT NOTE:
 * The condition value is properly freed after evaluation to prevent
 * memory leaks, demonstrating safe temporary value handling.
 *
 * @param interp: Interpreter state with program and current position
 * @param tokens: Array of tokens representing the IF statement
 * @param start: Start index (after IF keyword)
 * @param end: End index in token array
 * @return: 1 to continue, 2 if line changed (GOTO), -1 on error
 */
int execute_if(interpreter_t *interp, token_t *tokens, int start, int end) {
    /* Find THEN keyword */
    int then_pos = -1;
    for (int i = start; i < end; i++) {
        if (tokens[i].type == TOK_KEYWORD &&
            tokens[i].value.data.integer == KW_THEN) {
            then_pos = i;
            break;
        }
    }

    if (then_pos == -1) {
        strcpy(interp->error_msg, "THEN expected in IF statement");
        return -1;
    }

    /* Evaluate condition */
    value_t condition = evaluate_expression(interp, tokens, start, then_pos);
    bool is_true = value_to_bool(condition);
    free_value(&condition);

    if (is_true) {
        /* Execute the THEN part */
        if (then_pos + 1 < end) {
            /* Check if it's a line number (GOTO) */
            if (tokens[then_pos + 1].type == TOK_NUMBER) {
                int target_line = (int) tokens[then_pos + 1].value.data.integer;
                program_line_t *target = find_line(interp->program, target_line);
                if (target) {
                    interp->current_line = target;
                    return 2; /* Line changed */
                } else {
                    snprintf(interp->error_msg, sizeof(interp->error_msg),
                             "Line %d not found", target_line);
                    return -1;
                }
            } else {
                /* Execute statements after THEN */
                /* For now, just handle simple cases */
                return 1;
            }
        }
    }

    return 1;
}

/*
 * execute_goto - Handle GOTO statement (unconditional jump)
 *
 * Implements unconditional program flow transfer to a specified line number.
 * This is one of the most fundamental control flow statements in BASIC.
 *
 * SYNTAX: GOTO line_number
 * Examples: GOTO 100
 *          GOTO 10
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This directly corresponds to the JMP instruction in x86 assembly.
 * In GWSTS.asm, GOTO was implemented as a direct jump to the target
 * line's memory address after looking up the line in the line table.
 *
 * 1. Unconditional control flow transfer
 * 2. Line number resolution and validation
 * 3. Program counter manipulation
 * 4. Error handling for invalid targets
 *
 * ALGORITHM:
 * 1. Validate that a line number is provided
 * 2. Extract the target line number from tokens
 * 3. Search the program for the target line
 * 4. Update the interpreter's current line pointer
 * 5. Return special code (2) to indicate line change
 *
 * ASM-TO-C EVOLUTION:
 * - ASM: Direct memory address calculation and jump (JMP instruction)
 * - C: Pointer manipulation with structured program representation
 * - ASM: Line table lookup with manual offset calculation
 * - C: Function call (find_line) with structured search
 *
 * CONTROL FLOW IMPLICATIONS:
 * The return value of 2 signals to the interpreter that the current
 * execution position has changed and normal sequential execution
 * should be bypassed.
 *
 * @param interp: Interpreter state with program and execution context
 * @param tokens: Array of tokens (should contain line number)
 * @param start: Start index (after GOTO keyword)
 * @param end: End index in token array
 * @return: 2 if line changed successfully, -1 on error
 */
int execute_goto(interpreter_t *interp, token_t *tokens, int start, int end) {
    if (start >= end || tokens[start].type != TOK_NUMBER) {
        strcpy(interp->error_msg, "Line number expected after GOTO");
        return -1;
    }

    int target_line = (int) tokens[start].value.data.integer;
    program_line_t *target = find_line(interp->program, target_line);
    if (!target) {
        snprintf(interp->error_msg, sizeof(interp->error_msg),
                 "Line %d not found", target_line);
        return -1;
    }

    interp->current_line = target;
    return 2; /* Line changed */
}

/*
 * execute_for - Handle FOR loop initialization
 *
 * Implements the FOR loop statement, which provides iteration control
 * in BASIC. Sets up the loop variable, bounds, and step value, then
 * pushes the loop state onto the FOR stack for NEXT statement processing.
 *
 * SYNTAX: FOR variable = start_value TO end_value [STEP increment]
 * Examples: FOR I = 1 TO 10
 *          FOR J = 0 TO 100 STEP 5
 *          FOR K = 10 TO 1 STEP -1
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This corresponds to the FOR loop setup routines in GWSTS.asm, which
 * managed a similar stack structure for nested loops and handled
 * variable initialization and boundary setup.
 *
 * 1. Loop initialization and bounds checking
 * 2. Stack-based control structure management
 * 3. Variable scope and lifetime
 * 4. Memory management with deep copying
 * 5. Expression evaluation in different contexts
 *
 * ALGORITHM:
 * 1. Parse FOR statement syntax: variable = start TO end [STEP step]
 * 2. Evaluate start, end, and step expressions
 * 3. Initialize loop variable with start value
 * 4. Push loop state onto FOR stack (with deep-copied values)
 * 5. Set up for NEXT statement processing
 *
 * ASM-TO-C EVOLUTION:
 * - ASM: Manual stack management with direct memory manipulation
 * - C: Structured stack with automatic bounds checking
 * - ASM: Raw memory allocation for loop variables
 * - C: Structured variable system with type safety
 *
 * CRITICAL MEMORY MANAGEMENT:
 * Uses copy_value() for limit and step to ensure the FOR stack owns
 * independent copies, preventing double-free errors when loops exit.
 * This demonstrates proper resource ownership in C.
 *
 * @param interp: Interpreter state with FOR stack and variables
 * @param tokens: Tokens representing the FOR statement
 * @param start: Start index (after FOR keyword)
 * @param end: End index in token array
 * @return: 1 on success, -1 on error
 */
int execute_for(interpreter_t *interp, token_t *tokens, int start, int end) {
    /* FOR variable = start TO end [STEP step] */
    if (start >= end || tokens[start].type != TOK_IDENTIFIER) {
        strcpy(interp->error_msg, "Variable name expected after FOR");
        return -1;
    }

    char *var_name = tokens[start].text;

    /* Find = sign */
    int equals_pos = -1;
    int to_pos = -1;
    int step_pos = -1;

    for (int i = start + 1; i < end; i++) {
        if (tokens[i].type == TOK_OPERATOR && tokens[i].text[0] == '=' && equals_pos == -1) {
            equals_pos = i;
        } else if (tokens[i].type == TOK_KEYWORD && tokens[i].value.data.integer == KW_TO) {
            to_pos = i;
        } else if (tokens[i].type == TOK_KEYWORD && tokens[i].value.data.integer == KW_STEP) {
            step_pos = i;
            break;
        }
    }

    if (equals_pos == -1 || to_pos == -1) {
        strcpy(interp->error_msg, "FOR syntax: FOR var = start TO end [STEP step]");
        return -1;
    }

    /* Evaluate start value */
    value_t start_val = evaluate_expression(interp, tokens, equals_pos + 1, to_pos);
    set_variable_value(interp, var_name, start_val);

    /* Evaluate end value */
    int limit_end = (step_pos != -1) ? step_pos : end;
    value_t limit_val = evaluate_expression(interp, tokens, to_pos + 1, limit_end);

    /* Evaluate step value (default 1) */
    value_t step_val = create_integer(1);
    if (step_pos != -1 && step_pos + 1 < end) {
        free_value(&step_val);
        step_val = evaluate_expression(interp, tokens, step_pos + 1, end);
    }

    /* Push onto FOR stack */
    if (interp->for_stack_ptr >= interp->for_stack_size) {
        strcpy(interp->error_msg, "FOR stack overflow");
        free_value(&start_val);
        free_value(&limit_val);
        free_value(&step_val);
        return -1;
    }

    /* Find the variable */
    variable_t *var = interp->variables;
    while (var && strcasecmp(var->name, var_name) != 0) {
        var = var->next;
    }

    /*
     * Store FOR Loop State on Stack
     *
     * MEMORY MANAGEMENT CRITICAL SECTION:
     * We use copy_value() for limit and step to ensure the FOR stack
     * owns independent copies of these values. This prevents double-free
     * errors when the loop exits and both the original values and the
     * stack copies are freed.
     *
     * ORIGINAL ASM EQUIVALENT:
     * GWSTS.asm had similar stack management for FOR loops, storing
     * loop variables, limits, and return addresses in a stack structure.
     */
    interp->for_stack[interp->for_stack_ptr].var = var;
    interp->for_stack[interp->for_stack_ptr].limit = copy_value(limit_val); /* Deep copy for safety */
    interp->for_stack[interp->for_stack_ptr].step = copy_value(step_val); /* Deep copy for safety */
    interp->for_stack[interp->for_stack_ptr].next_line = interp->current_line->next;
    interp->for_stack_ptr++;

    /* Clean up original temporary values (stack now owns copies) */
    free_value(&start_val);
    free_value(&limit_val);
    free_value(&step_val);
    return 1;
}

/*
 * execute_next - Handle NEXT statement (FOR loop iteration and termination)
 *
 * Implements the NEXT statement which handles FOR loop iteration.
 * Increments the loop variable, checks termination conditions, and
 * either continues the loop or exits and cleans up the FOR stack.
 *
 * SYNTAX: NEXT [variable]
 * Examples: NEXT I
 *          NEXT
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This corresponds to the NEXT statement handler in GWSTS.asm, which
 * performed loop variable arithmetic, boundary checking, and stack
 * management for nested FOR loops.
 *
 * 1. Loop iteration and termination logic
 * 2. Stack-based control structure management
 * 3. Variable arithmetic and comparison
 * 4. Memory cleanup and resource management
 * 5. Control flow manipulation (jumping back to loop body)
 *
 * ALGORITHM:
 * 1. Validate that there's an active FOR loop on the stack
 * 2. Get the current loop state (variable, limit, step)
 * 3. Increment the loop variable by the step value
 * 4. Compare variable with limit (considering step direction)
 * 5. If loop continues: jump back to line after FOR
 * 6. If loop exits: clean up stack entry and continue
 *
 * ASM-TO-C EVOLUTION:
 * - ASM: Direct register arithmetic and flag testing (INC, CMP, JL/JG)
 * - C: Function calls for arithmetic and structured comparison
 * - ASM: Manual stack pointer manipulation
 * - C: Structured stack with bounds checking
 *
 * CRITICAL MEMORY MANAGEMENT:
 * When loops exit, this function properly frees the copied limit and
 * step values, clears all pointers, and decrements the stack pointer.
 * This demonstrates systematic resource cleanup in C.
 *
 * @param interp: Interpreter state with FOR stack and variables
 * @param tokens: Tokens (currently unused, for future NEXT variable naming)
 * @param start: Start index (unused)
 * @param end: End index (unused)
 * @return: 1 to continue, 2 if jumping back to loop, -1 on error
 */
int execute_next(interpreter_t *interp, token_t *tokens, int start, int end) {
    (void) tokens; /* Unused for now - future: validate NEXT variable name */
    (void) start;
    (void) end;

    if (interp->for_stack_ptr <= 0) {
        strcpy(interp->error_msg, "NEXT without FOR");
        return -1;
    }

    /* Get current FOR loop */
    int loop_idx = interp->for_stack_ptr - 1;
    variable_t *var = interp->for_stack[loop_idx].var;
    value_t limit = interp->for_stack[loop_idx].limit;
    value_t step = interp->for_stack[loop_idx].step;

    if (!var) {
        strcpy(interp->error_msg, "FOR variable not found");
        return -1;
    }

    /* Increment variable */
    value_t new_val = value_add(var->value, step);
    free_value(&var->value);
    var->value = new_val;

    /* Check if loop should continue */
    int cmp = value_compare(var->value, limit);
    bool continue_loop;

    double step_val = value_to_double(step);
    if (step_val > 0) {
        continue_loop = (cmp <= 0);
    } else {
        continue_loop = (cmp >= 0);
    }

    if (continue_loop) {
        /* Go back to the line after FOR */
        interp->current_line = interp->for_stack[loop_idx].next_line;
        return 2; /* Line changed */
    } else {
        /*
         * Exit FOR Loop - Clean Up Stack Entry
         *
         * MEMORY MANAGEMENT:
         * When a FOR loop completes, we must carefully clean up the stack entry
         * to prevent memory leaks and dangling pointers. This demonstrates
         * proper resource management in C.
         *
         * STEP-BY-STEP CLEANUP:
         * 1. Free the copied limit and step values (they own their own memory)
         * 2. Clear all pointers to prevent accidental reuse
         * 3. Decrement stack pointer to "pop" the entry
         *
         * ORIGINAL ASM EQUIVALENT:
         * GWSTS.asm had similar cleanup routines when FOR loops terminated,
         * managing the loop stack and variable states.
         */
        free_value(&interp->for_stack[loop_idx].limit); /* Free limit copy */
        free_value(&interp->for_stack[loop_idx].step); /* Free step copy */

        /* Clear the freed values to prevent accidental reuse */
        interp->for_stack[loop_idx].limit.type = TYPE_INTEGER;
        interp->for_stack[loop_idx].limit.data.integer = 0;
        interp->for_stack[loop_idx].step.type = TYPE_INTEGER;
        interp->for_stack[loop_idx].step.data.integer = 0;
        interp->for_stack[loop_idx].var = NULL;
        interp->for_stack[loop_idx].next_line = NULL;

        interp->for_stack_ptr--; /* Pop the stack entry */
        return 1;
    }
}
