/*
 * =================================================================
 * GW-BASIC C Implementation - Expression Evaluator
 * =================================================================
 *
 * This file implements the expression evaluation engine for BASIC.
 * It handles mathematical expressions, logical comparisons, string
 * operations, and variable lookups using operator precedence parsing.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This module corresponds primarily to GWEVAL.asm, which contained:
 * - Expression evaluation routines (FRMEVL)
 * - Operator precedence handling
 * - Type conversion and coercion
 * - Variable lookup and storage
 * - Mathematical operation dispatch
 *
 * 1. Expression Evaluation Algorithms:
 *    - Operator precedence parsing (recursive descent)
 *    - Parentheses handling for grouping
 *    - Left-to-right evaluation with precedence rules
 *    - Type coercion and automatic conversions
 *
 * 2. Operator Precedence (highest to lowest):
 *    - Parentheses: ( )
 *    - Exponentiation: ^
 *    - Multiplication/Division: *, /
 *    - Addition/Subtraction: +, -
 *    - Comparison: =, <, >, <=, >=, <>
 *
 * 3. Type System Implementation:
 *    - Dynamic typing with automatic coercion
 *    - String concatenation vs. numeric addition
 *    - Boolean results as integers (-1 = true, 0 = false)
 *    - Variable storage and retrieval
 *
 * EXPRESSION EXAMPLES:
 * - Arithmetic: 2 + 3 * 4 → 14 (precedence: 3*4 first, then +2)
 * - Parentheses: (2 + 3) * 4 → 20 (grouping overrides precedence)
 * - Comparison: X > 5 → -1 or 0 (true/false as integers)
 * - String: "Hello" + " World" → "Hello World" (concatenation)
 * - Variables: A + B → looks up A and B, adds their values
 *
 * ALGORITHM OVERVIEW:
 * The evaluator uses a recursive descent parser that respects operator
 * precedence. It builds an implicit parse tree by finding the lowest
 * precedence operator and recursively evaluating its operands.
 */

#include "gwbasic.h"

/*
 * find_matching_paren - Find closing parenthesis
 *
 * Given a position of an opening parenthesis, finds the corresponding
 * closing parenthesis, accounting for nested parentheses.
 *
 * ALGORITHM:
 * 1. Start with paren_count = 1 (for the opening paren)
 * 2. Scan forward, incrementing for '(' and decrementing for ')'
 * 3. When count reaches 0, we've found the matching close paren
 *
 *  This is a classic stack-like algorithm using a counter
 * instead of an actual stack. It's fundamental to parsing nested structures.
 *
 * @param tokens: Token array to search
 * @param start: Position of opening parenthesis
 * @param end: End of token range
 * @return: Position of matching close paren, or -1 if not found
 */
static int find_matching_paren(token_t *tokens, int start, int end) {
    /* Validate we're starting at an opening parenthesis */
    if (start >= end || tokens[start].type != TOK_OPERATOR ||
        tokens[start].text[0] != '(') {
        return -1;
    }

    /* Count nested parentheses */
    int paren_count = 1; /* Start with 1 for the opening paren */
    for (int i = start + 1; i < end; i++) {
        if (tokens[i].type == TOK_OPERATOR) {
            if (tokens[i].text[0] == '(') {
                paren_count++; /* Found nested opening paren */
            } else if (tokens[i].text[0] == ')') {
                paren_count--; /* Found closing paren */
                if (paren_count == 0) {
                    return i; /* Found the matching one */
                }
            }
        }
    }
    return -1; /* No matching parenthesis found */
}

/*
 * get_operator_precedence - Return operator precedence level
 *
 * Defines the precedence hierarchy for BASIC operators. Higher numbers
 * mean higher precedence (evaluated first).
 *
 * PRECEDENCE LEVELS (BASIC standard):
 * 4: Exponentiation (^) - highest precedence
 * 3: Multiplication (*), Division (/)
 * 2: Addition (+), Subtraction (-)
 * 1: Comparison (=, <, >) - lowest precedence
 * 0: Unknown operators
 *
 *  This precedence matches mathematical conventions
 * and most programming languages. Exponentiation is right-associative
 * in mathematics (2^3^2 = 2^(3^2) = 2^9 = 512), but our simple
 * left-to-right parser makes it left-associative.
 *
 * @param op: Operator character
 * @return: Precedence level (higher = evaluated first)
 */
