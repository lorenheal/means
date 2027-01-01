#ifndef EMITC_H
#define EMITC_H

#include "func.h"
#include "means.h"
#include "mstring.h"
#include "params.h"
#include "symtab.h"
#include "ast.h"
#include <stdio.h>


struct emit_ctx
    {
    const char *prefix;         /* current function prefix, or global at top level */
    const char *global_prefix;
    struct func *current;       /* function being emitted, or NULL at top level */
    struct scope *scope;        /* for function name lookup only */
    struct local *locals;       /* names assigned in the current function */
    };


struct local
    {
    char *name;
    struct local *next;
    };

struct mstring * emit_arglist(struct argnode *a, struct emit_ctx *ctx);
void d_fprintf(int depth, FILE *stream,  const char *format, ...); 
char * emitc( struct stmt *s, struct scope *scope);
struct mstring * emit_stmts(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals);
struct mstring *emit_id_for_var(const char *name, const struct scope *defining_scope);
struct mstring *emit_id_for_func(const struct func *f);
struct mstring *emit_prefix_for_scope(const struct scope *s);
struct mstring *emit_call_args(struct func *f, struct argnode *args, struct emit_ctx *ctx);
struct mstring *emit_ident(const char *prefix, const char *name);

void emit_params(struct func *f, struct mstring *ret);
struct mstring * emit_means_error(int line, const char *message);



#endif /* EMITC_H */
