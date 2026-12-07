#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

Node *ast_new(NodeKind kind, int line)
{
    Node *n = calloc(1, sizeof(Node));
    if (!n) {
        fprintf(stderr, "Fatal: out of memory\n");
        exit(1);
    }
    n->kind = kind;
    n->line = line;
    n->type = T_UNKNOWN;
    return n;
}

Node *ast_int_val(long value, int line)
{
    Node *n = ast_new(N_INT_VAL, line);
    n->ival = value;
    return n;
}

Node *ast_float_val(double value, int line)
{
    Node *n = ast_new(N_FLOAT_VAL, line);
    n->fval = value;
    return n;
}

Node *ast_bool(int value, int line)
{
    Node *n = ast_new(N_BOOL, line);
    n->bval = value;
    return n;
}

Node *ast_var(char *name, int line)
{
    Node *n = ast_new(N_VAR, line);
    n->name = name;
    return n;
}

Node *ast_unary(Op op, Node *operand, int line)
{
    Node *n = ast_new(N_UNARY, line);
    n->op = op;
    n->a = operand;
    return n;
}

Node *ast_binary(Op op, Node *left, Node *right, int line)
{
    Node *n = ast_new(N_BINARY, line);
    n->op = op;
    n->a = left;
    n->b = right;
    return n;
}

Node *ast_decl(Type type, char *name, Node *init, int line)
{
    Node *n = ast_new(N_DECL, line);
    n->type = type;
    n->name = name;
    n->a = init;
    return n;
}

Node *ast_assign(char *name, Node *value, int line)
{
    Node *n = ast_new(N_ASSIGN, line);
    n->name = name;
    n->a = value;
    return n;
}

Node *ast_if(Node *cond, Node *then_block, Node *else_part, int line)
{
    Node *n = ast_new(N_IF, line);
    n->a = cond;
    n->b = then_block;
    n->c = else_part;
    return n;
}

Node *ast_while(Node *cond, Node *body, int line)
{
    Node *n = ast_new(N_WHILE, line);
    n->a = cond;
    n->b = body;
    return n;
}

Node *ast_print(Node *expr, int line)
{
    return ast_output(expr, 1, line);
}

Node *ast_output(Node *items, int newline, int line)
{
    Node *n = ast_new(N_PRINT, line);
    n->a = items;
    n->bval = newline;
    return n;
}

Node *ast_printf(char *format, Node *args, int line)
{
    Node *n = ast_new(N_PRINT, line);
    n->text = format;
    n->a = args;
    return n;
}

Node *ast_input(Node *vars, int line)
{
    Node *n = ast_new(N_INPUT, line);
    n->a = vars;
    return n;
}

Node *ast_string(char *text, int line)
{
    Node *n = ast_new(N_STRING, line);
    n->text = text;
    return n;
}

Node *ast_block(Node *stmts, int line)
{
    Node *n = ast_new(N_BLOCK, line);
    n->a = stmts;
    return n;
}

Node *ast_append(Node *list, Node *stmt)
{
    if (!stmt)
        return list;
    if (!list)
        return stmt;
    Node *p = list;
    while (p->next)
        p = p->next;
    p->next = stmt;
    return list;
}


const char *type_name(Type t)
{
    switch (t) {
    case T_INT:   return "int";
    case T_FLOAT: return "float";
    case T_DOUBLE: return "double";
    case T_BOOL:  return "bool";
    case T_ERROR: return "<error>";
    default:      return "<unknown>";
    }
}

const char *op_symbol(Op op)
{
    switch (op) {
    case OP_ADD: return "+";
    case OP_SUB: return "-";
    case OP_MUL: return "*";
    case OP_DIV: return "/";
    case OP_MOD: return "%";
    case OP_LT:  return "<";
    case OP_GT:  return ">";
    case OP_LE:  return "<=";
    case OP_GE:  return ">=";
    case OP_EQ:  return "==";
    case OP_NE:  return "!=";
    case OP_AND: return "&&";
    case OP_OR:  return "||";
    case OP_NOT: return "!";
    }
    return "?";
}

static int is_expression(const Node *n)
{
    switch (n->kind) {
    case N_BINARY: case N_UNARY: case N_INT_VAL: 
    case N_FLOAT_VAL: case N_DOUBLE_VAL:
    case N_BOOL: case N_VAR: return 1;
    default: return 0;
    }
}