static int get_operator_precedence(char op) {
    switch (op) {
        case '^': return 4; /* Exponentiation */
        case '*':
        case '/': return 3; /* Multiplication, Division */
        case '+':
        case '-': return 2; /* Addition, Subtraction */
        case '=':
        case '<':
        case '>': return 1; /* Comparison */
        default: return 0; /* Unknown operator */
    }
}

/*
 * find_lowest_precedence_op - Find operator with lowest precedence
 *
 * This is the key function for operator precedence parsing. It finds
 * the operator with the lowest precedence that is not inside parentheses.
 * This operator will be evaluated last, making it the "root" of the
 * expression tree.
 *
 * ALGORITHM:
 * 1. Scan tokens from left to right
 * 2. Track parentheses depth (ignore operators inside parens)
 * 3. Find operator with lowest precedence at paren depth 0
 * 4. If tied precedence, choose rightmost (left-to-right evaluation)
 *
 * EXAMPLE: "2 + 3 * 4"
 * - * has precedence 3, + has precedence 2
 * - + is lower precedence, so it's the root operator
 * - This gives us: 2 + (3 * 4) = 2 + 12 = 14
 *
 *  This implements the classic "operator precedence parsing"
 * algorithm, also known as "precedence climbing." It's simpler than
 * building an explicit parse tree but achieves the same result.
 *
 * @param tokens: Token array to search
 * @param start: Start of expression range
 * @param end: End of expression range
 * @return: Position of lowest precedence operator, or -1 if none found
 */
static int find_lowest_precedence_op(token_t *tokens, int start, int end) {
    int min_prec = 999; /* Track lowest precedence found */
    int op_pos = -1; /* Position of lowest precedence operator */
    int paren_depth = 0; /* Track parentheses nesting */

    /* Scan tokens from left to right */
    for (int i = start; i < end; i++) {
        if (tokens[i].type == TOK_OPERATOR) {
            char op = tokens[i].text[0];

            if (op == '(') {
                paren_depth++; /* Entering nested expression */
            } else if (op == ')') {
                paren_depth--; /* Leaving nested expression */
            } else if (paren_depth == 0) {
                /*
                 * Only consider operators at the top level
                 * (not inside parentheses)
                 */
                int prec = get_operator_precedence(op);
                if (prec > 0 && prec <= min_prec) {
                    min_prec = prec;
                    op_pos = i; /* Remember this position */
                }
            }
        }
    }

    return op_pos;
}

/*
 * evaluate_expression - Main expression evaluation function
 *
 * This is the heart of the expression evaluator. It uses recursive descent
 * parsing with operator precedence to evaluate mathematical and logical
 * expressions correctly.
 *
 * ALGORITHM (Recursive Descent with Precedence):
 * 1. Handle base cases (empty, single token)
 * 2. Handle parentheses (recursive call on contents)
 * 3. Find operator with lowest precedence (will be evaluated last)
 * 4. Recursively evaluate left and right operands
 * 5. Apply the operator to the operands
 * 6. Return the result
 *
 * ORIGINAL ASM: This corresponds to the FRMEVL routine in GWEVAL.asm,
 * which was the main expression evaluation entry point.
 *

 * - Recursive descent parsing
 * - Operator precedence handling
 * - Type coercion (automatic conversions)
 * - Short-circuit evaluation (could be added)
 *
 * EXAMPLES:
 * - "2 + 3 * 4" → 2 + (3 * 4) → 2 + 12 → 14
 * - "(2 + 3) * 4" → (5) * 4 → 20
 * - "X > 5" → look up X, compare to 5, return -1 or 0
 * - "A$ + B$" → string concatenation
 *
 * @param interp: Interpreter state (for variable lookup)
 * @param tokens: Array of tokens representing the expression
 * @param start: Start index in token array
 * @param end: End index in token array (exclusive)
 * @return: Computed value of the expression
 */
