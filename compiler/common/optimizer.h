
#ifndef OPTIMIZER_H
#define OPTIMIZER_H

#include <stdio.h>

void opt_run(void);              
void opt_print(FILE *out);        
int  opt_count(void);             
const char *opt_line(int index);  
void opt_free(void);

#endif
