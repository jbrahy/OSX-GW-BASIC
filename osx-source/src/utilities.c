/*
 * =================================================================
 * GW-BASIC C Implementation - Utilities and Value System
 * =================================================================
 *
 * This file implements the BASIC value system and utility functions
 * for creating, manipulating, and converting between different data types.
 * It forms the foundation of the interpreter's type system.
 *
 * ORIGINAL ASM CORRESPONDENCE:
 * This module corresponds to several ASM files in the original GW-BASIC:
 * - GWDATA.asm: Data type definitions and basic operations
 * - MATH1.asm: Mathematical operations and conversions
 * - MATH2.asm: Advanced mathematical functions
 * - Various utility routines scattered throughout other modules
 *
 * 1. Type System Implementation:
 *    - How interpreters handle multiple data types
 *    - Runtime type checking and conversion
 *    - Memory management for different types
 *
 * 2. Memory Safety Patterns:
 *    - Safe value creation and destruction
 *    - Deep vs. shallow copying strategies
 *    - Resource ownership and cleanup
 *
 * 3. ASM-to-C Evolution:
 *    - From manual memory management to structured allocation
 *    - From assembly arithmetic to C operations
 *    - From processor flags to explicit comparisons
 *
 * BASIC TYPE SYSTEM:
 * GW-BASIC supported four main data types:
 * - INTEGER: 16-bit signed integers (-32768 to 32767)
 * - SINGLE: 32-bit IEEE floating point (6-7 digit precision)
 * - DOUBLE: 64-bit IEEE floating point (15-16 digit precision)
 * - STRING: Variable-length character strings
 *
 * CRITICAL MEMORY MANAGEMENT FUNCTIONS:
 * - create_*(): Safe construction of typed values
 * - copy_value(): Deep copying to prevent double-free errors
 * - free_value(): Safe destruction with NULL pointer checks
 */

#include "gwbasic.h"

/*
 * create_integer - Create a new integer value
 *
 * Creates a value_t structure containing a 32-bit signed integer.
 * In the original GW-BASIC, integers were 16-bit, but we use 32-bit
 * for better compatibility with modern systems.
 *
 * ORIGINAL ASM: Similar routines in GWDATA.asm for creating typed values
 * in the BASIC value format.
 *
 * @param val: Integer value to store
 * @return: value_t structure containing the integer
 */
value_t create_integer(int32_t val) {
    value_t v;
    v.type = TYPE_INTEGER;
    v.data.integer = val;
    return v;
}

/*
 * create_single - Create a new single-precision floating point value
 *
 * Creates a value_t structure containing a 32-bit IEEE floating point number.
 * Single precision was the default for decimal numbers in GW-BASIC.
 *
 * ORIGINAL ASM: MATH1.asm contained routines for handling single-precision
 * floating point arithmetic in the Microsoft Binary Format.
 *
 * @param val: Single-precision float value to store
 * @return: value_t structure containing the float
 */
value_t create_single(float val) {
    value_t v;
    v.type = TYPE_SINGLE;
    v.data.single = val;
    return v;
}

/*
 * create_double - Create a new double-precision floating point value
 *
 * Creates a value_t structure containing a 64-bit IEEE floating point number.
 * Double precision was used for high-precision calculations in GW-BASIC.
 *
 * ORIGINAL ASM: MATH2.asm contained the extended precision arithmetic
 * routines for double-precision operations.
 *
 * @param val: Double-precision float value to store
 * @return: value_t structure containing the double
 */
value_t create_double(double val) {
    value_t v;
    v.type = TYPE_DOUBLE;
    v.data.dbl = val;
    return v;
}

/*
 * create_string - Create a new string value
 *
 * Creates a value_t structure containing a dynamically allocated string.
 * The string is copied using strdup() to ensure the value owns its memory.
 *
 * MEMORY MANAGEMENT NOTE:
 * This function allocates memory for the string copy. The caller becomes
 * responsible for freeing this memory using free_value().
 *
 * ORIGINAL ASM: String handling routines in GWDATA.asm managed string
 * storage and reference counting in the original implementation.
 *
 * @param str: String to copy and store (NULL is handled safely)
 * @return: value_t structure containing the copied string
 */
