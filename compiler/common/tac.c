#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "tac.h"

static char **lines;
static int line_count, line_cap;
static int temp_count, label_count;

static char **pool;
static int pool_count, pool_cap;

static void *xrealloc(void *p, size_t size)
{
    void *q = realloc(p, size);
    if (!q) {
        fprintf(stderr, "Fatal: out of memory\n");
        exit(1);
    }
    return q;
}

static char *xstrdup(const char *s)
{
    char *p = xrealloc(NULL, strlen(s) + 1);
    strcpy(p, s);
    return p;
}

static const char *make(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static const char *make(const char *fmt, ...)
{
    char buf[4096];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);

    if (pool_count == pool_cap) {
        pool_cap = pool_cap ? pool_cap * 2 : 32;
        pool = xrealloc(pool, pool_cap * sizeof(char *));
    }
    pool[pool_count] = xstrdup(buf);
    return pool[pool_count++];
}

static void emit(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void emit(const char *fmt, ...)
{
    char buf[4096];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);

    if (line_count == line_cap) {
        line_cap = line_cap ? line_cap * 2 : 64;
        lines = xrealloc(lines, line_cap * sizeof(char *));
    }
    lines[line_count++] = xstrdup(buf);
}

static const char *new_temp(void)  { return make("t%d", ++temp_count); }
static const char *new_label(void) { return make("L%d", ++label_count); }

static const char *float_text(double v)
{
    char buf[64];
    snprintf(buf, sizeof buf, "%.15g", v);
    if (!strpbrk(buf, ".eEnN"))
        strcat(buf, ".0");
    return make("%s", buf);
}


static const char *hex_text(const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t n = strlen(s);
    char *buf = malloc(n * 2 + 1);
    if (!buf) { fprintf(stderr, "Fatal: out of memory\n"); exit(1); }
    for (size_t i = 0; i < n; ++i) { unsigned char c = (unsigned char)s[i]; buf[i*2] = hex[c >> 4]; buf[i*2+1] = hex[c & 15]; }
    buf[n*2] = '\0';
    const char *result = make("%s", buf);
    free(buf);
    return result;
}

static const char *gen_expr(const Node *e)
{
    switch (e->kind) {
    case N_INT_VAL:   return make("%ld", e->ival);
    case N_FLOAT_VAL: return float_text(e->fval);
    case N_BOOL:  return e->bval ? "true" : "false";
    case N_VAR:       return e->uname;
    case N_STRING:return "";

    case N_UNARY: {
        const char *a = gen_expr(e->a);
        const char *t = new_temp();
        emit("%s = %s%s", t, op_symbol(e->op), a);
        return t;
    }

    case N_BINARY: {
        const char *l = gen_expr(e->a);
        const char *r = gen_expr(e->b);
        const char *t = new_temp();
        emit("%s = %s %s %s", t, l, op_symbol(e->op), r);
        return t;
    }

    default:
        return "?";
    }
}

static void gen_stmt(const Node *s);

static void gen_list(const Node *first)
{
    for (const Node *s = first; s; s = s->next)
        gen_stmt(s);
}

static void gen_stmt(const Node *s)
{
    switch (s->kind) {
    case N_BLOCK:
        gen_list(s->a);
        break;

    case N_DECL:
        if (s->a)
            emit("%s = %s", s->uname, gen_expr(s->a));
        break;

    case N_ASSIGN:
        emit("%s = %s", s->uname, gen_expr(s->a));
        break;

    case N_PRINT:
        if (s->text) {
            const char *fmt = hex_text(s->text);
            char buf[4096];
            snprintf(buf, sizeof buf, "printf %s", fmt);
            for (const Node *a = s->a; a; a = a->next) {
                const char *v = gen_expr(a);
                size_t used = strlen(buf);
                snprintf(buf + used, sizeof buf - used, " %s", v);
            }
            emit("%s", buf);
        } else {
            for (const Node *a = s->a; a; a = a->next) {
                if (a->kind == N_STRING) emit("printstr %s", hex_text(a->text ? a->text : ""));
                else if (s->bval && !a->next) emit("print %s", gen_expr(a));
                else emit("write %s", gen_expr(a));
            }
            if (s->bval && s->a && (s->a->kind == N_STRING || s->a->next)) emit("println");
        }
        break;

    case N_INPUT:
        for (const Node *a = s->a; a; a = a->next) emit("read %s", a->uname);
        break;

    case N_IF: {
        const char *else_label = new_label();
        const char *cond = gen_expr(s->a);
        emit("ifFalse %s goto %s", cond, else_label);
        gen_stmt(s->b);
        if (s->c) {
            const char *end_label = new_label();
            emit("goto %s", end_label);
            emit("%s:", else_label);
            gen_stmt(s->c);
            emit("%s:", end_label);
        } else {
            emit("%s:", else_label);
        }
        break;
    }

    case N_WHILE: {
        const char *begin_label = new_label();
        const char *end_label = new_label();
        emit("%s:", begin_label);
        const char *cond = gen_expr(s->a);
        emit("ifFalse %s goto %s", cond, end_label);
        gen_stmt(s->b);
        emit("goto %s", begin_label);
        emit("%s:", end_label);
        break;
    }

    default:
        break;
    }
}

void tac_generate(const Node *program)
{
    tac_free();
    gen_list(program->a);
}

void tac_print(FILE *out)
{
    for (int i = 0; i < line_count; i++) {
        size_t len = strlen(lines[i]);
        int is_label = len > 0 && lines[i][len - 1] == ':';
        fprintf(out, "%s%s\n", is_label ? "" : "    ", lines[i]);
    }
}

int tac_count(void)
{
    return line_count;
}

const char *tac_line(int index)
{
    return (index >= 0 && index < line_count) ? lines[index] : NULL;
}

void tac_free(void)
{
    for (int i = 0; i < line_count; i++)
        free(lines[i]);
    free(lines);
    lines = NULL;
    line_count = line_cap = 0;

    for (int i = 0; i < pool_count; i++)
        free(pool[i]);
    free(pool);
    pool = NULL;
    pool_count = pool_cap = 0;

    temp_count = label_count = 0;
}