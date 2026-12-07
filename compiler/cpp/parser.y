%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "error.h"

int yylex(void);
void yyerror(const char *s);

Node *ast_root = NULL;

static char *decode_string(const char *raw)
{
    size_t n = strlen(raw);
    if (n < 2) return strdup("");
    char *out = malloc(n + 1);
    if (!out) { fprintf(stderr, "Out of memory\n"); exit(2); }
    size_t j = 0;
    for (size_t i = 1; i + 1 < n; ++i) {
        if (raw[i] == '\\' && i + 2 < n) {
            ++i;
            switch (raw[i]) {
            case 'n': out[j++] = '\n'; break;
            case 't': out[j++] = '\t'; break;
            case 'r': out[j++] = '\r'; break;
            case '0': out[j++] = '\0'; break;
            case '\\': out[j++] = '\\'; break;
            case '"': out[j++] = '"'; break;
            case '\'': out[j++] = '\''; break;
            default: out[j++] = raw[i]; break;
            }
        } else out[j++] = raw[i];
    }
    out[j] = '\0';
    return out;
}
%}

%code requires {
#include "ast.h"
}

%locations
%error-verbose
%expect 0

%union {
    long   ival;
    double fval;
    char  *sval;
    Type   type;
    Node  *node;
}

%token <ival> INT_VAL   "integer literal"
%token <fval> FLOAT_VAL "float literal"
%token <sval> IDENT     "identifier"
%token AND "&&"  OR "||"  EQ "=="  NE "!="  LE "<="  GE ">="
%token INT "keyword int"  FLOAT "keyword float"  BOOL "keyword bool"  DOUBLE "keyword double" VOID "keyword void"
%token IF "keyword if"  ELSE "keyword else"  WHILE "keyword while"  RETURN "keyword return"
%token MAIN "main"  USING "keyword using"  NAMESPACE "keyword namespace"  STD "std"
%token COUT "cout"  CIN "cin"  ENDL "endl"  SHL "<<"  SHR ">>"
%token <sval> STRING "string literal"
%token TRUE "true"  FALSE "false"

%left OR
%left AND
%left EQ NE
%left LT GT LE GE
%left '+' '-'
%left '*' '/' '%'
%right NOT

%type <node> stmt_list stmt decl_stmt declarator_list declarator assign_stmt if_stmt while_stmt print_stmt input_stmt output_items output_item input_items block expr main_function
%type <type> type_spec

%%

program
    : using_opt main_function   { ast_root = ast_new(N_PROGRAM, 1); ast_root->a = $2; }
    ;

using_opt
    :
    | USING NAMESPACE STD ';'
    ;

main_function
    : INT_KW MAIN '(' ')' block         { $$ = $5; }
    | INT_KW MAIN '(' VOID ')' block    { $$ = $6; }
    ;

stmt_list
    :                           { $$ = NULL; }
    | stmt_list stmt            { $$ = ast_append($1, $2); }
    ;

stmt
    : decl_stmt
    | assign_stmt
    | if_stmt
    | while_stmt
    | print_stmt
    | input_stmt
    | block
    | RETURN expr ';'           { ast_free($2); $$ = NULL; }
    | error ';'                 { yyerrok; $$ = NULL; }
    ;

decl_stmt
    : type_spec declarator_list ';'
        {
            $$ = $2;
            for (Node *p = $$; p; p = p->next) p->type = $1;
        }
    ;

declarator_list
    : declarator                         { $$ = $1; }
    | declarator_list ',' declarator    { $$ = ast_append($1, $3); }
    ;

declarator
    : IDENT                             { $$ = ast_decl(T_UNKNOWN, $1, NULL, @1.first_line); }
    | IDENT '=' expr                    { $$ = ast_decl(T_UNKNOWN, $1, $3, @1.first_line); }
    ;

type_spec
    : INT                    { $$ = T_INT; }
    | FLOAT                  { $$ = T_FLOAT; }
    | DOUBLE                 { $$ = T_DOUBLE; }
    | BOOL                   { $$ = T_BOOL; }
    ;

