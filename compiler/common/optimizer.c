#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "optimizer.h"
#include "symbol_table.h"
#include "tac.h"

#define MAX_WORDS 64
#define MAX_CONSTS 1024

static char **code;          static int    count;

static char *dup(const char *s)
{
    char *p = malloc(strlen(s) + 1);
    if (!p) { fprintf(stderr, "Fatal: out of memory\n"); exit(2); }
    strcpy(p, s);
    return p;
}

typedef struct { char word[MAX_WORDS][64]; int n; } Words;

static void split(const char *line, Words *w)
{
    w->n = 0;
    while (*line && w->n < MAX_WORDS) {
        while (*line == ' ') line++;
        if (!*line) break;
        int len = 0;
        while (line[len] && line[len] != ' ') len++;
        if (len > 63) len = 63;
        memcpy(w->word[w->n], line, len);
        w->word[w->n][len] = '\0';
        w->n++;
        line += len;
        while (*line && *line != ' ') line++;
    }
}

static int is_label(const Words *w)  { return w->n == 1 && w->word[0][strlen(w->word[0]) - 1] == ':'; }
static int is_goto(const Words *w)   { return w->n == 2 && strcmp(w->word[0], "goto") == 0; }
static int is_iffalse(const Words *w){ return w->n == 4 && strcmp(w->word[0], "ifFalse") == 0; }
static int is_print(const Words *w)  { return w->n == 2 && (strcmp(w->word[0], "print") == 0 || strcmp(w->word[0], "write") == 0); }
static int is_assign(const Words *w) { return w->n >= 3 && strcmp(w->word[1], "=") == 0; }

