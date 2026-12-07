
#ifndef ERROR_H
#define ERROR_H

typedef enum { ERR_LEXICAL, ERR_SYNTAX, ERR_SEMANTIC } ErrorKind;


void report_error(ErrorKind kind, int line, const char *fmt, ...);

int error_count(ErrorKind kind); 
int total_errors(void);     

#endif
