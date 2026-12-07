// variable.c
#include <stdio.h>
#include <string.h>
#include "variable.h"
#include "value.h"

VarEntry vars[MAX_VARS] = { 0 };

// open-addressing hash of name -> index into vars[]
static int name_hash[HASH_SIZE];
static int hash_initialized = 0;

static unsigned hash_str(const char* s) {
    // FNV-1a 32-bit
    unsigned h = 2166136261u;
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 16777619u;
    }
    return h;
}

static void ensure_hash(void) {
    if (hash_initialized) return;
    for (int i = 0; i < HASH_SIZE; i++) name_hash[i] = -1;
    hash_initialized = 1;
}

VarEntry* find_var(const char* name) {
    ensure_hash();
    unsigned h = hash_str(name) & (HASH_SIZE - 1);
    for (int i = 0; i < HASH_SIZE; i++) {
        int slot = name_hash[h];
        if (slot < 0) return NULL;
        if (vars[slot].used && strcmp(vars[slot].name, name) == 0)
            return &vars[slot];
        h = (h + 1) & (HASH_SIZE - 1);
    }
    return NULL;
}

VarEntry* create_var(const char* name) {
    VarEntry* existing = find_var(name);
    if (existing) return existing;

    // find free slot in dense array
    int free_idx = -1;
    for (int i = 0; i < MAX_VARS; i++) {
        if (!vars[i].used) {
            free_idx = i;
            break;
        }
    }
    if (free_idx < 0) {
        fprintf(stderr, "Variable table full\n");
        return NULL;
    }

    vars[free_idx].used = 1;
    strncpy(vars[free_idx].name, name, MAX_NAME - 1);
    vars[free_idx].name[MAX_NAME - 1] = '\0';
    vars[free_idx].value = make_number(0);

    // insert into hash
    ensure_hash();
    unsigned h = hash_str(name) & (HASH_SIZE - 1);
    for (int i = 0; i < HASH_SIZE; i++) {
        if (name_hash[h] < 0) {
            name_hash[h] = free_idx;
            break;
        }
        h = (h + 1) & (HASH_SIZE - 1);
    }

    return &vars[free_idx];
}

void free_all_variables(void) {
    for (int i = 0; i < MAX_VARS; i++) {
        if (vars[i].used) {
            free_value(&vars[i].value);
            vars[i].used = 0;
            vars[i].name[0] = '\0';
        }
    }
    for (int i = 0; i < HASH_SIZE; i++) name_hash[i] = -1;
    hash_initialized = 0;
}