value_t create_string(const char *str) {
    value_t v;
    v.type = TYPE_STRING;
    v.data.string = str ? strdup(str) : NULL; /* Safe handling of NULL input */
    return v;
}

/*
 * free_value - Safely deallocate memory associated with a value
 *
 * Frees any dynamically allocated memory contained within a value_t structure.
 * Only string values require memory deallocation; numeric types are stored
 * directly in the structure.
 *
 * MEMORY SAFETY FEATURES:
 * - Checks for NULL value pointer
 * - Checks for NULL string pointer within value
 * - Sets string pointer to NULL after freeing (prevents double-free)
 * - Safe to call multiple times on the same value
 *
 * ORIGINAL ASM: Similar cleanup routines in GWDATA.asm handled memory
 * deallocation for string variables and temporary values.
 *
 * Defensive Programming:
 * This function demonstrates several important C safety practices:
 * 1. NULL pointer checks before dereferencing
 * 2. Type checking before attempting type-specific operations
 * 3. Clearing pointers after freeing to prevent reuse
 *
 * @param val: Pointer to value structure to clean up (may be NULL)
 */
void free_value(value_t *val) {
    if (val && val->type == TYPE_STRING && val->data.string) {
        free(val->data.string); /* Free the allocated string memory */
        val->data.string = NULL; /* Clear pointer to prevent reuse */
    }
}

/*
 * copy_value - Create a deep copy of a value_t structure
 *
 * This function is crucial for memory safety in the interpreter.
 * When we return variable values from get_variable_value(), we need
 * to ensure the caller can safely free the returned value without
 * affecting the original variable's data.
 *
 * MEMORY MANAGEMENT:
 * This demonstrates the difference between shallow and deep copying:
 * - Shallow copy: Just copy the struct, pointers point to same memory
 * - Deep copy: Copy the struct AND allocate new memory for pointed data
 *
 * For strings, we must allocate new memory and copy the string content.
 * For numeric types, shallow copying is safe since they contain no pointers.
 *
 * ORIGINAL ASM EQUIVALENT:
 * The original GWDATA.asm had similar routines for copying BASIC values,
 * handling the different type descriptors and memory layouts.
 *
 * @param val: Value to copy
 * @return: Independent copy of the value
 */
value_t copy_value(value_t val) {
    if (val.type == TYPE_STRING && val.data.string) {
        return create_string(val.data.string); /* Deep copy: new string memory */
    }
    return val; /* Shallow copy safe for numeric types */
}

/*
 * value_to_bool - Convert any BASIC value to boolean (true/false)
 *
 * Implements BASIC's "truthiness" rules for conditional statements.
 * This is used by IF statements and other conditional constructs.
 *
 * BASIC BOOLEAN CONVERSION RULES:
 * - Integers: 0 is false, any other value is true
 * - Floats: 0.0 is false, any other value is true
 * - Strings: empty string ("") is false, any non-empty string is true
 *
 * ORIGINAL ASM: Boolean evaluation routines in GWEVAL.asm used similar
 * logic but worked directly with processor flags and zero comparisons.
 *
 * Type Coercion:
 * This demonstrates how interpreters handle implicit type conversion.
 * Unlike statically typed languages, BASIC allows any value to be
 * tested in a boolean context.
 *
 * @param val: Value to test for truthiness
 * @return: Non-zero if true, zero if false
 */
int value_to_bool(value_t val) {
    switch (val.type) {
        case TYPE_INTEGER:
            return val.data.integer != 0;
        case TYPE_SINGLE:
            return val.data.single != 0.0f;
        case TYPE_DOUBLE:
            return val.data.dbl != 0.0;
        case TYPE_STRING:
            return val.data.string && strlen(val.data.string) > 0;
    }
    return 0; /* Unknown type defaults to false */
}

