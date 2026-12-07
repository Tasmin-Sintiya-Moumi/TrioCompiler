/* semantic.h - semantic analysis (type checking, scope checking). */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"

/* Walks the AST, fills in the types and unique names, and reports every
 * semantic error it finds (it does not stop at the first one).
 * Returns the number of semantic errors. */
int semantic_analyze(Node *program);

#endif