value_t evaluate_expression(interpreter_t *interp, token_t *tokens, int start, int end) {
    /*
     * Normalize Expression Boundaries
     *
     * Skip any whitespace delimiters at the beginning and end.
     * This handles cases where extra spaces appear in expressions.
     */
    while (start < end && tokens[start].type == TOK_DELIMITER &&
           tokens[start].text[0] == ' ') {
        start++;
    }
    while (end > start && tokens[end - 1].type == TOK_DELIMITER &&
           tokens[end - 1].text[0] == ' ') {
        end--;
    }

    /* Base Case: Empty Expression */
    if (start >= end) {
        return create_integer(0); /* Default to zero */
    }

    /*
     * Base Case: Single Token
     *
     * If the expression is just one token, evaluate it directly:
     * - Numbers: return their value
     * - Strings: return their value
     * - Variables: look up their current value
     */
    if (end - start == 1) {
        token_t *tok = &tokens[start];

        switch (tok->type) {
            case TOK_NUMBER:
                return tok->value; /* Literal number */
            case TOK_STRING:
                return tok->value; /* Literal string */
            case TOK_IDENTIFIER:
                return get_variable_value(interp, tok->text); /* Variable lookup */
            default:
                return create_integer(0); /* Unknown token type */
        }
    }

    /*
     * Handle Parentheses
     *
     * If the entire expression is wrapped in parentheses,
     * evaluate the contents recursively. This implements
     * the highest precedence rule: parentheses override
     * all other precedence.
     */
    if (tokens[start].type == TOK_OPERATOR && tokens[start].text[0] == '(') {
        int close_paren = find_matching_paren(tokens, start, end);
        if (close_paren == end - 1) {
            /* Entire expression is in parentheses */
            return evaluate_expression(interp, tokens, start + 1, close_paren);
        }
    }

    /*
     * Operator Precedence Parsing
     *
     * Find the operator with the lowest precedence. This operator
     * will be evaluated last (is the "root" of the expression tree).
     */
    int op_pos = find_lowest_precedence_op(tokens, start, end);
    if (op_pos == -1) {
        /* No operator found - try to evaluate as single identifier */
        if (tokens[start].type == TOK_IDENTIFIER) {
            return get_variable_value(interp, tokens[start].text);
        }
        return create_integer(0); /* Couldn't parse expression */
    }

    /*
     * Recursive Evaluation
     *
     * Split the expression at the operator and recursively
     * evaluate the left and right sides. This builds an
     * implicit parse tree through recursion.
     */
    value_t left = evaluate_expression(interp, tokens, start, op_pos);
    value_t right = evaluate_expression(interp, tokens, op_pos + 1, end);

    /*
     * Operator Application
     *
     * Apply the operator to the two operands. Each operator
     * has its own semantic rules for type handling.
     */
    char op = tokens[op_pos].text[0];
    value_t result;

    switch (op) {
        case '+':
            result = value_add(left, right); /* Addition or string concatenation */
            break;
        case '-':
            result = value_subtract(left, right); /* Subtraction */
            break;
        case '*':
            result = value_multiply(left, right); /* Multiplication */
            break;
        case '/':
            result = value_divide(left, right); /* Division */
            break;
        case '=':
            /* Equality comparison: returns -1 (true) or 0 (false) */
            result = create_integer(value_compare(left, right) == 0 ? -1 : 0);
            break;
        case '<':
            /* Less than comparison */
            result = create_integer(value_compare(left, right) < 0 ? -1 : 0);
            break;
        case '>':
            /* Greater than comparison */
            result = create_integer(value_compare(left, right) > 0 ? -1 : 0);
            break;
        default:
            result = create_integer(0); /* Unknown operator */
            break;
    }

    /* Clean up temporary values */
    free_value(&left);
    free_value(&right);
    return result;
}

