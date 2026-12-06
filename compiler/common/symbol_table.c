#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symbol_table.h"

typedef struct Scope {
    int id;
    int level;
    Symbol *symbols;
    struct Scope *parent;
} Scope;

static Scope *current;
static int next_scope_id;
static Symbol *all_head, *all_tail;

static void *xcalloc(size_t n)
{
    void *p = calloc(1, n);
    if (!p) {
        fprintf(stderr, "Fatal: out of memory\n");
        exit(1);
    }
    return p;
}

static char *xstrdup(const char *s)
{
    char *p = xcalloc(strlen(s) + 1);
    strcpy(p, s);
    return p;
}

void st_init(void)
{
    st_free();
    next_scope_id = 0;
}

void st_enter_scope(void)
{
    Scope *s = xcalloc(sizeof(Scope));
    s->id = next_scope_id++;
    s->level = current ? current->level + 1 : 0;
    s->parent = current;
    current = s;
}

void st_exit_scope(void)
{
    if (!current)
        return;
    for (Symbol *sym = current->symbols; sym; sym = sym->next_in_scope)
        sym->active = 0;
    Scope *old = current;
    current = old->parent;
    free(old);
}

static int looks_generated(const char *s)
{
    if ((s[0] != 't' && s[0] != 'L') || !isdigit((unsigned char)s[1]))
        return 0;
    for (const char *p = s + 1; *p; p++)
        if (!isdigit((unsigned char)*p))
            return 0;
    return 1;
}

static int uname_in_use(const char *u)
{
    for (Symbol *s = all_head; s; s = s->next_all)
        if (strcmp(s->uname, u) == 0)
            return 1;
    return 0;
}

static char *make_unique_name(const char *name)
{
    size_t size = strlen(name) + 16;
    char *candidate = xcalloc(size);
    int n = 1;

    snprintf(candidate, size, "%s", name);
    while (uname_in_use(candidate) || looks_generated(candidate)) {
        n++;
        snprintf(candidate, size, "%s_%d", name, n);
    }
    return candidate;
}

Symbol *st_insert(const char *name, Type type, int line, Symbol **existing)
{
    for (Symbol *s = current->symbols; s; s = s->next_in_scope) {
        if (strcmp(s->name, name) == 0) {
            if (existing)
                *existing = s;
            return NULL;
        }
    }

    Symbol *sym = xcalloc(sizeof(Symbol));
    sym->name = xstrdup(name);
    sym->uname = make_unique_name(name);
    sym->type = type;
    sym->scope_id = current->id;
    sym->level = current->level;
    sym->line = line;
    sym->active = 1;

    sym->next_in_scope = current->symbols;
    current->symbols = sym;

    if (all_tail)
        all_tail->next_all = sym;
    else
        all_head = sym;
    all_tail = sym;
    return sym;
}

Symbol *st_find_by_uname(const char *uname)
{
    for (Symbol *s = all_head; s; s = s->next_all)
        if (strcmp(s->uname, uname) == 0)
            return s;
    return NULL;
}

Symbol *st_lookup(const char *name)
{
    for (Scope *sc = current; sc; sc = sc->parent)
        for (Symbol *s = sc->symbols; s; s = s->next_in_scope)
            if (strcmp(s->name, name) == 0)
                return s;
    return NULL;
}

Symbol *st_find_out_of_scope(const char *name)
{
    Symbol *found = NULL;
    for (Symbol *s = all_head; s; s = s->next_all)
        if (!s->active && strcmp(s->name, name) == 0)
            found = s;
    return found;
}

void st_dump(FILE *out)
{
    fprintf(out, "%-12s %-6s %-6s %-6s %-6s %s\n", "Name", "Type", "Scope", "Level", "Line", "TAC name");
    for (Symbol *s = all_head; s; s = s->next_all)
        fprintf(out, "%-12s %-6s %-6d %-6d %-6d %s\n",
                s->name, type_name(s->type), s->scope_id, s->level, s->line, s->uname);
}

void st_free(void)
{
    while (current)
        st_exit_scope();
    for (Symbol *s = all_head; s;) {
        Symbol *next = s->next_all;
        free(s->name);
        free(s->uname);
        free(s);
        s = next;
    }
    all_head = all_tail = NULL;
}