assign_stmt
    : IDENT '=' expr ';'        { $$ = ast_assign($1, $3, @1.first_line); }
    ;

if_stmt
    : IF '(' expr ')' block
        { $$ = ast_if($3, $5, NULL, @1.first_line); }
    | IF '(' expr ')' block ELSE block
        { $$ = ast_if($3, $5, $7, @1.first_line); }
    | IF '(' expr ')' block ELSE if_stmt
        { $$ = ast_if($3, $5, $7, @1.first_line); }
    ;

while_stmt
    : WHILE '(' expr ')' block  { $$ = ast_while($3, $5, @1.first_line); }
    ;

print_stmt
    : COUT output_items ';'          { $$ = ast_output($2, 0, @1.first_line); }
    ;

output_items
    : SHL output_item                { $$ = $2; }
    | output_items SHL output_item   { $$ = ast_append($1, $3); }
    | output_items SHL ENDL          { $$ = ast_append($1, ast_string("\n", @3.first_line)); }
    ;

output_item
    : expr                           { $$ = $1; }
    | STRING_LIT                     { char *v = decode_string($1); free($1); $$ = ast_string(v, @1.first_line); }
    ;

input_stmt
    : CIN input_items ';'            { $$ = ast_input($2, @1.first_line); }
    ;

input_items
    : SHR IDENT                      { $$ = ast_var($2, @2.first_line); }
    | input_items SHR IDENT          { $$ = ast_append($1, ast_var($3, @3.first_line)); }
    ;

block
    : '{' stmt_list '}'         { $$ = ast_block($2, @1.first_line); }
    ;

expr
    : INT_VAL                   { $$ = ast_int_lit($1, @1.first_line); }
    | FLOAT_VAL                 { $$ = ast_float_lit($1, @1.first_line); }
    | TRUE                      { $$ = ast_bool_lit(1, @1.first_line); }
    | FALSE                     { $$ = ast_bool_lit(0, @1.first_line); }
    | IDENT                     { $$ = ast_var($1, @1.first_line); }
    | '(' expr ')'              { $$ = $2; }
    | NOT expr                  { $$ = ast_unary(OP_NOT, $2, @1.first_line); }
    | expr '+' expr             { $$ = ast_binary(OP_ADD, $1, $3, @2.first_line); }
    | expr '-' expr             { $$ = ast_binary(OP_SUB, $1, $3, @2.first_line); }
    | expr '*' expr             { $$ = ast_binary(OP_MUL, $1, $3, @2.first_line); }
    | expr '/' expr             { $$ = ast_binary(OP_DIV, $1, $3, @2.first_line); }
    | expr '%' expr             { $$ = ast_binary(OP_MOD, $1, $3, @2.first_line); }
    | expr LT expr             { $$ = ast_binary(OP_LT,  $1, $3, @2.first_line); }
    | expr GT expr             { $$ = ast_binary(OP_GT,  $1, $3, @2.first_line); }
    | expr LE expr              { $$ = ast_binary(OP_LE,  $1, $3, @2.first_line); }
    | expr GE expr              { $$ = ast_binary(OP_GE,  $1, $3, @2.first_line); }
    | expr EQ expr              { $$ = ast_binary(OP_EQ,  $1, $3, @2.first_line); }
    | expr NE expr              { $$ = ast_binary(OP_NE,  $1, $3, @2.first_line); }
    | expr AND expr             { $$ = ast_binary(OP_AND, $1, $3, @2.first_line); }
    | expr OR expr              { $$ = ast_binary(OP_OR,  $1, $3, @2.first_line); }
    ;

%%

void yyerror(const char *s)
{
    const char *text = s;
    if (strncmp(text, "syntax error, ", 14) == 0)
        text += 14;
    report_error(ERR_SYNTAX, yylloc.first_line, "%s", text);
}