// value.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "value.h"

static char* xstrdup(const char* s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char* r = malloc(n);
    if (!r) {
        fprintf(stderr, "Error: Out of memory. Cynex cannot continue and must close.\n");
        exit(1);
    }
    memcpy(r, s, n);
    return r;
}

static StringObj* string_new(const char* s) {
    StringObj* obj = malloc(sizeof(StringObj));
    if (!obj) {
        fprintf(stderr, "Error: Out of memory.\n");
        exit(1);
    }
    obj->refcount = 1;
    obj->data = xstrdup(s ? s : "");
    return obj;
}

Value make_number(double d) {
    Value v = { VAL_NUMBER, d, NULL };
    return v;
}

Value make_string(const char* s) {
    Value v = { VAL_STRING, 0.0, string_new(s) };
    return v;
}

void value_retain(Value* v) {
    if (v && v->type == VAL_STRING && v->str)
        v->str->refcount++;
}

void free_value(Value* v) {
    if (!v) return;
    if (v->type == VAL_STRING && v->str) {
        if (--v->str->refcount <= 0) {
            free(v->str->data);
            free(v->str);
        }
    }
    v->type = VAL_NUMBER;
    v->number = 0;
    v->str = NULL;
}

Value value_copy(const Value* v) {
    if (!v) return make_number(0);
    if (v->type == VAL_NUMBER) return make_number(v->number);

    // share the StringObj, bump its refcount
    Value out = *v;
    if (out.str) out.str->refcount++;
    return out;
}

int value_to_number(const Value* v, double* out) {
    if (v->type == VAL_NUMBER) {
        *out = v->number;
        return 1;
    }
    if (v->type == VAL_STRING && v->str && v->str->data && v->str->data[0] != '\0') {
        char* end;
        double d = strtod(v->str->data, &end);
        if (end != v->str->data) {
            *out = d;
            return 1;
        }
    }
    return 0;
}

char* value_to_cstring(const Value* v) {
    if (v->type == VAL_STRING)
        return xstrdup(v->str && v->str->data ? v->str->data : "");
    char buf[64];
    snprintf(buf, sizeof(buf), "%g", v->number);
    return xstrdup(buf);
}

Value binary_arith(Value a, Value b, char op) {
    double n1 = 0, n2 = 0;
    if (!value_to_number(&a, &n1) || !value_to_number(&b, &n2)) {
        fprintf(stderr, "Arithmetic on non-number\n");
        free_value(&a);
        free_value(&b);
        return make_number(0);
    }
    free_value(&a);
    free_value(&b);
    switch (op) {
    case '+': return make_number(n1 + n2);
    case '-': return make_number(n1 - n2);
    case '*': return make_number(n1 * n2);
    case '/': return make_number(n1 / n2);
    default:  return make_number(0);
    }
}

int is_truthy(const Value* v) {
    if (!v) return 0;
    if (v->type == VAL_NUMBER) return v->number != 0.0;
    if (v->type == VAL_STRING) return v->str && v->str->data && v->str->data[0] != '\0';
    return 1;
}
