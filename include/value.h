// value.h
#ifndef CYNEX_VALUE_H
#define CYNEX_VALUE_H

#include <stddef.h>

typedef enum {
    VAL_NUMBER,
    VAL_STRING
} ValueType;

// shared string object
typedef struct {
    int refcount;
    char* data;
} StringObj;

typedef struct {
    ValueType type;
    double number;          // VAL_NUMBER
    StringObj* str;         // VAL_STRING
} Value;

// Constructors
Value make_number(double d);
Value make_string(const char* s);           // allocates StringObj, refcount = 1

// Ownership
void value_retain(Value* v);
void free_value(Value* v);
Value value_copy(const Value* v);

// Conversions
int value_to_number(const Value* v, double* out);
char* value_to_cstring(const Value* v);     // caller must free

// Operations
Value binary_arith(Value a, Value b, char op);
int is_truthy(const Value* v);

#endif /* CYNEX_VALUE_H */
