#include <stdio.h>
#include <string.h>
#include "ast.h"
#include "codegen.h"
#include "error.h"
#include "optimizer.h"
#include "semantic.h"
#include "symbol_table.h"
#include "tac.h"

extern FILE *yyin;
extern int yyparse(void);
extern Node *ast_root;
void lexer_set_dump(int on);

static void usage(const char *prog)
{
    fprintf(stderr, "Usage: %s [--tokens] [--ast] [--symbols] [--tac] [--opt] [--asm] source-file\n"
                    "With no option everything is shown.\n", prog);
}

static int finish_failed(void)
{
    fprintf(stderr, "Compilation failed: %d lexical, %d syntax, %d semantic error(s).\n",
            error_count(ERR_LEXICAL), error_count(ERR_SYNTAX), error_count(ERR_SEMANTIC));
    return 1;
}

int main(int argc, char **argv)
{
    int want_tokens = 0, want_ast = 0, want_symbols = 0, want_tac = 0, want_opt = 0, want_asm = 0;
    const char *path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--tokens") == 0)       want_tokens = 1;
        else if (strcmp(argv[i], "--ast") == 0)     want_ast = 1;
        else if (strcmp(argv[i], "--symbols") == 0) want_symbols = 1;
        else if (strcmp(argv[i], "--tac") == 0)     want_tac = 1;
        else if (strcmp(argv[i], "--opt") == 0)     want_opt = 1;
        else if (strcmp(argv[i], "--asm") == 0)     want_asm = 1;
        else if (argv[i][0] == '-' && argv[i][1] != '\0') { usage(argv[0]); return 2; }
        else if (!path) path = argv[i];
        else { usage(argv[0]); return 2; }
    }
    if (!path) { usage(argv[0]); return 2; }
    if (!(want_tokens || want_ast || want_symbols || want_tac || want_opt || want_asm))
        want_tokens = want_ast = want_symbols = want_tac = want_opt = want_asm = 1;

    yyin = fopen(path, "r");
    if (!yyin) { perror(path); return 2; }

    lexer_set_dump(want_tokens);
    if (want_tokens)
        printf("=== Tokens ===\nline  category   lexeme\n");
    int parse_status = yyparse();
    fclose(yyin);
    if (want_tokens)
        printf("\n");
    fflush(stdout);

    if (parse_status != 0 || error_count(ERR_LEXICAL) > 0 || error_count(ERR_SYNTAX) > 0)
        return finish_failed();

    if (semantic_analyze(ast_root) > 0)
        return finish_failed();

    tac_generate(ast_root);
    opt_run();

    if (want_ast) {
        printf("=== Abstract Syntax Tree ===\n");
        ast_print_tree(ast_root, stdout);
        printf("\n");
    }
    if (want_symbols) {
        printf("=== Symbol Table ===\n");
        st_dump(stdout);
        printf("\n");
    }
    if (want_tac) {
        printf("=== Three-Address Code ===\n");
        tac_print(stdout);
        printf("\n");
    }
    if (want_opt) {
        printf("=== Optimized Code ===\n");
        opt_print(stdout);
        printf("\n");
    }
    if (want_asm) {
        printf("=== Target Code ===\n");
        codegen_print(stdout);
    }

    fflush(stdout);
    fprintf(stderr, "Compilation successful (0 errors).\n");

    opt_free();
    tac_free();
    st_free();
    ast_free(ast_root);
    return 0;
}