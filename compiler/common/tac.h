
#ifndef TAC_H
#define TAC_H

#include <stdio.h>
#include "ast.h"

void tac_generate(const Node *program);   
void tac_print(FILE *out);                
int  tac_count(void);                     
const char *tac_line(int index);          
void tac_free(void);

#endif
