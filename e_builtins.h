#ifndef EMIT_BUILTINS
#define EMIT_BUILTINS
#include "value.h"
#include "meanslist.h"
#include "mstring.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

struct value e_print(int argc, ...);
struct value e_length(struct value v);
struct value e_find(struct value needle, struct value haystack);
struct value e_exit(int argc, ...);
struct value e_read(void);
struct value e_first(struct value v);
struct value e_rest(struct value v);
struct value e_last(struct value v);
struct value e_append(struct value item, struct value list);
struct value e_insert(struct value item, struct value list);
struct value e_push(struct value item, struct value list);
struct value e_pop(struct value list);
struct value e_split(struct value v);


/* things that should have been builtins */
struct value e_list(int argc, ...);

#endif