static int is_temp(const char *s)
{
    if (s[0] != 't' || !isdigit((unsigned char)s[1])) return 0;
    for (s++; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

typedef enum { V_NONE, V_INT, V_FLOAT, V_BOOL } VKind;
typedef struct { VKind kind; long i; double d; } Val;

static int parse_lit(const char *s, Val *v)
{
    char *end;
    if (strcmp(s, "true") == 0)  { v->kind = V_BOOL; v->i = 1; return 1; }
    if (strcmp(s, "false") == 0) { v->kind = V_BOOL; v->i = 0; return 1; }
    if (!(isdigit((unsigned char)s[0]) || (s[0] == '-' && isdigit((unsigned char)s[1]))))
        return 0;
    if (strchr(s, '.') || strchr(s, 'e') || strchr(s, 'E')) {
        v->d = strtod(s, &end);
        if (*end) return 0;
        v->kind = V_FLOAT;
        return 1;
    }
    v->i = strtol(s, &end, 10);
    if (*end) return 0;
    v->kind = V_INT;
    return 1;
}

static void format_val(const Val *v, char *buf, size_t size)
{
    if (v->kind == V_BOOL)      snprintf(buf, size, "%s", v->i ? "true" : "false");
    else if (v->kind == V_INT)  snprintf(buf, size, "%ld", v->i);
    else {
        snprintf(buf, size, "%.15g", v->d);
        if (!strchr(buf, '.') && !strchr(buf, 'e') && !strchr(buf, 'n') && !strchr(buf, 'i'))
            strncat(buf, ".0", size - strlen(buf) - 1);
    }
}

static double as_double(const Val *v) { return v->kind == V_FLOAT ? v->d : (double)v->i; }

static int fold_binary(const char *op, const Val *a, const Val *b, Val *out)
{
    int both_int = a->kind == V_INT && b->kind == V_INT;
    int numeric = (a->kind == V_INT || a->kind == V_FLOAT) && (b->kind == V_INT || b->kind == V_FLOAT);

    if (a->kind == V_BOOL && b->kind == V_BOOL) {
        out->kind = V_BOOL;
        if (strcmp(op, "&&") == 0) { out->i = a->i && b->i; return 1; }
        if (strcmp(op, "||") == 0) { out->i = a->i || b->i; return 1; }
        if (strcmp(op, "==") == 0) { out->i = a->i == b->i; return 1; }
        if (strcmp(op, "!=") == 0) { out->i = a->i != b->i; return 1; }
        return 0;
    }
    if (!numeric) return 0;

    if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0 || strcmp(op, "*") == 0 ||
        strcmp(op, "/") == 0 || strcmp(op, "%") == 0) {
        if (both_int) {
            out->kind = V_INT;
            if (op[0] == '+') out->i = a->i + b->i;
            else if (op[0] == '-') out->i = a->i - b->i;
            else if (op[0] == '*') out->i = a->i * b->i;
            else {
                if (b->i == 0) return 0;
                out->i = op[0] == '/' ? a->i / b->i : a->i % b->i;
            }
            return 1;
        }
        if (op[0] == '%') return 0;
        double x = as_double(a), y = as_double(b);
        out->kind = V_FLOAT;
        if (op[0] == '+') out->d = x + y;
        else if (op[0] == '-') out->d = x - y;
        else if (op[0] == '*') out->d = x * y;
        else {
            if (y == 0) return 0;
            out->d = x / y;
        }
        return 1;
    }
    {
        double x = as_double(a), y = as_double(b);
        out->kind = V_BOOL;
        if (strcmp(op, "<") == 0)  { out->i = x < y;  return 1; }
        if (strcmp(op, ">") == 0)  { out->i = x > y;  return 1; }
        if (strcmp(op, "<=") == 0) { out->i = x <= y; return 1; }
        if (strcmp(op, ">=") == 0) { out->i = x >= y; return 1; }
        if (strcmp(op, "==") == 0) { out->i = x == y; return 1; }
        if (strcmp(op, "!=") == 0) { out->i = x != y; return 1; }
    }
    return 0;
}

static const char *coerce(const char *dest, const char *literal, char *buf, size_t size)
{
    Val v;
    Symbol *sym = st_find_by_uname(dest);
    if (sym && sym->type == T_FLOAT && parse_lit(literal, &v) && v.kind == V_INT) {
        v.kind = V_FLOAT;
        v.d = (double)v.i;
        format_val(&v, buf, size);
        return buf;
    }
    return literal;
}

static char  known_name[MAX_CONSTS][64];
static char  known_text[MAX_CONSTS][32];
static int   known_count;

static void known_clear(void) { known_count = 0; }

static void known_unset(const char *name)
{
    for (int i = 0; i < known_count; i++)
        if (strcmp(known_name[i], name) == 0) {
            known_count--;
            memcpy(known_name[i], known_name[known_count], 64);
            memcpy(known_text[i], known_text[known_count], 32);
            return;
        }
}

static void known_set(const char *name, const char *literal)
{
    known_unset(name);
    if (known_count < MAX_CONSTS) {
        snprintf(known_name[known_count], 64, "%s", name);
        snprintf(known_text[known_count], 32, "%s", literal);
        known_count++;
    }
}

static const char *subst(const char *word)
{
    static char copies[4][64];
    static int next = 0;
    for (int i = 0; i < known_count; i++)
        if (strcmp(known_name[i], word) == 0) {
            char *copy = copies[next];
            next = (next + 1) % 4;
            snprintf(copy, 64, "%s", known_text[i]);
            return copy;
        }
    return word;
}

static void set_line(int i, const char *fmt, const char *a, const char *b, const char *c)
{
    char buf[256];
    snprintf(buf, sizeof buf, fmt, a, b, c);
    free(code[i]);
    code[i] = dup(buf);
}

static int compact(void)
{
    int j = 0, removed = 0;
    for (int i = 0; i < count; i++) {
        if (code[i]) code[j++] = code[i];
        else removed = 1;
    }
    count = j;
    return removed;
}

static int pass_fold(void)
{
    int changed = 0;
    known_clear();

    for (int i = 0; i < count; i++) {
        if (!code[i]) continue;
        Words w;
        split(code[i], &w);

        if (is_label(&w)) { known_clear(); continue; }
        if (is_goto(&w)) continue;

        if (is_iffalse(&w)) {
            const char *cond = subst(w.word[1]);
            Val v;
            if (parse_lit(cond, &v) && v.kind == V_BOOL) {
                if (v.i) { free(code[i]); code[i] = NULL; }
                else set_line(i, "goto %s%s%s", w.word[3], "", "");
                changed = 1;
            } else if (strcmp(cond, w.word[1]) != 0) {
                set_line(i, "ifFalse %s goto %s%s", cond, w.word[3], "");
                changed = 1;
            }
            continue;
        }

        if (is_print(&w)) {
            const char *x = subst(w.word[1]);
            if (strcmp(x, w.word[1]) != 0) { set_line(i, "%s %s%s", w.word[0], x, ""); changed = 1; }
            continue;
        }
        if (w.n == 2 && strcmp(w.word[0], "read") == 0) { known_unset(w.word[1]); continue; }
        if (strcmp(w.word[0], "printstr") == 0 || strcmp(w.word[0], "println") == 0 || strcmp(w.word[0], "printf") == 0) continue;

        if (!is_assign(&w)) continue;
        const char *dest = w.word[0];
        char text[64];
        Val a, b, r;

        if (w.n == 3 && w.word[2][0] == '!' && w.word[2][1]) {
            const char *x = subst(w.word[2] + 1);
            if (parse_lit(x, &a) && a.kind == V_BOOL) {
                r.kind = V_BOOL; r.i = !a.i;
                format_val(&r, text, sizeof text);
                set_line(i, "%s = %s%s", dest, text, "");
                known_set(dest, text);
                changed = 1;
            } else {
                known_unset(dest);
                if (strcmp(x, w.word[2] + 1) != 0) { set_line(i, "%s = !%s%s", dest, x, ""); changed = 1; }
            }
        } else if (w.n == 3) {
            const char *x = subst(w.word[2]);
            char cbuf[64];
            if (parse_lit(x, &a)) x = coerce(dest, x, cbuf, sizeof cbuf);
            if (parse_lit(x, &a)) known_set(dest, x); else known_unset(dest);
            if (strcmp(x, w.word[2]) != 0) { set_line(i, "%s = %s%s", dest, x, ""); changed = 1; }
        } else if (w.n == 5) {
            const char *x = subst(w.word[2]);
            const char *op = w.word[3];
            const char *y = subst(w.word[4]);
            int xl = parse_lit(x, &a), yl = parse_lit(y, &b);

            if (xl && yl && fold_binary(op, &a, &b, &r)) {
                char cbuf[64];
                format_val(&r, text, sizeof text);
                const char *ct = coerce(dest, text, cbuf, sizeof cbuf);
                set_line(i, "%s = %s%s", dest, ct, "");
                known_set(dest, ct);
                changed = 1;
            } else {
                known_unset(dest);
                const char *keep = NULL;
                if (yl && b.kind == V_INT && ((b.i == 0 && (op[0] == '+' || op[0] == '-') && !op[1]) ||
                                              (b.i == 1 && (op[0] == '*' || op[0] == '/') && !op[1])))
                    keep = x;
                else if (xl && a.kind == V_INT && ((a.i == 0 && op[0] == '+' && !op[1]) ||
                                                   (a.i == 1 && op[0] == '*' && !op[1])))
                    keep = y;
                if (keep) {
                    char kbuf[64];
                    if (parse_lit(keep, &a)) keep = coerce(dest, keep, kbuf, sizeof kbuf);
                    set_line(i, "%s = %s%s", dest, keep, "");
                    if (parse_lit(keep, &a)) known_set(dest, keep);
                    changed = 1;
                } else if (strcmp(x, w.word[2]) != 0 || strcmp(y, w.word[4]) != 0) {
                    char buf[256];
                    snprintf(buf, sizeof buf, "%s = %s %s %s", dest, x, op, y);
                    free(code[i]);
                    code[i] = dup(buf);
                    changed = 1;
                }
            }
        }
    }
    return compact() || changed;
}

static int used_somewhere(const char *name)
{
    for (int i = 0; i < count; i++) {
        if (!code[i]) continue;
        Words w;
        split(code[i], &w);
        if (is_iffalse(&w) && strcmp(w.word[1], name) == 0) return 1;
        if (is_print(&w) && strcmp(w.word[1], name) == 0) return 1;
        if (strcmp(w.word[0], "printf") == 0) for (int k = 2; k < w.n; ++k) if (strcmp(w.word[k], name) == 0) return 1;
        if (is_assign(&w))
            for (int k = 2; k < w.n; k++) {
                const char *word = w.word[k][0] == '!' && w.word[k][1] ? w.word[k] + 1 : w.word[k];
                if (strcmp(word, name) == 0) return 1;
            }
    }
    return 0;
}

static int count_uses(const char *name)
{
    int uses = 0;
    for (int i = 0; i < count; i++) {
        if (!code[i]) continue;
        Words w;
        split(code[i], &w);
        if (is_iffalse(&w) && strcmp(w.word[1], name) == 0) uses++;
        if (is_print(&w) && strcmp(w.word[1], name) == 0) uses++;
        if (strcmp(w.word[0], "printf") == 0) for (int k = 2; k < w.n; ++k) if (strcmp(w.word[k], name) == 0) uses++;
        if (is_assign(&w))
            for (int k = 2; k < w.n; k += (w.n == 5 ? 2 : 1)) {
                const char *word = w.word[k][0] == '!' && w.word[k][1] ? w.word[k] + 1 : w.word[k];
                if (strcmp(word, name) == 0) uses++;
            }
    }
    return uses;
}

static int pass_merge_temps(void)
{
    int changed = 0;
    for (int i = 0; i + 1 < count; i++) {
        if (!code[i] || !code[i + 1]) continue;
        Words a, b;
        split(code[i], &a);
        split(code[i + 1], &b);
        if (is_assign(&a) && is_temp(a.word[0]) && is_assign(&b) && b.n == 3 &&
            strcmp(b.word[2], a.word[0]) == 0 && !is_temp(b.word[0]) && count_uses(a.word[0]) == 1) {
            char buf[256];
            const char *rhs = strchr(code[i], '=') + 2;
            snprintf(buf, sizeof buf, "%s = %s", b.word[0], rhs);
            free(code[i]);
            code[i] = dup(buf);
            free(code[i + 1]);
            code[i + 1] = NULL;
            changed = 1;
        }
    }
    compact();
    return changed;
}

static int label_targeted(const char *label_with_colon)
{
    char name[64];
    snprintf(name, sizeof name, "%s", label_with_colon);
    name[strlen(name) - 1] = '\0';
    for (int i = 0; i < count; i++) {
        if (!code[i]) continue;
        Words w;
        split(code[i], &w);
        if (is_goto(&w) && strcmp(w.word[1], name) == 0) return 1;
        if (is_iffalse(&w) && strcmp(w.word[3], name) == 0) return 1;
    }
    return 0;
}

static int pass_dead(void)
{
    int changed = 0;

    for (int i = 0; i < count; i++) {
        if (!code[i]) continue;
        Words w;
        split(code[i], &w);
        if (is_assign(&w) && is_temp(w.word[0]) && !used_somewhere(w.word[0])) {
            free(code[i]); code[i] = NULL; changed = 1;
        }
    }
    compact();

    int dead = 0;
    for (int i = 0; i < count; i++) {
        Words w;
        split(code[i], &w);
        if (is_label(&w)) dead = 0;
        else if (dead) { free(code[i]); code[i] = NULL; changed = 1; continue; }
        if (is_goto(&w)) dead = 1;
    }
    compact();

    for (int i = 0; i + 1 < count; i++) {
        Words a, b;
        split(code[i], &a);
        split(code[i + 1], &b);
        if (is_goto(&a) && is_label(&b)) {
            char want[64];
            snprintf(want, sizeof want, "%s:", a.word[1]);
            if (strcmp(want, b.word[0]) == 0) { free(code[i]); code[i] = NULL; changed = 1; }
        }
    }
    compact();

    for (int i = 0; i < count; i++) {
        if (!code[i]) continue;
        Words w;
        split(code[i], &w);
        if (is_label(&w) && !label_targeted(w.word[0])) { free(code[i]); code[i] = NULL; changed = 1; }
    }
    compact();

    return changed;
}

void opt_run(void)
{
    opt_free();
    count = tac_count();
    code = malloc((count ? count : 1) * sizeof *code);
    if (!code) { fprintf(stderr, "Fatal: out of memory\n"); exit(2); }
    for (int i = 0; i < count; i++) code[i] = dup(tac_line(i));

    for (int round = 0; round < 50; round++) {
        int a = pass_fold();
        int b = pass_dead();
        int c = pass_merge_temps();
        if (!a && !b && !c) break;
    }
}

void opt_print(FILE *out)
{
    for (int i = 0; i < count; i++) {
        Words w;
        split(code[i], &w);
        fprintf(out, "%s%s\n", is_label(&w) ? "" : "    ", code[i]);
    }
}

int opt_count(void) { return count; }

const char *opt_line(int index)
{
    return (index >= 0 && index < count) ? code[index] : "";
}

void opt_free(void)
{
    for (int i = 0; i < count; i++) free(code[i]);
    free(code);
    code = NULL;
    count = 0;
}