/*
 * =================================================================
 * GW-BASIC C Implementation - Tokenizer (Lexical Analyzer)
 * =================================================================
 *
 * This file implements the tokenizer (lexical analyzer) for BASIC source code.
 * The tokenizer breaks source code into meaningful tokens (keywords, numbers,
 * strings, operators) that can be processed by the parser and interpreter.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * The original GW-BASIC didn't have a separate tokenizer module, but
 * similar functionality was distributed across several files:
 * - Input processing routines in various I/O modules
 * - Keyword recognition in the statement dispatcher
 * - Number parsing in the mathematical routines
 *
 * 1. Lexical Analysis Theory:
 *    - Converting character stream to token stream
 *    - Recognizing different token types (keywords, literals, operators)
 *    - Handling whitespace and delimiters
 *
 * 2. Finite State Machines:
 *    - The tokenizer implicitly implements state machines for
 *      recognizing different token types
 *
 * 3. Language Design Principles:
 *    - How keywords are reserved words
 *    - Different number formats (integers vs. floating point)
 *    - String literal handling with escape sequences
 *
 * TOKENIZATION PROCESS:
 * 1. Read characters from input
 * 2. Skip whitespace
 * 3. Identify token type from first character(s)
 * 4. Extract complete token
 * 5. Convert to internal representation
 * 6. Repeat until end of input
 */

#include "gwbasic.h"
#include <ctype.h>

/*
 * Keyword Table
 *
 * This table maps keyword tokens to their string representations.
 * The index corresponds to the keyword_t enum values.
 *
 * ORIGINAL ASM: Similar tables existed in the original GW-BASIC,
 * but they were often implemented as packed strings or dispatch tables.
 *
 *  This demonstrates how interpreters recognize reserved
 * words. Keywords are looked up in this table during tokenization.
 */
static const char *keywords[] = {
    [KW_PRINT] = "PRINT",
    [KW_LET] = "LET",
    [KW_IF] = "IF",
    [KW_THEN] = "THEN",
    [KW_ELSE] = "ELSE",
    [KW_FOR] = "FOR",
    [KW_TO] = "TO",
    [KW_STEP] = "STEP",
    [KW_NEXT] = "NEXT",
    [KW_GOTO] = "GOTO",
    [KW_GOSUB] = "GOSUB",
    [KW_RETURN] = "RETURN",
    [KW_END] = "END",
    [KW_RUN] = "RUN",
    [KW_LIST] = "LIST",
    [KW_NEW] = "NEW",
    [KW_LOAD] = "LOAD",
    [KW_SAVE] = "SAVE",
    [KW_INPUT] = "INPUT",
    [KW_DIM] = "DIM",
    [KW_DATA] = "DATA",
    [KW_READ] = "READ",
    [KW_RESTORE] = "RESTORE"
};

/*
 * get_keyword - Look up a keyword by its text
 *
 * Searches the keyword table to see if the given text is a reserved word.
 * Uses case-insensitive comparison since BASIC is case-insensitive.
 *
 *  This shows how interpreters distinguish between
 * keywords and identifiers. The same character sequence "print"
 * could be a keyword or a variable name depending on context.
 *
 * @param text: String to look up
 * @return: Keyword token if found, 0 if not a keyword
 */
keyword_t get_keyword(const char *text) {
    /* Linear search through keyword table */
    for (int i = 1; i < (int) (sizeof(keywords) / sizeof(keywords[0])); i++) {
        if (keywords[i] && strcasecmp(text, keywords[i]) == 0) {
            return (keyword_t) i;
        }
    }
    return 0; /* Not a keyword */
}

/*
 * Character Classification Functions
 *
 * These helper functions classify characters into different categories
 * for the tokenizer. This makes the main tokenization logic cleaner.
 *
 *  These functions implement character classes, which
 * are fundamental to lexical analysis. Different character classes
 * trigger different tokenization paths.
 */

/*
 * is_operator_char - Check if character is an operator
 *
 * BASIC operators include arithmetic (+, -, *, /), comparison (=, <, >),
 * parentheses for grouping, and exponentiation (^).
 */
static int is_operator_char(char c) {
    return strchr("+-*/=<>()^", c) != NULL;
}

/*
 * is_delimiter - Check if character is a delimiter
 *
 * Delimiters separate tokens or have special meaning:
 * - Comma: separates arguments in PRINT, function calls
 * - Semicolon: separates items in PRINT (no newline)
 * - Colon: separates statements on same line
 * - Quote: starts/ends string literals
 */
static int is_delimiter(char c) {
    return strchr(",;:\"", c) != NULL;
}

/*
 * Token Extraction Functions
 *
 * These functions extract specific types of tokens from the input stream.
 * Each function advances the position pointer as it consumes characters.
 *
 *  These functions implement mini-parsers for different
 * token types. Each has its own rules for what constitutes a valid token.
 */

