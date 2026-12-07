#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "codegen.h"
#include "optimizer.h"

#define MAX_WORDS 64
#define MAX_NAMES 1024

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

static int is_literal(const char *s)
{
    return strcmp(s, "true") == 0 || strcmp(s, "false") == 0 ||
           isdigit((unsigned char)s[0]) || (s[0] == '-' && isdigit((unsigned char)s[1]));
}

static void load(FILE *out, int reg, const char *operand)
{
    if (strcmp(operand, "true") == 0)       fprintf(out, "    LOAD  R%d, #1\n", reg);
    else if (strcmp(operand, "false") == 0) fprintf(out, "    LOAD  R%d, #0\n", reg);
    else if (is_literal(operand))           fprintf(out, "    LOAD  R%d, #%s\n", reg, operand);
    else                                    fprintf(out, "    LOAD  R%d, %s\n", reg, operand);
}

static const char *machine_op(const char *op)
{
    if (strcmp(op, "+") == 0)  return "ADD";
    if (strcmp(op, "-") == 0)  return "SUB";
    if (strcmp(op, "*") == 0)  return "MUL";
    if (strcmp(op, "/") == 0)  return "DIV";
    if (strcmp(op, "%") == 0)  return "MOD";
    if (strcmp(op, "<") == 0)  return "CMPLT";
    if (strcmp(op, ">") == 0)  return "CMPGT";
    if (strcmp(op, "<=") == 0) return "CMPLE";
    if (strcmp(op, ">=") == 0) return "CMPGE";
    if (strcmp(op, "==") == 0) return "CMPEQ";
    if (strcmp(op, "!=") == 0) return "CMPNE";
    if (strcmp(op, "&&") == 0) return "AND";
    if (strcmp(op, "||") == 0) return "OR";
    return "???";
}

static char names[MAX_NAMES][64];
static int  name_count;

static void remember(const char *s)
{
    if (is_literal(s)) return;
    for (int i = 0; i < name_count; i++)
        if (strcmp(names[i], s) == 0) return;
    if (name_count < MAX_NAMES) snprintf(names[name_count++], 64, "%s", s);
}

static void collect_names(void)
{
    name_count = 0;
    for (int i = 0; i < opt_count(); i++) {
        Words w;
        split(opt_line(i), &w);
        if (w.n >= 3 && strcmp(w.word[1], "=") == 0) {
            remember(w.word[0]);
            for (int k = 2; k < w.n; k += 2) {
                const char *s = w.word[k];
                if (s[0] == '!' && s[1]) s++;
                if (k == 2 || w.n == 5) remember(s);
            }
        } else if (w.n == 2 && (strcmp(w.word[0], "print") == 0 || strcmp(w.word[0], "write") == 0)) {
            remember(w.word[1]);
        } else if (w.n == 2 && strcmp(w.word[0], "read") == 0) {
            remember(w.word[1]);
        } else if (w.n >= 2 && strcmp(w.word[0], "printf") == 0) {
            for (int k = 2; k < w.n; ++k) remember(w.word[k]);
        } else if (w.n == 4 && strcmp(w.word[0], "ifFalse") == 0) {
            remember(w.word[1]);
        }
    }
}

void codegen_print(FILE *out)
{
    collect_names();
    fprintf(out, "; target code for a simple register