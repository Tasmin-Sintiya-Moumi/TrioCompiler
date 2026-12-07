
%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "error.h"

int yylex(void);
void yyerror(const char *s);
extern int yylineno;

Node *ast_root = NULL;

static char *decode_string(const char *raw)
{
    size_t n = strlen(raw);
    if (n < 2) return strdup("");

    char *out = malloc(n + 1);
    if (!out) {
        fprintf(stderr, "Out of memory\n");
        exit(2);
    }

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
        } else {
            out[j++] = raw[i];
        }
    }

    out[j] = '\0';
    return out;
}
%}

%code requires {
#include "ast.h"
}

%error-verbose
%expect 0

%union {
    long ival;
    double fval;
    char *sval;
    Type type;
    Node *node;
}

%token INT FLOAT BOOL
%token IF WHILE PRINT
%token PRINTF SCANF RETURN
%token TRUE FALSE

%token <ival> INTEGER_VAL
%token <fval> FLOAT_VAL
%token <sval> ID STRING_LIT

%token EQ NE LE GE LT GT ASSIGN
%token AND OR

%left OR
%left AND
%left EQ NE
%left LT GT LE GE
%left '+' '-'
%left '*' '/' '%'
%right '!'

%nonassoc IF_WITHOUT_ELSE
%nonassoc ELSE

%type <node> main_function
%type <node> stmt_list stmt
%type <node> decl_stmt declarator_list declarator
%type <node> assign_stmt if_stmt while_stmt
%type <node> print_stmt printf_stmt scanf_stmt
%type <node> printf_args_opt printf_args input_args
%type <node> block expr
%type <type> type_spec

%%

program
    : main_function
      {
          ast_root = ast_new(N_PROGRAM, 1);
          ast_root->a = $1;
      }
    ;

main_function
    : INT ID '(' ')' block
      {
          free($2);
          $$ = $5;
      }
    | INT ID '(' ID ')' block
      {
          free($2);
          free($4);
          $$ = $6;
      }
    ;

stmt_list
    :
    {
        $$ = NULL;
    }
    | stmt_list stmt
    {
        $$ = ast_append($1, $2);
    }
    ;

stmt
    : decl_stmt
    | assign_stmt
    | if_stmt
    | while_stmt
    | print_stmt
    | printf_stmt
    | scanf_stmt
    | block
    | RETURN expr ';'
      {
          ast_free($2);
          $$ = NULL;
      }
    | error ';'
      {
          yyerrok;
          $$ = NULL;
      }
    ;

decl_stmt
    : type_spec declarator_list ';'
      {
          $$ = $2;

          for (Node *p = $$; p; p = p->next) {
              p->type = $1;
          }
      }
    ;

declarator_list
    : declarator
      {
          $$ = $1;
      }
    | declarator_list ',' declarator
      {
          $$ = ast_append($1, $3);
      }
    ;

declarator
    : ID
      {
          $$ = ast_decl(T_UNKNOWN, $1, NULL, yylineno);
      }
    | ID ASSIGN expr
      {
          $$ = ast_decl(T_UNKNOWN, $1, $3, yylineno);
      }
    ;

type_spec
    : INT
      {
          $$ = T_INT;
      }
    | FLOAT
      {
          $$ = T_FLOAT;
      }
    | BOOL
      {
          $$ = T_BOOL;
      }
    ;

assign_stmt
    : ID ASSIGN expr ';'
      {
          $$ = ast_assign($1, $3, yylineno);
      }
    ;

if_stmt
    : IF '(' expr ')' block %prec IF_WITHOUT_ELSE
      {
          $$ = ast_if($3, $5, NULL, yylineno);
      }
    | IF '(' expr ')' block ELSE block
      {
          $$ = ast_if($3, $5, $7, yylineno);
      }
    | IF '(' expr ')' block ELSE if_stmt
      {
          $$ = ast_if($3, $5, $7, yylineno);
      }
    ;

while_stmt
    : WHILE '(' expr ')' block
      {
          $$ = ast_while($3, $5, yylineno);
      }
    ;

print_stmt
    : PRINT '(' expr ')' ';'
      {
          $$ = ast_print($3, yylineno);
      }
    | PRINT expr ';'
      {
          $$ = ast_print($2, yylineno);
      }
    ;

printf_stmt
    : PRINTF '(' STRING_LIT printf_args_opt ')' ';'
      {
          char *fmt = decode_string($3);
          free($3);
          $$ = ast_printf(fmt, $4, yylineno);
      }
    ;

printf_args_opt
    :
    {
        $$ = NULL;
    }
    | ',' printf_args
    {
        $$ = $2;
    }
    ;

printf_args
    : expr
      {
          $$ = $1;
      }
    | printf_args ',' expr
      {
          $$ = ast_append($1, $3);
      }
    ;

scanf_stmt
    : SCANF '(' STRING_LIT ',' input_args ')' ';'
      {
          char *fmt = decode_string($3);
          free($3);
          $$ = ast_input($5, yylineno);
          $$->text = fmt;
      }
    ;

input_args
    : '&' ID
      {
          $$ = ast_var($2, yylineno);
      }
    | input_args ',' '&' ID
      {
          $$ = ast_append($1, ast_var($4, yylineno));
      }
    ;

block
    : '{' stmt_list '}'
      {
          $$ = ast_block($2, yylineno);
      }
    ;

expr
    : INTEGER_VAL
      {
          $$ = ast_int_lit($1, yylineno);
      }
    | FLOAT_VAL
      {
          $$ = ast_float_lit($1, yylineno);
      }
    | TRUE
      {
          $$ = ast_bool_lit(1, yylineno);
      }
    | FALSE
      {
          $$ = ast_bool_lit(0, yylineno);
      }
    | ID
      {
          $$ = ast_var($1, yylineno);
      }
    | '(' expr ')'
      {
          $$ = $2;
      }
    | '!' expr
      {
          $$ = ast_unary(OP_NOT, $2, yylineno);
      }
    | expr '+' expr
      {
          $$ = ast_binary(OP_ADD, $1, $3, yylineno);
      }
    | expr '-' expr
      {
          $$ = ast_binary(OP_SUB, $1, $3, yylineno);
      }
    | expr '*' expr
      {
          $$ = ast_binary(OP_MUL, $1, $3, yylineno);
      }
    | expr '/' expr
      {
          $$ = ast_binary(OP_DIV, $1, $3, yylineno);
      }
    | expr '%' expr
      {
          $$ = ast_binary(OP_MOD, $1, $3, yylineno);
      }
    | expr LT expr
      {
          $$ = ast_binary(OP_LT, $1, $3, yylineno);
      }
    | expr GT expr
      {
          $$ = ast_binary(OP_GT, $1, $3, yylineno);
      }
    | expr LE expr
      {
          $$ = ast_binary(OP_LE, $1, $3, yylineno);
      }
    | expr GE expr
      {
          $$ = ast_binary(OP_GE, $1, $3, yylineno);
      }
    | expr EQ expr
      {
          $$ = ast_binary(OP_EQ, $1, $3, yylineno);
      }
    | expr NE expr
      {
          $$ = ast_binary(OP_NE, $1, $3, yylineno);
      }
    | expr AND expr
      {
          $$ = ast_binary(OP_AND, $1, $3, yylineno);
      }
    | expr OR expr
      {
          $$ = ast_binary(OP_OR, $1, $3, yylineno);
      }
    ;

%%

void yyerror(const char *s)
{
    report_error(ERR_SYNTAX, yylineno, "%s", s);
}
