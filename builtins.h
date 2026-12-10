#ifndef BUILTINS_H
#define BUILTINS_H

#include "means.h"
struct scope;

void register_builtins(struct scope *global);

int is_builtin(const char *name);

struct value builtin_print(struct scope *);
struct value builtin_length(struct scope *);
struct value builtin_exit(struct scope *);

/*
static struct value builtin_space(struct scope *scope);
static struct value builtin_newline(struct scope *scope);
static struct value builtin_find(struct scope *);
static struct value builtin_read(struct scope *);
static struct value builtin_first(struct scope *);
static struct value builtin_rest(struct scope *);
static struct value builtin_last(struct scope *);
static struct value builtin_append(struct scope *);
static struct value builtin_insert(struct scope *);
static struct value builtin_push(struct scope *);
static struct value builtin_pop(struct scope *);
static struct value builtin_split(struct scope *);
*/

#endif /* BUILTINS_INCLUDE */
