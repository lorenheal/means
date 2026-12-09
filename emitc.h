#ifndef EMITC_H
#define EMITC_H

#include "func.h"
#include "means.h"
#include "params.h"
#include "symtab.h"
#include "ast.h"
#include <stdio.h>


void d_fprintf(int depth, FILE *stream,  const char *format, ...);

void emitc(FILE *outf, struct stmt *s, struct scope *scope);
void emit_stmts(int depth, FILE *stream, struct stmt *s, struct scope *scope);

#endif /* EMITC_H */
