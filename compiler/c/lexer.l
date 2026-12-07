
%{
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "error.h"
#include "parser.tab.h"

static int dump_tokens = 0;
static int comment_start_line = 0;

static void invalid_char(int c);

void lexer_set_dump(int on)
{
    dump_tokens = on;
}

#define TOKEN(category, tok)                                                   \
    do {                                                                       \
        if (dump_tokens)                                                       \
            printf("%4d  %-10s %s\n", yylineno, category, yytext);             \
        return (tok);                                                          \
    } while (0)

#define YY_USER_ACTION yylloc.first_line = yylloc.last_line = yylineno;
%}

%option noyywrap yylineno

%x BLOCK_COMMENT

DIGIT   [0-9]
ID  [a-zA-Z_][a-zA-Z0-9_]*

%%

[ \t\r\n]+                  { }

^[ \t]*"#"[ \t]*"include".*   { }

"//".*                      { }

"/*"                        { comment_start_line = yylineno; BEGIN(BLOCK_COMMENT); }
<BLOCK_COMMENT>"*/"         { BEGIN(INITIAL); }
<BLOCK_COMMENT>[^*\n]+      { }
<BLOCK_COMMENT>"*"          { }
<BLOCK_COMMENT>\n           { }
<BLOCK_COMMENT><<EOF>>      {
                                report_error(ERR_LEXICAL, comment_start_line,
                                             "Unterminated block comment (it is never closed with */)");
                                BEGIN(INITIAL);
                                yyterminate();
                            }

"int"                       { TOKEN("KEYWORD", INT); }
"float"                     { TOKEN("KEYWORD", FLOAT); }
"double"                    { TOKEN("KEYWORD", DOUBLE); }
"void"                      { TOKEN("KEYWORD", VOID); }
"if"                        { TOKEN("KEYWORD", IF); }
"else"                      { TOKEN("KEYWORD", ELSE); }
"while"                     { TOKEN("KEYWORD", WHILE); }
"return"                    { TOKEN("KEYWORD", RETURN); }
"main"                      { TOKEN("KEYWORD", MAIN); }
"printf"                    { TOKEN("KEYWORD", PRINTF); }
"scanf"                     { TOKEN("KEYWORD", SCANF); }

{ID}                        { yylval.sval = strdup(yytext); TOKEN("IDENTITY", IDENTITY); }

{DIGIT}+"."{DIGIT}+         { yylval.fval = atof(yytext); TOKEN("FLOAT_VAL", FLOAT_VAL); }

{DIGIT}+                    {
                                errno = 0;
                                yylval.ival = strtol(yytext, NULL, 10);
                                if (errno == ERANGE)
                                    report_error(ERR_LEXICAL, yylineno,
                                                 "Integer literal '%s' is out of range", yytext);
                                TOKEN("INT_VAL", INT_VAL);
                            }

\"([^"\\\n]|\\.)*\"         { yylval.sval = strdup(yytext); TOKEN("STRING", STRING); }
\"([^"\\\n]|\\.)*           {
                                report_error(ERR_LEXICAL, yylineno,
                                             "Unterminated string literal (the closing quote is missing)");
                            }


"=="                        { TOKEN(" RELATIONAL OPERATOR", EQ); }
"!="                        { TOKEN("RELATIONAL OPERATOR", NE); }
"<="                        { TOKEN("RELATIONAL OPERATOR", LE); }
">="                        { TOKEN("RELATIONAL OPERATOR", GE); }
"<"                         { TOKEN("RELATIONAL OPERATOR", LT); }
">"                         { TOKEN("RELATIONAL OPERATOR", GT); }

"="                         { TOKEN("ASSIGNMENT OPERATOR", yytext[0]); }

[-+*/%]                     { TOKEN("ARITHMETIC OPERATOR", yytext[0]); }

"&&"                        { TOKEN("LOGICAL OPERATOR", AND); }
"||"                        { TOKEN("LOGICAL OPERATOR", OR); }
"!"                         { TOKEN("LOGICAL OPERATOR", NOT); }

[(){};,&]                   { TOKEN("SPECIAL", yytext[0]); }

{DIGIT}+{ID}                {
                                report_error(ERR_LEXICAL, yylineno,
                                             "Invalid token '%s': an identifier cannot start with a digit", yytext);
                            }

{DIGIT}+"."                 {
                                report_error(ERR_LEXICAL, yylineno,
                                             "Malformed floating-point literal '%s': digits are required after the decimal point", yytext);
                            }

.                           { invalid_char((unsigned char)yytext[0]); }

%%

static void invalid_char(int c)
{
    if (isprint(c))
        report_error(ERR_LEXICAL, yylineno, "Invalid character '%c'", c);
    else
        report_error(ERR_LEXICAL, yylineno, "Invalid character (code 0x%02X)", (unsigned)c);
}