/*
 * get_variable_value - Look up variable value
 *
 * Searches the variable list for a variable with the given name
 * and returns its current value. If the variable doesn't exist,
 * returns a default value based on the variable's type.
 *
 * ORIGINAL ASM: This corresponds to variable lookup routines in
 * GWDATA.asm that searched the variable hash table.
 *
 * BASIC VARIABLE NAMING:
 * - A, B, X, Y : Simple numeric variables
 * - NAME$      : String variables (end with $)
 * - COUNT%     : Integer variables (end with %)
 * - VALUE#     : Double precision (end with #)
 * - RATE!      : Single precision (end with !)
 *
 * DEFAULT VALUES:
 * - Numeric variables default to 0
 * - String variables default to empty string ""
 *
 *  This demonstrates how interpreters handle
 * automatic variable creation. In BASIC, you don't need to
 * declare variables - they spring into existence when first used.
 *
 * @param interp: Interpreter state containing variable list
 * @param name: Variable name to look up
 * @return: Current value of variable, or default if not found
 */
value_t get_variable_value(interpreter_t *interp, const char *name) {
    /* Search variable list */
    variable_t *var = interp->variables;
    while (var) {
        if (strcasecmp(var->name, name) == 0) {
            return var->value; /* Found it - return current value */
        }
        var = var->next;
    }

    /*
     * Variable Not Found - Return Default Value
     *
     * In BASIC, undefined variables have default values:
     * - String variables (ending in $) default to ""
     * - Numeric variables default to 0
     *
     * This is different from languages like C where undefined
     * variables are compile-time errors.
     */
    if (name[strlen(name) - 1] == '$') {
        return create_string(""); /* String variable default */
    } else {
        return create_integer(0); /* Numeric variable default */
    }
}

/*
 * set_variable_value - Set or create variable with new value
 *
 * Updates an existing variable with a new value, or creates a new
 * variable if it doesn't exist. This implements BASIC's automatic
 * variable creation semantics.
 *
 * ORIGINAL ASM: This corresponds to variable storage routines in
 * GWDATA.asm that managed the variable hash table.
 *
 * VARIABLE STORAGE ALGORITHM:
 * 1. Search for existing variable with same name
 * 2. If found, update its value (freeing old value)
 * 3. If not found, create new variable and add to list
 * 4. New variables are added at the head of the list
 *

 * - Dynamic variable creation (no declaration needed)
 * - Memory management for variable values
 * - Linked list insertion at head (O(1) operation)
 * - Case-insensitive variable names (BASIC standard)
 *
 * EXAMPLES:
 * - A = 5        : Creates numeric variable A with value 5
 * - NAME$ = "Hi" : Creates string variable NAME$ with value "Hi"
 * - A = 10       : Updates existing variable A to 10
 *
 * @param interp: Interpreter state containing variable list
 * @param name: Variable name to set
 * @param value: New value for variable (ownership transferred)
 */
void set_variable_value(interpreter_t *interp, const char *name, value_t value) {
    variable_t *var = interp->variables;

    /*
     * Search for Existing Variable
     *
     * Linear search through the variable list. In a production
     * interpreter, this would be a hash table for O(1) lookup.
     */
    while (var) {
        if (strcasecmp(var->name, name) == 0) {
            /* Found existing variable - update its value */
            free_value(&var->value); /* Free old value */
            var->value = value; /* Store new value */
            return;
        }
        var = var->next;
    }

    /*
     * Create New Variable
     *
     * Variable doesn't exist, so create a new one. We add it
     * at the head of the list for O(1) insertion.
     */
    var = malloc(sizeof(variable_t));
    var->name = strdup(name); /* Copy variable name */
    var->value = value; /* Store value */
    var->dimensions = NULL; /* Not an array (yet) */
    var->dim_count = 0; /* No dimensions */
    var->next = interp->variables; /* Link to existing list */
    interp->variables = var; /* Make this the new head */
}