/*
 * extract_string - Extract a string literal
 *
 * String literals in BASIC are enclosed in double quotes.
 * This function extracts the content between quotes.
 *
 * ALGORITHM:
 * 1. Verify we're at a quote character
 * 2. Skip opening quote
 * 3. Collect characters until closing quote
 * 4. Skip closing quote
 * 5. Return extracted string
 *
 * @param input: Source code being tokenized
 * @param pos: Current position (updated as characters are consumed)
 * @return: Allocated string with content, or NULL on error
 */
static char *extract_string(const char *input, int *pos) {
    int start = *pos;
    int len = strlen(input);

    /* Must start with quote */
    if (input[*pos] != '"') return NULL;

    (*pos)++; /* Skip opening quote */
    start = *pos; /* Remember start of string content */

    /* Find closing quote */
    while (*pos < len && input[*pos] != '"') {
        (*pos)++;
    }

    /* Check for unterminated string */
    if (*pos >= len) {
        return NULL; /* Syntax error - unterminated string */
    }

    /* Extract string content */
    int str_len = *pos - start;
    char *result = malloc(str_len + 1);
    strncpy(result, input + start, str_len);
    result[str_len] = '\0';

    (*pos)++; /* Skip closing quote */
    return result;
}

/*
 * extract_number - Extract a numeric literal
 *
 * Numbers in BASIC can be integers (123) or floating point (3.14).
 * This function extracts digits and decimal points to form numbers.
 *
 * SUPPORTED FORMATS:
 * - Integers: 123, 0, 999
 * - Floating point: 3.14, .5, 123.
 * - Scientific notation: TODO (not implemented yet)
 *
 *  This shows a simple number recognizer. A production
 * tokenizer would handle more cases like scientific notation (1.5E10),
 * negative numbers, hex numbers, etc.
 *
 * @param input: Source code being tokenized
 * @param pos: Current position (updated as characters are consumed)
 * @return: Allocated string containing the number
 */
static char *extract_number(const char *input, int *pos) {
    int start = *pos;
    int len = strlen(input);

    /* Collect digits and decimal points */
    while (*pos < len && (isdigit(input[*pos]) || input[*pos] == '.')) {
        (*pos)++;
    }

    /* Extract the number string */
    int num_len = *pos - start;
    char *result = malloc(num_len + 1);
    strncpy(result, input + start, num_len);
    result[num_len] = '\0';

    return result;
}

/*
 * extract_identifier - Extract variable names and keywords
 *
 * Identifiers in BASIC are variable names, function names, or keywords.
 * They start with a letter and can contain letters, digits, and certain
 * special characters that indicate type.
 *
 * BASIC TYPE SUFFIXES:
 * - $ : String variables (NAME$)
 * - % : Integer variables (COUNT%)
 * - ! : Single precision (default, usually omitted)
 * - # : Double precision (BIGNUM#)
 *
 * EXAMPLES:
 * - A, B, X, Y (simple variables)
 * - NAME$, TITLE$ (string variables)
 * - COUNT%, INDEX% (integer variables)
 * - PRINT, FOR, IF (keywords)
 *
 * @param input: Source code being tokenized
 * @param pos: Current position (updated as characters are consumed)
 * @return: Allocated string containing the identifier
 */
static char *extract_identifier(const char *input, int *pos) {
    int start = *pos;
    int len = strlen(input);

    /* Collect identifier characters */
    while (*pos < len && (isalnum(input[*pos]) ||
                          input[*pos] == '_' || /* Underscore allowed */
                          input[*pos] == '$' || /* String type suffix */
                          input[*pos] == '%')) {
        /* Integer type suffix */
        (*pos)++;
    }

    /* Extract the identifier string */
    int id_len = *pos - start;
    char *result = malloc(id_len + 1);
    strncpy(result, input + start, id_len);
    result[id_len] = '\0';

    return result;
}

/*
 * tokenize - Main tokenization function
 *
 * This is the main entry point for lexical analysis. It converts a line
 * of BASIC source code into an array of tokens that can be processed
 * by the parser and interpreter.
 *
 * ALGORITHM:
 * 1. Initialize token array with initial capacity
 * 2. Scan through input character by character
 * 3. Skip whitespace
 * 4. Identify token type from first character
 * 5. Extract complete token using appropriate extraction function
 * 6. Create token structure with type and value
 * 7. Add to token array, expanding if necessary
 * 8. Repeat until end of input
 *

 * 1. Dynamic Array Management: The token array grows as needed
 * 2. Character-by-Character Processing: Classic lexer approach
 * 3. Lookahead: Using first character to determine token type
 * 4. Memory Management: Proper allocation and cleanup
 *
 * @param line: BASIC source code line to tokenize
 * @param token_count: Returns number of tokens created
 * @return: Array of tokens, or NULL if empty input
 */
