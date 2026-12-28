#ifndef EMIT_BUILTINS
#define EMIT_BUILTINS
#include "value.h"
#include "meanslist.h"
#include "mstring.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

struct value m_print(int argc, ...);
struct value m_length(struct value v);
struct value m_find(struct value needle, struct value haystack);
struct value m_exit(int argc, ...);
struct value m_read(void);
struct value m_first(struct value v);
struct value m_rest(struct value v);
struct value m_last(struct value v);
struct value m_append(struct value item, struct value list);
struct value m_insert(struct value item, struct value list);
struct value m_push(struct value item, struct value list);
struct value m_pop(struct value list);
struct value m_split(struct value v);


/* things that should have been builtins */
struct value m_list(int argc, ...);
void means_error(const char *fmt, ...);

#endif