/*
 * value_to_double - Convert any BASIC value to double precision float
 *
 * Converts values of any type to double precision for mathematical
 * operations. This function implements BASIC's type promotion rules.
 *
 * CONVERSION RULES:
 * - Integers: Direct conversion to double
 * - Singles: Promotion to double precision
 * - Doubles: No conversion needed
 * - Strings: Parse as number using atof() (returns 0.0 if invalid)
 *
 * ORIGINAL ASM: Type conversion routines in MATH1.asm and MATH2.asm
 * handled similar conversions between the various numeric formats.
 *
 * Type Promotion:
 * This demonstrates how dynamic languages handle mixed-type arithmetic.
 * When different numeric types are combined, they're promoted to the
 * highest precision type to avoid data loss.
 *
 * @param val: Value to convert to double
 * @return: Double precision representation of the value
 */
double value_to_double(value_t val) {
    switch (val.type) {
        case TYPE_INTEGER:
            return (double) val.data.integer;
        case TYPE_SINGLE:
            return (double) val.data.single;
        case TYPE_DOUBLE:
            return val.data.dbl;
        case TYPE_STRING:
            return val.data.string ? atof(val.data.string) : 0.0;
    }
    return 0.0; /* Unknown type defaults to zero */
}

/*
 * value_add - Add two BASIC values (arithmetic or string concatenation)
 *
 * Implements the '+' operator in BASIC, which can perform either
 * numeric addition or string concatenation depending on operand types.
 *
 * OPERATION RULES:
 * - If either operand is a string, perform string concatenation
 * - Otherwise, perform numeric addition with type promotion
 * - Result type is the highest precision of the operands
 *
 * ORIGINAL ASM: Addition routines in MATH1.asm handled numeric addition,
 * while string concatenation was implemented in GWDATA.asm.
 *
 * 1. Operator overloading (same operator, different operations)
 * 2. Type promotion in arithmetic (int + double = double)
 * 3. Dynamic memory allocation for string results
 * 4. Mixed-type expression handling
 *
 * MEMORY MANAGEMENT:
 * String concatenation allocates new memory for the result. The caller
 * is responsible for freeing this memory using free_value().
 *
 * @param a: First operand
 * @param b: Second operand
 * @return: Result of addition or concatenation
 */
value_t value_add(value_t a, value_t b) {
    if (a.type == TYPE_STRING || b.type == TYPE_STRING) {
        /* String concatenation */
        char *str_a = (a.type == TYPE_STRING) ? a.data.string : "";
        char *str_b = (b.type == TYPE_STRING) ? b.data.string : "";

        if (!str_a) str_a = "";
        if (!str_b) str_b = "";

        char *result = malloc(strlen(str_a) + strlen(str_b) + 1);
        strcpy(result, str_a);
        strcat(result, str_b);

        value_t v = create_string(result);
        free(result);
        return v;
    }

    /* Numeric addition */
    double result = value_to_double(a) + value_to_double(b);

    if (a.type == TYPE_DOUBLE || b.type == TYPE_DOUBLE) {
        return create_double(result);
    } else if (a.type == TYPE_SINGLE || b.type == TYPE_SINGLE) {
        return create_single((float) result);
    } else {
        return create_integer((int32_t) result);
    }
}

/*
 * value_subtract - Subtract two numeric values
 *
 * Implements the '-' operator for numeric subtraction. Strings cannot
 * be subtracted, so both operands are converted to numbers.
 *
 * @param a: Minuend (number to subtract from)
 * @param b: Subtrahend (number to subtract)
 * @return: Difference with appropriate precision
 */
value_t value_subtract(value_t a, value_t b) {
    double result = value_to_double(a) - value_to_double(b);

    if (a.type == TYPE_DOUBLE || b.type == TYPE_DOUBLE) {
        return create_double(result);
    } else if (a.type == TYPE_SINGLE || b.type == TYPE_SINGLE) {
        return create_single((float) result);
    } else {
        return create_integer((int32_t) result);
    }
}

