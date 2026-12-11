/* emit_builtins.c
 * Emitter-facing versions of the builtins.
 * Each takes ordinary struct value arguments and returns struct value.
 */

#include "value.h"
#include "meanslist.h"
#include "mstring.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


struct value e_print(int argc, ...)
{
    va_list ap;
    va_start(ap, argc);
    for (int i = 0; i < argc; i++) {
        if (i) fputc(' ', stdout);
        struct value v = va_arg(ap, struct value);
        Value_Print(&v);
    }
    va_end(ap);
    fputc('\n', stdout);
    return Value_Empty();
}

struct value e_length(struct value v)
{
    if (Value_IsList(v))
        return Value_Number(list_length(Value_AsList(v)));
    if (Value_IsWord(v))
        return Value_Number(mstring_len(Value_AsWord(v)));
    return Value_Number(0);
}

struct value e_exit(int argc, ...)
{
    va_list ap;
    struct value code = Value_Number(0);
    struct value msg  =  Value_Word("");
	const char *exit_msg = NULL;

    va_start(ap, argc);
    if (argc >= 1)
        code = va_arg(ap, struct value);
    if (argc >= 2)
		Value_Free(msg,"e_exit");
        msg  = va_arg(ap, struct value);
    va_end(ap);
	exit_msg = Value_AsCStr(msg);

    if (Value_Type(msg) == T_WORD && (exit_msg) && (*exit_msg))
        fprintf(stderr, "[be%d:%c] %s\n",
                (int) Value_AsNumber(code),
                Value_AsNumber(code) ? 'b' : ' ',
                exit_msg);
    exit(Value_AsNumber(code));
    return Value_Number(0);   /* unreachable */
}


struct value e_first(struct value v)
	{
	struct value ret = Value_Empty();
	if (Value_IsList(v))
		ret = list_first(Value_AsList(v));
	else if (Value_IsWord(v))
		{
		struct mstring *m = Value_AsWord(v);
		if (m && mstring_len(m) > 0)
			{
			char buf[2] = { *mstring_cstr(m), 0 };
			ret = Value_Word(buf);
			}
		}
	return(ret);
	}

struct value e_last(struct value v)
{
	struct value ret = Value_Empty();
    if (Value_IsList(v))
        ret = list_last(Value_AsList(v));
    else if (Value_IsWord(v)) 
		{
        struct mstring *m = Value_AsWord(v);
		int len = mstring_len(m);
		if (m && len > 0)
            {
            char buf[2] = { mstring_cstr(m)[len -1], 0 };
            ret = Value_Word(buf);
            }
		}
    return ret;
}

/* 
struct value e_rest(struct value v)
{
    if (Value_IsList(v))
        return Value_List(list_rest(Value_AsList(v)));
    if (Value_IsWord(v))
        return Value_Word(mstring_cstr(mstring_rest(Value_AsWord(v))));
    return Value_Empty();
}
*/

/*
struct value e_find(struct value needle, struct value haystack)
{
    if (Value_IsList(haystack))
        return Value_Number(list_find(Value_AsList(haystack), needle));
    if (Value_IsWord(haystack) && Value_IsWord(needle))
        return Value_Number(mstring_find(Value_AsWord(haystack),
                                          Value_AsWord(needle)));
    return Value_Number(-1);
}
*/

/* stub: replace with real input when ready * /
struct value e_read(void)
{
    return Value_Empty();
}

struct value e_append(struct value item, struct value list)
{
    if (Value_IsList(list)) {
        list_append(Value_AsList(list), item);
        return list;
    }
    if (Value_IsWord(list) && Value_IsWord(item)) {
        mstring_append(Value_AsWord(list), mstring_cstr(Value_AsWord(item)));
        return list;
    }
    return Value_Empty();
}

struct value e_insert(struct value item, struct value list)
{
    if (Value_IsList(list)) {
        list_insert(Value_AsList(list), item);
        return list;
    }
    return Value_Empty();
}

struct value e_push(struct value item, struct value list)
{
    return e_insert(item, list);
}

struct value e_pop(struct value list)
{
    if (Value_IsList(list))
        return list_pop(Value_AsList(list));
    return Value_Empty();
}

struct value e_split(struct value v)
{
    if (Value_IsList(v))
        return Value_List(list_split(Value_AsList(v)));
    if (Value_IsWord(v))
        return Value_Word(mstring_cstr(mstring_split(Value_AsWord(v), 1)));
    return Value_Empty();
}
*/

struct value e_list(int argc, ...)
{
    va_list ap;
    struct list *lst = list_new();
    va_start(ap, argc);
    for (int i = 0; i < argc; i++) {
        struct value v = va_arg(ap, struct value);
        list_append(v, lst);
    }
    va_end(ap);
    return Value_List(lst);
}