static void describe(const Node *n, char *buf, size_t size)
{
    int len = 0;

    switch (n->kind) {
    case N_PROGRAM:   len = snprintf(buf, size, "Program"); break;
    case N_BLOCK:     len = snprintf(buf, size, "Block"); break;
    case N_DECL:      len = snprintf(buf, size, "Decl %s %s", type_name(n->type), n->name); break;
    case N_ASSIGN:    len = snprintf(buf, size, "Assign %s", n->name); break;
    case N_IF:        len = snprintf(buf, size, "If"); break;
    case N_WHILE:     len = snprintf(buf, size, "While"); break;
    case N_PRINT:     len = snprintf(buf, size, "Print"); break;
    case N_INPUT:     len = snprintf(buf, size, "Input"); break;
    case N_BINARY:    len = snprintf(buf, size, "BinaryOp %s", op_symbol(n->op)); break;
    case N_UNARY:     len = snprintf(buf, size, "UnaryOp %s", op_symbol(n->op)); break;
    case N_INT_VAL:   len = snprintf(buf, size, "IntLit %ld", n->ival); break;
    case N_FLOAT_VAL: len = snprintf(buf, size, "FloatLit %g", n->fval); break;
    case N_BOOL:  len = snprintf(buf, size, "BoolLit %s", n->bval ? "true" : "false"); break;
    case N_VAR:       len = snprintf(buf, size, "Var %s", n->name); break;
    case N_STRING:len = snprintf(buf, size, "StringLiteral"); break;
    }
    if (len < 0 || (size_t)len >= size)
        return;                                  

    if (is_expression(n)) {
        if (n->type != T_UNKNOWN)
            snprintf(buf + len, size - len, " [%s]", type_name(n->type));
    } else if (n->kind != N_PROGRAM && n->kind != N_BLOCK) {
        snprintf(buf + len, size - len, " (line %d)", n->line);
    }
}

static void pad(FILE *out, int depth)
{
    for (int i = 0; i < depth; i++)
        fputs("  ", out);
}

static void print_node(const Node *n, int depth, FILE *out);

static void print_role(const char *role, const Node *child, int depth, FILE *out)
{
    if (!child)
        return;
    pad(out, depth);
    fprintf(out, "%s:\n", role);
    print_node(child, depth + 1, out);
}

static void print_node(const Node *n, int depth, FILE *out)
{
    char label[256];

    describe(n, label, sizeof label);
    pad(out, depth);
    fprintf(out, "%s\n", label);

    switch (n->kind) {
    case N_PROGRAM:
    case N_BLOCK:
        for (const Node *s = n->a; s; s = s->next)
            print_node(s, depth + 1, out);
        break;
    case N_DECL:
    case N_ASSIGN:
    case N_PRINT:
    case N_INPUT:
    case N_UNARY:
        if (n->a) { for (const Node *x = n->a; x; x = x->next) print_node(x, depth + 1, out); }
        break;
    case N_BINARY:
        print_node(n->a, depth + 1, out);
        print_node(n->b, depth + 1, out);
        break;
    case N_IF:
        print_role("condition", n->a, depth + 1, out);
        print_role("then", n->b, depth + 1, out);
        print_role("else", n->c, depth + 1, out);
        break;
    case N_WHILE:
        print_role("condition", n->a, depth + 1, out);
        print_role("body", n->b, depth + 1, out);
        break;
    default:
        break;
    }
}

void ast_print_tree(const Node *root, FILE *out)
{
    if (root)
        print_node(root, 0, out);
}

static int dot_counter;

static int dot_node(const Node *n, FILE *out);

static void dot_edge(FILE *out, int from, const Node *child, const char *role)
{
    if (!child)
        return;
    int to = dot_node(child, out);
    if (role)
        fprintf(out, "  n%d -> n%d [label=\"%s\"];\n", from, to, role);
    else
        fprintf(out, "  n%d -> n%d;\n", from, to);
}

static int dot_node(const Node *n, FILE *out)
{
    char label[256];
    int id = dot_counter++;

    describe(n, label, sizeof label);
    fprintf(out, "  n%d [label=\"%s\", shape=box];\n", id, label);

    switch (n->kind) {
    case N_PROGRAM:
    case N_BLOCK:
        for (const Node *s = n->a; s; s = s->next)
            dot_edge(out, id, s, NULL);
        break;
    case N_DECL:
    case N_ASSIGN:
    case N_PRINT: case N_INPUT:
        for (const Node *x = n->a; x; x = x->next) dot_edge(out, id, x, NULL);
        break;
    case N_UNARY:
        dot_edge(out, id, n->a, NULL);
        break;
    case N_BINARY:
        dot_edge(out, id, n->a, "left");
        dot_edge(out, id, n->b, "right");
        break;
    case N_IF:
        dot_edge(out, id, n->a, "condition");
        dot_edge(out, id, n->b, "then");
        dot_edge(out, id, n->c, "else");
        break;
    case N_WHILE:
        dot_edge(out, id, n->a, "condition");
        dot_edge(out, id, n->b, "body");
        break;
    default:
        break;
    }
    return id;
}

void ast_print_dot(const Node *root, FILE *out)
{
    dot_counter = 0;
    fputs("digraph AST {\n  node [fontname=\"Helvetica\"];\n", out);
    if (root)
        dot_node(root, out);
    fputs("}\n", out);
}


void ast_free(Node *n)
{
    while (n) {
        Node *next = n->next;
        ast_free(n->a);
        ast_free(n->b);
        ast_free(n->c);
        free(n->name);
        free(n->uname);
        free(n->text);
        free(n);
        n = next;
    }
}
