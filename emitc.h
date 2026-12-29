#ifndef EMITC_H
#define EMITC_H

#include "func.h"
#include "means.h"
#include "mstring.h"
#include "params.h"
#include "symtab.h"
#include "ast.h"
#include <stdio.h>


void d_fprintf(int depth, FILE *stream,  const char *format, ...); 

char * emitc( struct stmt *s, struct scope *scope);
struct mstring * emit_stmts(struct stmt *s, struct scope *scope, struct mstring *locals);
struct mstring *emit_id_for_var(const char *name, const struct scope *defining_scope);
struct mstring *emit_id_for_func(const struct func *f);
struct mstring *emit_prefix_for_scope(const struct scope *s);


#endif /* EMITC_H */
