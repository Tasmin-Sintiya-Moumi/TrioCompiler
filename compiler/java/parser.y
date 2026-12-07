<<<<<<< HEAD

=======
>>>>>>> 687b733 (fixed code)
%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "error.h"

int yylex(void);
void yyerror(const char *msg);

Node *ast_root = NULL;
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

%token <ival> INT_LIT   "integer literal"
%token <fval> FLOAT_LIT "floating-point literal"
%token <sval> IDENT     "identifier"
%token <sval> STRING_LIT "string literal" INPUT_INT INPUT_DOUBLE
%token AND "&&"  OR "||"  EQ "=="  NE "!="  LE "<="  GE ">="
%token INT_KW "keyword int"  FLOAT_KW "keyword float"  BOOL_KW "keyword boolean"  VOID "keyword void"
%token IF "keyword if"  ELSE "keyword else"  WHILE "keyword while"
%token PUBLIC "keyword public"  CLASS "keyword class"  STATIC "keyword static"
%token MAIN "main"  STRING_KW "String"  PRINTLN "System.out.println" PRINT "System.out.print"
%token TRUE_KW "true"  FALSE_KW "false"

%left OR
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%right '!'

%type <node> stmt_list stmt decl_stmt declarator_list declarator assign_stmt if_stmt while_stmt print_stmt block expr main_method
%type <type> type_spec

%%

program
    : PUBLIC CLASS IDENT '{' main_method '}'
        { free($3); ast_root = ast_new(N_PROGRAM, 1); ast_root->a = $5; }
    ;

main_method
    : PUBLIC STATIC VOID MAIN '(' STRING_KW '[' ']' IDENT ')' block
        { free($9); $$ = $11; }
    ;

stmt_list
<<<<<<< HEAD
    : /* empty */               { $$ = NULL; }
=======
    :                           { $$ = NULL; }
>>>>>>> 687b733 (fixed code)
    | stmt_list stmt            { $$ = ast_append($1, $2); }
    ;

stmt
    : decl_stmt
    | assign_stmt
    | if_stmt
    | while_stmt
    | print_stmt
    | block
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
    | IDENT '=' INPUT_INT               { free($3); $$ = ast_append(ast_decl(T_UNKNOWN, $1, NULL, @1.first_line), ast_input(ast_var(strdup($1), @1.first_line), @1.first_line)); }
    | IDENT '=' INPUT_DOUBLE            { free($3); $$ = ast_append(ast_decl(T_UNKNOWN, $1, NULL, @1.first_line), ast_input(ast_var(strdup($1), @1.first_line), @1.first_line)); }
    ;

type_spec
    : INT_KW                    { $$ = T_INT; }
    | FLOAT_KW                  { $$ = T_FLOAT; }
    | BOOL_KW                   { $$ = T_BOOL; }
    ;

assign_stmt
    : IDENT '=' expr ';'        { $$ = ast_assign($1, $3, @1.first_line); }
    | IDENT '=' INPUT_INT ';'   { free($3); $$ = ast_input(ast_var($1, @1.first_line), @1.first_line); }
    | IDENT '=' INPUT_DOUBLE ';'{ free($3); $$ = ast_input(ast_var($1, @1.first_line), @1.first_line); }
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
    : PRINTLN '(' expr ')' ';' { $$ = ast_print($3, @1.first_line); }
    | PRINT '(' expr ')' ';'   { $$ = ast_output($3, 0, @1.first_line); }
    | PRINTLN '(' STRING_LIT '+' expr ')' ';'
        { $$ = ast_output(ast_append(ast_string($3, @1.first_line), $5), 1, @1.first_line); }
    | PRINT '(' STRING_LIT '+' expr ')' ';'
        { $$ = ast_output(ast_append(ast_string($3, @1.first_line), $5), 0, @1.first_line); }
    | PRINTLN '(' STRING_LIT ')' ';'
        { $$ = ast_print(ast_string($3, @1.first_line), @1.first_line); }
    | PRINT '(' STRING_LIT ')' ';'
        { $$ = ast_output(ast_string($3, @1.first_line), 0, @1.first_line); }
    ;

block
    : '{' stmt_list '}'         { $$ = ast_block($2, @1.first_line); }
    ;

expr
    : INT_LIT                   { $$ = ast_int_lit($1, @1.first_line); }
    | FLOAT_LIT                 { $$ = ast_float_lit($1, @1.first_line); }
    | TRUE_KW                   { $$ = ast_bool_lit(1, @1.first_line); }
    | FALSE_KW                  { $$ = ast_bool_lit(0, @1.first_line); }
    | IDENT                     { $$ = ast_var($1, @1.first_line); }
    | '(' expr ')'              { $$ = $2; }
    | '!' expr                  { $$ = ast_unary(OP_NOT, $2, @1.first_line); }
    | expr '+' expr             { $$ = ast_binary(OP_ADD, $1, $3, @2.first_line); }
    | expr '-' expr             { $$ = ast_binary(OP_SUB, $1, $3, @2.first_line); }
    | expr '*' expr             { $$ = ast_binary(OP_MUL, $1, $3, @2.first_line); }
    | expr '/' expr             { $$ = ast_binary(OP_DIV, $1, $3, @2.first_line); }
    | expr '%' expr             { $$ = ast_binary(OP_MOD, $1, $3, @2.first_line); }
    | expr '<' expr             { $$ = ast_binary(OP_LT,  $1, $3, @2.first_line); }
    | expr '>' expr             { $$ = ast_binary(OP_GT,  $1, $3, @2.first_line); }
    | expr LE expr              { $$ = ast_binary(OP_LE,  $1, $3, @2.first_line); }
    | expr GE expr              { $$ = ast_binary(OP_GE,  $1, $3, @2.first_line); }
    | expr EQ expr              { $$ = ast_binary(OP_EQ,  $1, $3, @2.first_line); }
    | expr NE expr              { $$ = ast_binary(OP_NE,  $1, $3, @2.first_line); }
    | expr AND expr             { $$ = ast_binary(OP_AND, $1, $3, @2.first_line); }
    | expr OR expr              { $$ = ast_binary(OP_OR,  $1, $3, @2.first_line); }
    ;

%%

void yyerror(const char *msg)
{
    const char *text = msg;
    if (strncmp(text, "syntax error, ", 14) == 0)
        text += 14;
    report_error(ERR_SYNTAX, yylloc.first_line, "%s", text);
<<<<<<< HEAD
}
=======
}
>>>>>>> 687b733 (fixed code)
