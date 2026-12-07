// variable.h
#ifndef CYNEX_VARIABLE_H
#define CYNEX_VARIABLE_H

#include "value.h"

#define MAX_VARS  512
#define MAX_NAME  128
#define HASH_SIZE 1024          // power of two

typedef struct {
    char name[MAX_NAME];
    Value value;
    int used;
} VarEntry;

extern VarEntry vars[MAX_VARS];

VarEntry* find_var(const char* name);
VarEntry* create_var(const char* name);
void free_all_variables(void);

#endif /* CYNEX_VARIABLE_H */
