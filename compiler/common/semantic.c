#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "semantic.h"
#include "symbol_table.h"
#include "error.h"

static int is_numeric(Type t)
{
    return t == T_INT || t == T_FLOAT;
}

static void sem_error(int line, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

static void sem_error(int line, const char *fmt, ...)
{
    char msg[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    report_error(ERR_SEMANTIC, line, "%s", msg);
}

static Symbol *resolve(const char *name, int line)
{
    Symbol *s = st_lookup(name);
    if (s)
        return s;

    Symbol *gone = st_find_out_of_scope(name);
    if (gone)
        sem_error(line, "Scope violation: '%s' (declared on line %d) is not visible here; "
                        "its block has already ended", name, gone->line);
    else
        sem_error(line, "Undeclared variable '%s'", name);
    return NULL;
}

static Type check_expr(Node *e);
static void check_stmt(Node *s);

static void check_list(Node *first)
{
    for (Node *s = first; s; s = s->next)
        check_stmt(s);
}

static void check_assignable(const char *var, Type target, Type value, int line)
{
    if (value == T_ERROR || target == value)
        return;
    if (target == T_FLOAT && value == T_INT)
        return;

    if (value == T_BOOL)
        sem_error(line, "Invalid assignment: cannot assign a bool expression to %s variable '%s'",
                  type_name(target), var);
    else if (target == T_BOOL)
        sem_error(line, "Type mismatch: cannot assign %s expression to bool variable '%s'",
                  type_name(value), var);
    else
        sem_error(line, "Type mismatch: cannot assign float expression to int variable '%s' "
                        "(possible loss of data)", var);
}

static Type check_binary(Node *e)
{
    Type lt = check_expr(e->a);
    Type rt = check_expr(e->b);
    int bad_operand = (lt == T_ERROR || rt == T_ERROR);
    const char *op = op_symbol(e->op);

    switch (e->op) {
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        if (bad_operand)
            return T_ERROR;
        if (!is_numeric(lt) || !is_numeric(rt)) {
            sem_error(e->line, "Invalid expression: operator '%s' needs int or float operands, found %s and %s",
                      op, type_name(lt), type_name(rt));
            return T_ERROR;
        }
        return (lt == T_FLOAT || rt == T_FLOAT) ? T_FLOAT : T_INT;

    case OP_MOD:
        if (bad_operand)
            return T_ERROR;
        if (lt != T_INT || rt != T_INT) {
            sem_error(e->line, "Invalid expression: operator '%%' needs int operands, found %s and %s",
                      type_name(lt), type_name(rt));
            return T_ERROR;
        }
        return T_INT;

    case OP_LT: case OP_GT: case OP_LE: case OP_GE:
        if (!bad_operand && (!is_numeric(lt) || !is_numeric(rt)))
            sem_error(e->line, "Invalid expression: relational operator '%s' needs int or float operands, found %s and %s",
                      op, type_name(lt), type_name(rt));
        return T_BOOL;

    case OP_EQ: case OP_NE:
        if (!bad_operand && !((is_numeric(lt) && is_numeric(rt)) || (lt == T_BOOL && rt == T_BOOL)))
            sem_error(e->line, "Invalid expression: cannot compare %s with %s using '%s'",
                      type_name(lt), type_name(rt), op);
        return T_BOOL;

    case OP_AND: case OP_OR:
        if (!bad_operand && (lt != T_BOOL || rt != T_BOOL))
            sem_error(e->line, "Invalid expression: logical operator '%s' needs bool operands, found %s and %s "
                               "(use a comparison such as x > 0)", op, type_name(lt), type_name(rt));
        return T_BOOL;

    default:
        return T_ERROR;
    }
}

static Type check_expr(Node *e)
{
    Type result = T_ERROR;

    switch (e->kind) {
    case N_INT_VAL:   result = T_INT;   break;
    case N_FLOAT_VAL: result = T_FLOAT; break;
    case N_BOOL:  result = T_BOOL;  break;

    case N_VAR: {
        Symbol *s = resolve(e->name, e->line);
        if (s) {
            e->uname = strdup(s->uname);
            result = s->type;
        }
        break;
    }

    case N_UNARY: {
        Type t = check_expr(e->a);
        if (t != T_BOOL && t != T_ERROR)
            sem_error(e->line, "Invalid expression: operator '!' needs a bool operand, found %s", type_name(t));
        result = T_BOOL;
        break;
    }

    case N_BINARY:
        result = check_binary(e);
        break;

    default:
        break;
    }

    e->type = result;
    return result;
}

static void check_condition(const char *construct, Node *cond, int line)
{
    Type t = check_expr(cond);
    if (t != T_BOOL && t != T_ERROR)
        sem_error(line, "The condition of '%s' must be bool, found %s", construct, type_name(t));
}

static void check_stmt(Node *s)
{
    switch (s->kind) {
    case N_BLOCK:
        st_enter_scope();
        check_list(s->a);
        st_exit_scope();
        break;

    case N_DECL: {
        Type init_type = T_UNKNOWN;
        Symbol *existing = NULL;

        if (s->a)
            init_type = check_expr(s->a);

        Symbol *sym = st_insert(s->name, s->type, s->line, &existing);
        if (!sym) {
            sem_error(s->line, "Redeclaration of '%s' in the same scope (first declared on line %d)",
                      s->name, existing->line);
        } else {
            s->uname = strdup(sym->uname);
            if (s->a)
                check_assignable(s->name, s->type, init_type, s->line);
        }
        break;
    }

    case N_ASSIGN: {
        Symbol *sym = resolve(s->name, s->line);
        Type value_type = check_expr(s->a);
        if (sym) {
            s->uname = strdup(sym->uname);
            check_assignable(s->name, sym->type, value_type, s->line);
        }
        break;
    }

    case N_IF:
        check_condition("if", s->a, s->line);
        check_stmt(s->b);
        if (s->c)
            check_stmt(s->c);
        break;

    case N_WHILE:
        check_condition("while", s->a, s->line);
        check_stmt(s->b);
        break;

    case N_PRINT:
        if (s->text) {
            int expected = 0;
            for (const char *p = s->text; *p; ++p) {
                if (*p == '%' && p[1]) {
                    if (p[1] == '%') { ++p; continue; }
                    if (p[1] == 'd' || p[1] == 'i' || p[1] == 'f' || p[1] == 'c') { ++expected; ++p; }
                    else if (p[1] == 'l' && p[2] == 'f') { ++expected; p += 2; }
                    else sem_error(s->line, "Unsupported printf format specifier near '%.2s'", p);
                }
            }
            int actual = 0;
            const char *fp = s->text;
            for (Node *a = s->a; a; a = a->next) {
                Type t = check_expr(a);
                while (*fp) {
                    if (*fp++ == '%') {
                        if (*fp == '%') { ++fp; continue; }
                        char spec = *fp++;
                        if (spec == 'l' && *fp == 'f') spec = *fp++;
                        if ((spec == 'd' || spec == 'i' || spec == 'c') && t != T_INT && t != T_ERROR)
                            sem_error(a->line, "printf %%%c requires an int argument, found %s", spec, type_name(t));
                        if (spec == 'f' && t != T_FLOAT && t != T_DOUBLE && t != T_ERROR)
                            sem_error(a->line, "printf %%f requires a floating-point argument, found %s", type_name(t));
                        break;
                    }
                }
                ++actual;
            }
            if (actual != expected) sem_error(s->line, "printf has %d format specifier(s) but %d argument(s)", expected, actual);
        } else {
            for (Node *a = s->a; a; a = a->next)
                if (a->kind != N_STRING) check_expr(a);
        }
        break;

    case N_INPUT: {
        int expected = 0;
        if (s->text) {
            for (const char *p = s->text; *p; ++p) {
                if (*p == '%' && p[1]) {
                    if (p[1] == '%') { ++p; continue; }
                    if (p[1] == 'd' || p[1] == 'i' || p[1] == 'f') { ++expected; ++p; }
                    else if (p[1] == 'l' && p[2] == 'f') { ++expected; p += 2; }
                    else sem_error(s->line, "Unsupported scanf format specifier near '%.2s'", p);
                }
            }
        }
        int actual = 0;
        for (Node *a = s->a; a; a = a->next) {
            Symbol *sym = resolve(a->name, a->line);
            if (sym) {
                a->uname = strdup(sym->uname);
                if (s->text) {
                    const char *p = s->text;
                    int index = 0;
                    while (*p && index <= actual) {
                        if (*p++ == '%') {
                            if (*p == '%') { ++p; continue; }
                            if (index++ == actual) {
                                if ((*p == 'd' || *p == 'i') && sym->type != T_INT)
                                    sem_error(a->line, "scanf %%d requires an int variable, but '%s' is %s", a->name, type_name(sym->type));
                                if (*p == 'f' && sym->type != T_FLOAT)
                                    sem_error(a->line, "scanf %%f requires a float variable, but '%s' is %s", a->name, type_name(sym->type));
                                if (*p == 'l' && p[1] == 'f' && sym->type != T_DOUBLE) 
                                   sem_error(a->line,"scanf %%lf requires a double variable, but '%s' is %s",a->name, type_name(sym->type));
                                break;
                            }
                            if (*p == 'l' && p[1] == 'f') ++p;
                            ++p;
                        }
                    }
                }
            }
            ++actual;
        }
        if (s->text && actual != expected)
            sem_error(s->line, "scanf has %d format specifier(s) but %d input variable(s)", expected, actual);
        break;
    }

    default:
        break;
    }
}

int semantic_analyze(Node *program)
{
    st_init();
    st_enter_scope();
    check_list(program->a);
    st_exit_scope();
    return error_count(ERR_SEMANTIC);
}