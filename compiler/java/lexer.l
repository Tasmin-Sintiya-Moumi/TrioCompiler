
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
LETTER  [A-Za-z_]
IDCHAR  [A-Za-z0-9_]

%%

[ \t\r\n]+                  { }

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
"boolean"                   { TOKEN("KEYWORD", BOOL); }
"void"                      { TOKEN("KEYWORD", VOID); }
"if"                        { TOKEN("KEYWORD", IF); }
"else"                      { TOKEN("KEYWORD", ELSE); }
"while"                     { TOKEN("KEYWORD", WHILE); }
"public"                    { TOKEN("KEYWORD", PUBLIC); }
"class"                     { TOKEN("KEYWORD", CLASS); }
"static"                    { TOKEN("KEYWORD", STATIC); }
"main"                      { TOKEN("KEYWORD", MAIN); }
"String"                    { TOKEN("KEYWORD", STRING_KW); }
"System.out.println"        { TOKEN("KEYWORD", PRINTLN); }
"System.out.print"          { TOKEN("KEYWORD", PRINT); }
"import"[ \t]+"java.util.Scanner"[ \t]*";" { }
"Scanner"[ \t]+{LETTER}{IDCHAR}*[ \t]*"="[ \t]*"new Scanner(System.in);" { }
{LETTER}{IDCHAR}*".close();" { }
{LETTER}{IDCHAR}*".nextInt()" { yytext[yyleng - 10] = '\0'; yylval.sval = strdup(yytext); TOKEN("INPUT", INPUT_INT); }
{LETTER}{IDCHAR}*".nextFloat()" { yytext[yyleng - 11] = '\0'; yylval.sval = strdup(yytext); TOKEN("INPUT", INPUT_FLOAT); }
{LETTER}{IDCHAR}*".nextDouble()" { yytext[yyleng - 13] = '\0'; yylval.sval = strdup(yytext); TOKEN("INPUT", INPUT_DOUBLE); }

\"([^\\\"\n]|\\.)*\" {
    size_t n = yyleng;
    char *v = malloc(n - 1);
    if (!v) exit(1);
    size_t j = 0;
    for (size_t i = 1; i + 1 < n; ++i) {
        if (yytext[i] == '\\' && i + 2 < n) {
            ++i;
            switch (yytext[i]) {
                case 'n': v[j++] = '\n'; break;
                case 't': v[j++] = '\t'; break;
                case 'r': v[j++] = '\r'; break;
                case '\\': v[j++] = '\\'; break;
                case '\"': v[j++] = '\"'; break;
                default: v[j++] = yytext[i]; break;
            }
        } else {
            v[j++] = yytext[i];
        }
    }
    v[j] = '\0';
    yylval.sval = v;
    TOKEN("STRING", STRING);
}

"true"                      { TOKEN("BOOL", TRUE); }
"false"                     { TOKEN("BOOL", FALSE); }

{LETTER}{IDCHAR}*           { yylval.sval = strdup(yytext); TOKEN("IDENT", IDENT); }

{DIGIT}+"."{DIGIT}+         { yylval.fval = atof(yytext); TOKEN("FLOAT_VAL", FLOAT_VAL); }

{DIGIT}+                    {
                                errno = 0;
                                yylval.ival = strtol(yytext, NULL, 10);
                                if (errno == ERANGE)
                                    report_error(ERR_LEXICAL, yylineno,
                                                 "Integer literal '%s' is out of range", yytext);
                                TOKEN("INT_VAL", INT_VAL);
                            }


"=="                        { TOKEN("RELATIONAL OPERATOR", EQ); }
"!="                        { TOKEN("RELATIONAL OPERATOR", NE); }
"<="                        { TOKEN("RELATIONAL OPERATOR", LE); }
">="                        { TOKEN("RELATIONAL OPERATOR", GE); }
"<<"                        { TOKEN("OPERATOR", SHL); }
">>"                        { TOKEN("OPERATOR", SHR); }
"<"                         { TOKEN("RELATIONAL OPERATOR", LT); }
">"                         { TOKEN("RELATIONAL OPERATOR", GT); }

"="                         { TOKEN("ASSIGNMENT OPERATOR", yytext[0]); }

"&&"                        { TOKEN("LOGICAL OPERATOR", AND); }
"||"                        { TOKEN("LOGICAL OPERATOR", OR); }
"!"                         { TOKEN("LOGICAL OPERATOR", NOT); }

[-+*/%]                     { TOKEN("OPERATOR", yytext[0]); }

[(){}\[\];,]                { TOKEN("SPECIAL", yytext[0]); }

{DIGIT}+{LETTER}{IDCHAR}*   {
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
