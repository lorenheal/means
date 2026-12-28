/* params.h — add the new helper */
#ifndef PARAMS_H
#define PARAMS_H


#include "means.h"
#include "ast.h"
#include "value.h"
#include "symtab.h"
#include "func.h"

#define MAX_PARAMS 1000

struct expr;

struct param {
    char *name;
    enum vtype vtype;
    struct value init;          /* compile-time default */
    struct param *next;
	int required;   /* 1 = IS LIKE, 0 = has default */
	int is_rest;
};

/* in params.h or near the function */
typedef enum {
    MATCH_OK = 0,
    MATCH_NULL_FUNC,
    MATCH_TOO_FEW,
    MATCH_TOO_MANY,
    MATCH_TYPE_MISMATCH
} match_result;


typedef struct {
    match_result code;
    const struct param *failed;   /* the param that rejected, or NULL */
    enum vtype got;               /* type of the arg that failed, or T_UNTYPED */
    int argc;
} match_info;

/* NOTE for future reimplmentation:
 return value type checking should be included here.
 call_func, find_matching_func, eval_args_for_match, params_match
 values_new, and friends need to be refactored.

A different approach entirely is needed :
 Create a tree of valid struct funcs at runtime as functions are made and walk it 
 - the nodes get a flag for success or failure 
 - success is matching a tree node, which is the return value
 - failure would report where on the tree we lost possible matching
 No lost information, no rewalking, no ambiguous error message.
*/

void report_match_failure(const char *name, const match_info *mi);

match_info params_match(const struct func *f, struct value *argv, int argc);
void show_param(struct param *p, const char *where, int line);

int param_is_required(struct param *p);
struct value  param_default(struct param *p);

struct param *param_new(const char *name, struct value init);
struct param *param_append(struct param *list, const char *name, struct value init);
struct param *param_from_decl(const char *name, struct expr *e, int init, struct scope *scope);
struct param *param_append_from_decl(struct param *list, const char *name,
                                     struct expr *e, int init, struct scope *scope);

struct param *param_link(struct param *list, struct param *p);

void          param_free(struct param *list);
void          bind_fixed_params(struct func *f, struct value arguments,
				struct scope *scope);

/* call-site argument list */
struct argnode
	{
	struct expr *expr;
	struct argnode *next;
	};

int arglist_length(struct argnode *donkey);
struct argnode *argnode_next(const struct argnode *a);
struct expr *argnode_expr(const struct argnode *a);
struct argnode *argnode_new(struct expr *e);
void arglist_free(struct argnode *n);

struct argnode *arglist_new(struct expr *e);
struct argnode *arglist_append(struct expr *e, struct argnode *list);
struct argnode *arglist_append_tail(struct argnode *arglist_tail, struct argnode *donkey);
struct argnode * arglist_last(struct argnode *donkey);

void            arglist_free(struct argnode *list);


#endif