token_t *tokenize(const char *line, int *token_count) {
    *token_count = 0;
    if (!line || strlen(line) == 0) return NULL;

    /* Initialize dynamic token array */
    int capacity = 64; /* Initial capacity */
    token_t *tokens = malloc(sizeof(token_t) * capacity);
    int len = strlen(line);
    int pos = 0;

    /*
     * Main Tokenization Loop
     *
     * Process characters from left to right, building tokens.
     * This is the classic approach used by most lexical analyzers.
     */
    while (pos < len) {
        /* Skip whitespace (spaces, tabs) */
        while (pos < len && isspace(line[pos])) {
            pos++;
        }

        if (pos >= len) break; /* End of input */

        /* Expand token array if needed */
        if (*token_count >= capacity) {
            capacity *= 2;
            tokens = realloc(tokens, sizeof(token_t) * capacity);
        }

        /* Create new token */
        token_t *tok = &tokens[*token_count];
        tok->line_num = 0; /* Will be set by parser */

        /*
         * Token Type Recognition
         *
         * Based on the first character, we determine what type of token
         * this is and extract it appropriately. This is a common pattern
         * in lexical analyzers.
         *
         *  This shows how the first character(s) can
         * determine the token type in many languages.
         */

        if (line[pos] == '"') {
            /*
             * String Literal: "Hello World"
             *
             * Strings are delimited by double quotes and can contain
             * any characters except the closing quote.
             */
            char *str = extract_string(line, &pos);
            if (!str) {
                /* Unterminated string - cleanup and return error */
                free_tokens(tokens, *token_count);
                return NULL;
            }
            tok->type = TOK_STRING;
            tok->text = str;
            tok->value = create_string(str);
        } else if (isdigit(line[pos])) {
            /*
             * Numeric Literal: 123, 3.14
             *
             * Numbers can be integers or floating point. We determine
             * the type based on whether a decimal point is present.
             */
            char *num_str = extract_number(line, &pos);
            tok->type = TOK_NUMBER;
            tok->text = num_str;

            /* Determine numeric type */
            if (strchr(num_str, '.') != NULL) {
                /* Has decimal point - floating point */
                tok->value = create_single(atof(num_str));
            } else {
                /* No decimal point - integer */
                tok->value = create_integer(atoi(num_str));
            }
        } else if (isalpha(line[pos]) || line[pos] == '_') {
            /*
             * Identifier or Keyword: PRINT, A, NAME$
             *
             * These start with a letter and can be either keywords
             * (reserved words like PRINT, FOR) or identifiers
             * (variable names like A, COUNT%, NAME$).
             */
            char *id = extract_identifier(line, &pos);
            keyword_t kw = get_keyword(id);

            if (kw > 0) {
                /* It's a keyword */
                tok->type = TOK_KEYWORD;
                tok->value = create_integer(kw);
            } else {
                /* It's a variable name */
                tok->type = TOK_IDENTIFIER;
                tok->value = create_string(id);
            }
            tok->text = id;
        } else if (is_operator_char(line[pos])) {
            /*
             * Operator: +, -, *, /, =, <, >, (, ), ^
             *
             * Single-character operators. In a more sophisticated
             * tokenizer, we might handle multi-character operators
             * like <= or >= here.
             */
            tok->type = TOK_OPERATOR;
            tok->text = malloc(2);
            tok->text[0] = line[pos];
            tok->text[1] = '\0';
            tok->value = create_string(tok->text);
            pos++;
        } else if (is_delimiter(line[pos])) {
            /*
             * Delimiter: , ; : "
             *
             * Special characters that separate or modify tokens.
             * Colon is special because it separates statements.
             */
            if (line[pos] == ':') {
                tok->type = TOK_COLON; /* Statement separator */
            } else {
                tok->type = TOK_DELIMITER;
            }
            tok->text = malloc(2);
            tok->text[0] = line[pos];
            tok->text[1] = '\0';
            tok->value = create_string(tok->text);
            pos++;
        } else {
            /* Unknown character - skip it */
            pos++;
            continue;
        }

        (*token_count)++;
    }

    return tokens;
}

/*
 * free_tokens - Clean up token array
 *
 * Properly deallocates all memory associated with a token array,
 * including the text strings and values stored in each token.
 *
 *  This demonstrates proper memory management in C.
 * Every malloc() in the tokenizer must have a corresponding free()
 * to prevent memory leaks.
 *
 * @param tokens: Array of tokens to free (may be NULL)
 * @param count: Number of tokens in array
 */
void free_tokens(token_t *tokens, int count) {
    if (!tokens) return;

    /* Free each individual token */
    for (int i = 0; i < count; i++) {
        free(tokens[i].text); /* Free token text */
        free_value(&tokens[i].value); /* Free token value */
    }

    /* Free the token array itself */
    free(tokens);
}