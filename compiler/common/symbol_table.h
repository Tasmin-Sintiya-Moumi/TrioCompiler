#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include <stdio.h>
#include "ast.h"

typedef struct Symbol {
    char *name;
    char *uname;
    Type type;
    int scope_id;
    int level;
    int line;
    int active;
    struct Symbol *next_in_scope;
    struct Symbol *next_all;
} Symbol;

void st_init(void);
void st_enter_scope(void);
void st_exit_scope(void);

Symbol *st_insert(const char *name, Type type, int line, Symbol **existing);

Symbol *st_lookup(const char *name);
Symbol *st_find_out_of_scope(const char *name);
Symbol *st_find_by_uname(const char *uname);

void st_dump(FILE *out);
void st_free(void);

#endif