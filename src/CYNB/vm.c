// vm.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "CYNB/bytecode.h"
#include "platform.h"
#include "variable.h"
#include "value.h"

static Value stack[512];
static int   sp = 0;

static void push(Value v) {
    if (sp >= 512) {
        fprintf(stderr, "Cynex VM: stack overflow\n");
        free_value(&v);
        return;
    }
    stack[sp++] = v;
}

static Value pop(void) {
    if (sp <= 0) {
        fprintf(stderr, "Cynex VM: stack underflow\n");
        return make_number(0);
    }
    return stack[--sp];
}

static uint16_t read_u16(const uint8_t* code, size_t* pc) {
    uint16_t v = (uint16_t)code[*pc] | ((uint16_t)code[*pc + 1] << 8);
    *pc += 2;
    return v;
}

void chunk_init(BytecodeChunk* chunk) {
    chunk->code = NULL;
    chunk->code_size = 0;
    chunk->code_cap = 0;
    chunk->constants = NULL;
    chunk->const_count = 0;
    chunk->const_cap = 0;
}

void chunk_free(BytecodeChunk* chunk) {
    free(chunk->code);
    for (uint32_t i = 0; i < chunk->const_count; i++)
        free_value(&chunk->constants[i]);
    free(chunk->constants);
    chunk_init(chunk);
}

void free_cynb(BytecodeChunk* chunk) {
    chunk_free(chunk);
}

void chunk_write(BytecodeChunk* chunk, uint8_t byte) {
    if (chunk->code_size + 1 > chunk->code_cap) {
        uint32_t new_cap = chunk->code_cap == 0 ? 64 :
            (chunk->code_cap > UINT32_MAX / 2 ? UINT32_MAX : chunk->code_cap * 2);
        uint8_t* n = realloc(chunk->code, new_cap);
        if (!n) {
            fprintf(stderr, "Cynex: out of memory growing code\n");
            exit(1);
        }
        chunk->code = n;
        chunk->code_cap = new_cap;
    }
    chunk->code[chunk->code_size++] = byte;
}

void chunk_write_u16(BytecodeChunk* chunk, uint16_t val) {
    chunk_write(chunk, (uint8_t)(val & 0xFF));
    chunk_write(chunk, (uint8_t)(val >> 8));
}

uint16_t chunk_add_const(BytecodeChunk* chunk, Value v) {
    if (chunk->const_count + 1 > chunk->const_cap) {
        uint32_t new_cap = chunk->const_cap == 0 ? 32 :
            (chunk->const_cap > UINT32_MAX / 2 ? UINT32_MAX : chunk->const_cap * 2);
        Value* n = realloc(chunk->constants, new_cap * sizeof(Value));
        if (!n) {
            fprintf(stderr, "Cynex: out of memory growing constants\n");
            exit(1);
        }
        chunk->constants = n;
        chunk->const_cap = new_cap;
    }
    // take ownership of the Value (refcount already 1 if string)
    chunk->constants[chunk->const_count] = v;
    if (chunk->const_count >= 0xFFFF) {
        fprintf(stderr, "Cynex: constant pool overflow\n");
        exit(1);
    }
    return (uint16_t)chunk->const_count++;
}

// --- loader / saver (still basic numbers not fully serialized yet) ---
int load_cynb(const char* filename, BytecodeChunk* chunk) {
    FILE* f = fopen(filename, "rb");
    if (!f) {
        perror("Failed to open .cynb");
        return 0;
    }

    char magic[4];
    uint8_t version, flags;
    uint32_t code_size;
    uint16_t const_count;

    fread(magic, 1, 4, f);
    fread(&version, 1, 1, f);
    fread(&flags, 1, 1, f);
    fread(&code_size, 4, 1, f);
    fread(&const_count, 2, 1, f);

    if (memcmp(magic, CYN_MAGIC, 4) != 0 || version > CYN_VERSION) {
        fprintf(stderr, "Invalid or unsupported .cynb\n");
        fclose(f);
        return 0;
    }

    chunk_init(chunk);
    chunk->code = malloc(code_size);
    chunk->constants = malloc((size_t)const_count * sizeof(Value));
    if (!chunk->code || !chunk->constants) {
        fprintf(stderr, "Cynex VM: Out of memory\n");
        fclose(f);
        free(chunk->code);
        free(chunk->constants);
        return 0;
    }
    chunk->code_size = code_size;
    chunk->code_cap = code_size;
    chunk->const_count = const_count;
    chunk->const_cap = const_count;

    for (uint32_t i = 0; i < const_count; i++) {
        uint8_t type;
        uint16_t len;
        fread(&type, 1, 1, f);
        fread(&len, 2, 1, f);

        char* data = malloc((size_t)len + 1);
        if (!data) { fclose(f); return 0; }
        fread(data, 1, len, f);
        data[len] = '\0';

        if (type == 0x02)
            chunk->constants[i] = make_string(data);
        else
            chunk->constants[i] = make_number(0);
        free(data);
    }

    fread(chunk->code, 1, code_size, f);
    fclose(f);
    return 1;
}

