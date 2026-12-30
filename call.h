#ifndef CALL_H
#define CALL_H

#include "symtab.h"
#include "ast.h"

struct callable {
    char        *name;
    char        *emit_name; /* name, possibly mangled, to be used in an emitter */
    int          param_count;
    int          is_rest;
    int          is_vararg;
    struct value (*builtin)(struct value *args, int argc, struct scope *);
    struct func  *user;
    struct callable *next;          /* overload chain, if you need it */
};

struct callable *callable_new(const char *name);
void             callable_free(struct callable *c);

/* field wrappers – use these instead of touching the struct */
const char      *callable_name(const struct callable *c);
int              callable_param_count(const struct callable *c);
int              callable_is_rest(const struct callable *c);
int              callable_is_vararg(const struct callable *c);
void             callable_set_builtin(struct callable *c,
                     struct value (*fn)(struct value *, int, struct scope *));
void             callable_set_user(struct callable *c, struct func *f);

struct callable *find_callable(const char *name, struct argnode *args, struct scope *s);
struct callable *old_find_callable(const char *name, struct argnode *args, struct scope *s);
struct value     call_callable(struct callable *c,
                               struct value *args, int argc,
                               struct scope *s);

struct func * callable_user(const struct callable *c);
struct value (*callable_builtin(const struct callable *c))(struct value *, int, struct scope *);
#endif