/*
 * value_multiply - Multiply two numeric values
 *
 * Implements the '*' operator for numeric multiplication.
 * Uses type promotion rules to determine result precision.
 *
 * @param a: First factor
 * @param b: Second factor
 * @return: Product with appropriate precision
 */
value_t value_multiply(value_t a, value_t b) {
    double result = value_to_double(a) * value_to_double(b);

    if (a.type == TYPE_DOUBLE || b.type == TYPE_DOUBLE) {
        return create_double(result);
    } else if (a.type == TYPE_SINGLE || b.type == TYPE_SINGLE) {
        return create_single((float) result);
    } else {
        return create_integer((int32_t) result);
    }
}

/*
 * value_divide - Divide two numeric values
 *
 * Implements the '/' operator for numeric division. Division always
 * results in a floating-point value, even for integer operands.
 *
 * SPECIAL HANDLING:
 * - Division by zero returns 0 (could be enhanced to show error)
 * - Always promotes result to floating-point type
 *
 * ORIGINAL ASM: Division routines in MATH1.asm included similar
 * zero-checking and floating-point promotion logic.
 *
 * @param a: Dividend (number to be divided)
 * @param b: Divisor (number to divide by)
 * @return: Quotient as floating-point value
 */
value_t value_divide(value_t a, value_t b) {
    double divisor = value_to_double(b);
    if (divisor == 0.0) {
        /* Division by zero - return 0 for now */
        return create_integer(0);
    }

    double result = value_to_double(a) / divisor;

    /* Division always promotes to floating point */
    if (a.type == TYPE_DOUBLE || b.type == TYPE_DOUBLE) {
        return create_double(result);
    } else {
        return create_single((float) result);
    }
}

/*
 * value_compare - Compare two values for ordering
 *
 * Implements comparison operations (<, >, =, <=, >=) used in IF statements
 * and other conditional contexts. Handles both string and numeric comparisons.
 *
 * COMPARISON RULES:
 * - String vs String: Lexicographic comparison using strcmp()
 * - Numbers: Convert both to double and compare numerically
 * - Mixed types: Convert strings to numbers for comparison
 *
 * RETURN VALUES:
 * - Negative: a < b
 * - Zero: a = b
 * - Positive: a > b
 *
 * ORIGINAL ASM: Comparison routines in GWEVAL.asm used processor flags
 * and conditional jumps to implement similar comparison logic.
 *
 * NULL POINTER SAFETY:
 * Handles NULL string pointers gracefully (NULL < non-NULL < valid string).
 *
 * @param a: First value to compare
 * @param b: Second value to compare
 * @return: Comparison result (-1, 0, or 1)
 */
int value_compare(value_t a, value_t b) {
    if (a.type == TYPE_STRING && b.type == TYPE_STRING) {
        if (!a.data.string && !b.data.string) return 0;
        if (!a.data.string) return -1;
        if (!b.data.string) return 1;
        return strcmp(a.data.string, b.data.string);
    }

    /* Numeric comparison */
    double val_a = value_to_double(a);
    double val_b = value_to_double(b);

    if (val_a < val_b) return -1;
    if (val_a > val_b) return 1;
    return 0;
}

/*
 * print_value - Display a value to stdout
 *
 * Outputs a BASIC value in the appropriate format for the PRINT statement.
 * Each type is formatted according to BASIC conventions.
 *
 * FORMATTING RULES:
 * - Integers: Plain decimal format
 * - Floats: '%g' format (removes trailing zeros)
 * - Strings: Output as-is (NULL strings print nothing)
 *
 * ORIGINAL ASM: Output formatting routines in various I/O modules
 * handled similar type-specific formatting and console output.
 *
 * @param val: Value to print to stdout
 */
void print_value(value_t val) {
    switch (val.type) {
        case TYPE_INTEGER:
            printf("%d", val.data.integer);
            break;
        case TYPE_SINGLE:
            printf("%g", val.data.single);
            break;
        case TYPE_DOUBLE:
            printf("%g", val.data.dbl);
            break;
        case TYPE_STRING:
            if (val.data.string) {
                printf("%s", val.data.string);
            }
            break;
    }
}
