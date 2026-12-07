#ifndef AST_H
#define AST_H

#include <stdio.h>

typedef enum {
    T_UNKNOWN = 0,
    T_INT,
    T_FLOAT,
    T_DOUBLE,
    T_BOOL,
    T_ERROR
} Type;

typedef enum {
    N_PROGRAM, N_BLOCK, N_DECL, N_ASSIGN, N_IF, N_WHILE, N_PRINT,
    N_BINARY, N_UNARY, N_INT_VAL, N_FLOAT_VAL, N_BOOL, N_VAR, N_STRING, N_INPUT
} NodeKind;

typedef enum {
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_LT, OP_GT, OP_LE, OP_GE, OP_EQ, OP_NE,
    OP_AND, OP_OR, OP_NOT
} Op;

typedef struct Node {
    NodeKind kind;
    int line;
    Type type;
    Op op;
    char *name;
    char *uname;
    char *text;
    long ival;
    double fval;
    int bval;
    struct Node *a, *b, *c;
    struct Node *next;
} Node;

Node *ast_new(NodeKind kind, int line);
Node *ast_int_val(long value, int line);
Node *ast_float_val(double value, int line);
Node *ast_bool(int value, int line);
Node *ast_var(char *name, int line);
Node *ast_unary(Op op, Node *operand, int line);
Node *ast_binary(Op op, Node *left, Node *right, int line);
Node *ast_decl(Type type, char *name, Node *init, int line);
Node *ast_assign(char *name, Node *value, int line);
Node *ast_if(Node *cond, Node *then_block, Node *else_part, int line);
Node *ast_while(Node *cond, Node *body, int line);
Node *ast_print(Node *expr, int line);
Node *ast_output(Node *items, int newline, int line);
Node *ast_printf(char *format, Node *args, int line);
Node *ast_input(Node *vars, int line);
Node *ast_string(char *text, int line);
Node *ast_block(Node *stmts, int line);
Node *ast_append(Node *list, Node *stmt);

void ast_print_tree(const Node *root, FILE *out);
void ast_print_dot(const Node *root, FILE *out);

const char *type_name(Type t);
const char *op_symbol(Op op);
void ast_free(Node *n);

#endif