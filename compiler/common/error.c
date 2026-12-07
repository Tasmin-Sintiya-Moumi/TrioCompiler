#include <stdarg.h>
#include <stdio.h>
#include "error.h"

static int counts[3] = {0, 0, 0};
static const char *kind_names[3] = {"Lexical", "Syntax", "Semantic"};

void report_error(ErrorKind kind, int line, const char *fmt, ...)
{
    va_list args;

    counts[kind]++;
    fflush(stdout);
    fprintf(stderr, "%s error at line %d: ", kind_names[kind], line);
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
    fflush(stderr);
}

int error_count(ErrorKind kind)
{
    return counts[kind];
}

int total_errors(void)
{
    return counts[ERR_LEXICAL] + counts[ERR_SYNTAX] + counts[ERR_SEMANTIC];
}