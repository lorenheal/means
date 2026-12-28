#include "func.h"
#include "means.h"
#include "params.h"
#include "symtab.h"
#include "ast.h"

#ifndef EXEC_H
#define EXEC_H



struct value exec_func(struct func *f, struct value *argv, int argc,
                       struct scope *caller_scope);
struct value eval_expr(struct expr *e, struct scope *scope);
struct value exec_stmts(struct stmt *s, struct scope *scope);
struct func * find_matching_func(const char *name, struct value *argv, int argc,
                   struct scope *scope, match_info *out_mi);
struct value *eval_args_for_match(struct argnode *args, struct scope *scope, int *argc_out); /* def */


#endif /* EXEC_H */
