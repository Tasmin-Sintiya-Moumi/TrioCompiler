
%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "parser.tab.h"
#include "error.h"

static int dump_tokens = 0;
static int comment_line = 1;

void lexer_set_dump(int on)
{
    dump_tokens = on;
}

#define TOKEN(category, tok)                         \
    do {                                             \
        if (dump_tokens)                             \
            printf("%-12s %s\n", category, yytext);  \
        return tok;                                  \
    } while (0)

%}

%option yylineno

DIGIT   [0-9]
ID      [a-zA-Z_][a-zA-Z0-9_]*

%x COMMENT

%%

[ \t\r\n]+                  ;

^[ \t]*#include[^\n]*       ;

"//".*                      ;

"/*"                        { BEGIN(COMMENT); }
<COMMENT>"*/"               { BEGIN(INITIAL); }
<COMMENT>\n                 ;
<COMMENT>.                  ;
<COMMENT><<EOF>>            {
                                report_error(ERR_LEXICAL, yylineno,
                                             "Unterminated block comment");
                                return 0;
                            }

"int"                       { return INT; }
"float"                     { return FLOAT; }
"bool"                      { return BOOL; }
"if"                        { return IF; }
"else"                      { return ELSE; }
"while"                     { return WHILE; }
"print"                     { return PRINT; }
"printf"                    { TOKEN("KEYWORD", PRINTF); }
"scanf"                     { TOKEN("KEYWORD", SCANF); }
"return"                    { TOKEN("KEYWORD", RETURN); }

"true"                      { return TRUE; }
"false"                     { return FALSE; }

{DIGIT}+"."{DIGIT}+         {
                                yylval.fval = atof(yytext);
                                return FLOAT_VAL;
                            }

{DIGIT}+                    {
                                yylval.ival = atoi(yytext);
                                return INTEGER_VAL;
                            }

{DIGIT}+{ID}                {
                                report_error(ERR_LEXICAL, yylineno,
                                             "Invalid token: %s", yytext);
                            }

{ID}                        {
                                yylval.sval = strdup(yytext);
                                return ID;
                            }

\"([^\\\n"]|\\.)*\"         {
                                yylval.sval = strdup(yytext);
                                TOKEN("STRING", STRING_LIT);
                            }

\"([^\\\n"]|\\.)*           {
                                report_error(ERR_LEXICAL, yylineno,
                                             "Unterminated string literal");
                            }


"=="                        { return EQ; }
"!="                        { return NE; }
"<="                        { return LE; }
">="                        { return GE; }
"<"                         { return LT; }
">"                         { return GT; }
"="                         { return ASSIGN; }


"&&"                        { return AND; }
"||"                        { return OR; }
"!"                         { return '!'; }


[+\-*/%]                    { return yytext[0]; }

[(){};,&]                     { return yytext[0]; }

.                           {
                                 if (isprint((unsigned char)yytext[0])) {
                                    report_error(ERR_LEXICAL, yylineno,
                                                 "Invalid character: %s",
                                                 yytext);
                                } else {
                                    report_error(ERR_LEXICAL, yylineno,
                                                 "Invalid non-printable character");
                                }
                            }

%%

int yywrap()
{
    return 1;
}