int save_cynb(const char* filename, const BytecodeChunk* chunk) {
    FILE* f = fopen(filename, "wb");
    if (!f) {
        perror("Failed to create .cynb");
        return 0;
    }

    fwrite(CYN_MAGIC, 1, 4, f);
    uint8_t version = CYN_VERSION;
    uint8_t flags = 0;
    fwrite(&version, 1, 1, f);
    fwrite(&flags, 1, 1, f);

    uint32_t code_size = chunk->code_size;
    fwrite(&code_size, 4, 1, f);

    uint16_t const_count = (uint16_t)chunk->const_count;
    fwrite(&const_count, 2, 1, f);

    for (uint32_t i = 0; i < chunk->const_count; i++) {
        const Value* v = &chunk->constants[i];
        uint8_t type = (v->type == VAL_STRING) ? 0x02 : 0x01;
        fwrite(&type, 1, 1, f);

        if (v->type == VAL_STRING) {
            const char* s = (v->str && v->str->data) ? v->str->data : "";
            uint16_t len = (uint16_t)strlen(s);
            fwrite(&len, 2, 1, f);
            fwrite(s, 1, len, f);
        }
        else {
            uint16_t len = 0;
            fwrite(&len, 2, 1, f);
        }
    }

    fwrite(chunk->code, 1, chunk->code_size, f);
    fclose(f);
    return 1;
}

// --- VM ---
void run_cynb(const BytecodeChunk* chunk) {
    sp = 0;
    size_t pc = 0;

    while (pc < chunk->code_size) {
        uint8_t op = chunk->code[pc++];

        switch (op) {
        case OP_LOAD_CONST: {
            uint16_t idx = read_u16(chunk->code, &pc);
            if (idx < chunk->const_count) {
                // share string via retain, numbers are cheap
                push(value_copy(&chunk->constants[idx]));
            }
            else {
                push(make_number(0));
            }
            break;
        }

        case OP_STORE_VAR: {
            uint16_t idx = read_u16(chunk->code, &pc);
            Value v = pop();
            if (idx < MAX_VARS) {
                free_value(&vars[idx].value);
                vars[idx].value = v;          // take ownership
                vars[idx].used = 1;
            }
            else {
                free_value(&v);
            }
            break;
        }

        case OP_LOAD_VAR: {
            uint16_t idx = read_u16(chunk->code, &pc);
            if (idx < MAX_VARS && vars[idx].used) {
                push(value_copy(&vars[idx].value));
            }
            else {
                push(make_number(0));
            }
            break;
        }

        case OP_CONCAT: {
            Value b = pop(), a = pop();
            char* sa = value_to_cstring(&a);
            char* sb = value_to_cstring(&b);
            size_t la = sa ? strlen(sa) : 0;
            size_t lb = sb ? strlen(sb) : 0;
            char* res = malloc(la + lb + 1);
            if (res) {
                if (la) memcpy(res, sa, la);
                if (lb) memcpy(res + la, sb, lb);
                res[la + lb] = '\0';
                push(make_string(res));
                free(res);
            }
            else {
                push(make_string(""));
            }
            free(sa); free(sb);
            free_value(&a); free_value(&b);
            break;
        }

        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: {
            Value b = pop(), a = pop();
            char opch = (op == OP_ADD) ? '+' :
                (op == OP_SUB) ? '-' :
                (op == OP_MUL) ? '*' : '/';
            Value r = binary_arith(a, b, opch);   // binary_arith already frees a/b
            push(r);
            break;
        }

        case OP_NEG: {
            Value v = pop();
            double n;
            if (value_to_number(&v, &n)) {
                free_value(&v);
                push(make_number(-n));
            }
            else {
                fprintf(stderr, "Unary - on non-number\n");
                free_value(&v);
                push(make_number(0));
            }
            break;
        }

        case OP_PRINT: {
            Value v = pop();
            char* s = value_to_cstring(&v);
            if (s) {
                printf("%s\n", s);
                free(s);
            }
            free_value(&v);
            break;
        }

        case OP_HALT:
            return;

        default:
            fprintf(stderr, "Cynex VM: unknown opcode 0x%02X\n", op);
            return;
        }
    }
}
