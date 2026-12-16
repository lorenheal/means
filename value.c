#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "help.h"
#include "value.h"
#include "meanslist.h"
#include "mstring.h"

const char *Value_TypeName(enum vtype t)
{
    switch (t) {
    case T_NUMBER:  return "number";
    case T_DECIMAL: return "decimal";
    case T_WORD:  return "word";
    case T_LIST:    return "list";
    case T_BOOL:    return "boolean";
    default:        return "value";
    }
}

void e_print_value(struct value v) /* def */
{
    Value_Print(&v);
    putchar('\n');
}


struct value Value_True(void) /* def */
	{	
	struct value ret = Value_Empty();
	ret.vtype = T_BOOL; 
	ret.ival = 1;
	return(ret);
	}

struct value Value_False(void) /* def */
	{	
	struct value ret = Value_Empty();
	ret.vtype = T_BOOL; 
	ret.ival = 0;
	return(ret);
	}


struct value Value_Empty(void) /* def */
	{
	struct value ret = { .vtype = T_EMPTY, .initialized = 1 };
	return ret;
	}
/*
* Together with Value_Empty, Value_IsInit() and Value_UnInit() manage
* whether a (eventual variable or) function parameter is declared but
* undefined (unitialized) or as is most common, initialized. Since means
* variable only come into existence when given a value, the uninitialized
* state is for the rare occurrence of wanting a function parameter to
* be required.
*/

int
Value_IsInit(struct value v) /* def */
{
    return v.initialized;
}

struct value Value_Uninit(struct value v) /* def */
{
    v.initialized = 0;
    return v;
}

struct value Value_Copy(struct value v) /* def *//* returns owned copy */
	{
	if (v.vtype == T_WORD && v.mval)
		mstring_incref(v.mval, "Value_Copy");
	else if (v.vtype == T_LIST && v.lval)
		list_incref(v.lval);
	return v;
	}

void Value_Free(struct value v, const char *who) /* def */
	{
	/* DEBUG: double-free risk if caller also frees */
	if ((v.vtype == T_WORD) && v.mval)
		{
		mstring_free(v.mval, who);
		}
	else if ((v.vtype == T_LIST) && v.lval)
		{
		list_decref(v.lval, who);
		}
	}

int Value_Print(const struct value *v) /* def */
	{
	int printed = 0;
	if(v)
		{
		switch(v->vtype)
			{
			case T_NUMBER :
				printf("%ld", v->ival);
				printed++;
				break;
			case T_DECIMAL:
				printf("%g", (double)v->fval);
				printed++;
				break;
			case T_BOOL:
				printf("%s", (v->ival ? "true" : "false"));
				printed++;
				break;
			case T_WORD:
				printf("%s", mstring_cstr(v->mval));
				printed += (mstring_len(v->mval) > 0?1:0);
				break;
			case T_LIST:
				printed += print_list(v->lval);
				break;
			default:
				break;
			}
		}
	return(printed);
	}

char * value_fmt(char *buf, size_t n, struct value v)
	{
	if (buf && n > 0)
		{
		switch (v.vtype) 
			{
			case T_EMPTY:
				snprintf(buf, n, "{empty}");
				break;
			case T_NUMBER:
				snprintf(buf, n, "{i:%ld}", v.ival);
				break;
			case T_DECIMAL:
				snprintf(buf, n, "{f:%g}", (double)v.fval);
				break;
			case T_BOOL:
				snprintf(buf, n, "{b:%s}", v.ival ? "t" : "f");
				break;
			case T_WORD:
				snprintf(buf, n, "{m:\"%.8s\"}", v.mval ? mstring_cstr(v.mval) : "");
				break;
			case T_LIST:
				snprintf(buf, n, "{l[%d]}", v.lval ? list_length(v.lval) : 0);
				break;
			case T_FUNC:
				snprintf(buf, n, "{fn:%p}", (void *) v.fnval);
			/*
				snprintf(buf, n, "{fn:%s}", v.fnval && v.fnval->name ? v.fnval->name : "?");
				*/
				break;
/*			case T_INSTANCE:
*				snprintf(buf, n, "{inst:%s}",
*						 v.inst && v.inst->type && v.inst->type->name
*							 ? v.inst->type->name : "?");
*				break;
*/
			default:
				snprintf(buf, n, "{t:%d}", v.vtype);
				break;
			}
		}
	return(buf);
	}

struct value Value_EmptyType(enum vtype t)
	{
	struct value ret = Value_Empty();
	ret.vtype = t;
	return(ret);
	}

bool
Value_AsBool(struct value v) /* def */
	{
	return (v.vtype == T_BOOL ? v.ival : 0);
	}

long
Value_AsNumber(struct value v) /* def */
	{
	return (v.vtype == T_NUMBER) ? v.ival : 0;
	}

double
Value_AsDecimal(struct value v) /* def */
	{
	return (v.vtype == T_DECIMAL) ? v.fval : 0.0;
	}

struct mstring *
Value_AsWord(struct value v) /* def */
	{
	return (v.vtype == T_WORD) ? v.mval : NULL;
	}

struct func *
Value_AsFunc(struct value v) /* def */
	{
	return (v.vtype == T_FUNC) ? v.fnval : NULL;
	}

struct list *
Value_AsList(struct value v) /* def */
	{
	return (v.vtype == T_LIST) ? v.lval : NULL;
	}

const char *
Value_AsCStr(struct value v) /* def */
	{
	struct mstring *m = Value_AsWord(v);
	return ((m) ? (mstring_cstr(m)) : (""));
	}

int Value_IsEmpty(struct value v) /* def */
	{
	return (T_EMPTY == v.vtype);
	}

enum vtype   Value_Type(struct value v) /* def */
	{
	return v.vtype;   
	}

struct value Value_Bool(int b) /* def */
	{
	struct value v = Value_Empty();
	v.vtype = T_BOOL; 
	v.ival = b ;
	return v;
	}

struct value Value_Func(struct func *f) /* def */
	{
	struct value v = Value_Empty();
	if(f)
		{
		v.vtype = T_FUNC;
		v.fnval = f;
		};
	return v;
	}

struct value Value_Decimal(double x) /* def */
	{
	struct value v = Value_Empty();
	v.vtype = T_DECIMAL;
	v.fval = x ;
	return v;
	}

struct value Value_Number(long x) /* def */
	{
	struct value v = Value_Empty();
	v.vtype = T_NUMBER; 
	v.ival = x ;
	return v;
	}

struct value Value_Word(const char *s) 
	{
	struct value v = Value_Empty();
	if(s)
		{
		v.vtype = T_WORD;
		v.mval = mstring_new(s, "Value_Word");
		}
	return v;
	}

struct value Value_List(struct list *lst) /* def */
	{
	struct value v = Value_Empty();
	if (lst)
		{
		v.vtype = T_LIST;
		v.lval  = lst;
		list_incref(lst); 
		}
	return v;
	}

int Value_IsNumber(const struct value v) /* def */
	{
	return (Value_Type(v) == T_NUMBER);
	}

int Value_IsDecimal (const struct value v) /* def */
	{
	return (Value_Type(v) == T_DECIMAL);
	}

int Value_IsWord(const struct value v) /* def */
	{
	return (Value_Type(v) == T_WORD);
	}

int Value_IsList(const struct value v) /* def */
	{
	return (Value_Type(v) == T_LIST);
	}


int
Value_IsTrue(struct value v) /* def */
	{
	switch (Value_Type(v))
		{
		case T_NUMBER:
			return Value_AsNumber(v) != 0;
		case T_DECIMAL:
			return Value_AsDecimal(v) != 0.0;
		case T_WORD:
			return mstring_len(Value_AsWord(v)) > 0;
		case T_LIST:
			return list_length(Value_AsList(v)) > 0;
		case T_BOOL:
			return v.ival != 0;
		default:
			return 0;
		}
	}

int Value_IsConstant(const struct value *v) { return v && v->is_const; } /* def */

void Value_Set_Constant(struct value *v)  /* def */ 
	{ if (v) v->is_const = 1; }

const char *Value_AsCstr(struct value *v) /* def */
	{
	if (v)
		{
		return((const char *) mstring_cstr(v->mval));
		}
	return(NULL);
	}

int Value_Equal(struct value a, struct value b) /* def */
	{
	if (a.vtype != b.vtype) return 0;
	switch (a.vtype)
		{
		case T_EMPTY: return 1;
		case T_NUMBER:
			return a.ival == b.ival;
		case T_DECIMAL:
			return a.fval == b.fval;
		case T_BOOL:
			return a.ival == b.ival;
		case T_WORD:
			{
			int la = a.mval ? mstring_len(a.mval) : 0;
			int lb = b.mval ? mstring_len(b.mval) : 0;
			if (la != lb) return 0;
			if (la == 0) return 1;
			return memcmp(mstring_cstr(a.mval), mstring_cstr(b.mval), la) == 0;
			}
		case T_LIST:
			return list_equal(a.lval, b.lval);
		default:
			return 0;
		}
	}

enum vtype result_type(struct value a, struct value b)
	{
	if (Value_Type(a) == T_DECIMAL || Value_Type(b) == T_DECIMAL)
		return T_DECIMAL;
	if (Value_Type(a) == T_NUMBER && Value_Type(b) == T_NUMBER)
		return T_NUMBER;
	return T_UNTYPED;
	}

double as_double(struct value v)
	{
	return (Value_Type(v) == T_DECIMAL) ? Value_AsDecimal(v)
	       : (double)Value_AsNumber(v);
	}

struct value Value_Greater(struct value a, struct value b)
	{
	struct value r = Value_False();
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = (Value_AsNumber(a) > Value_AsNumber(b));
	else if (t == T_DECIMAL)
		r.ival = (as_double(a) > as_double(b));
	else if (Value_Type(a) == T_WORD && Value_Type(b) == T_WORD)
		r.ival = (mstring_cmp(a.mval, b.mval) > 0);
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "vgt", 0, 0,
		         "cannot compare these types");
		 }
	r.ival = (r.ival == 0?0:1); /* clean up after any sloppy comparators */
	return r;
	}

struct value Value_Plus(struct value a, struct value b)
	{
	struct value r = Value_Number(0);
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = Value_AsNumber(a) + Value_AsNumber(b);
	else if (t == T_DECIMAL)
		{
		r.vtype = T_DECIMAL;
		r.fval = as_double(a) + as_double(b);
		}
	else
		diagnose(DIAG_ERROR, DBG_VALUE, "vsub", 0, 0,
		         "cannot add these types");
	return r;
	}

struct value Value_Sub(struct value a, struct value b)
	{
	struct value r = Value_Number(0);
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = Value_AsNumber(a) - Value_AsNumber(b);
	else if (t == T_DECIMAL)
		{
		r.vtype = T_DECIMAL;
		r.fval = as_double(a) - as_double(b);
		}
	else
		diagnose(DIAG_ERROR, DBG_VALUE, "vsub", 0, 0,
		         "cannot subtract these types");
	return r;
	}

struct value Value_Times(struct value a, struct value b)
	{
	struct value r = Value_Number(0);
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = Value_AsNumber(a) * Value_AsNumber(b);
	else if (t == T_DECIMAL)
		{
		r.vtype = T_DECIMAL;
		r.fval = as_double(a) * as_double(b);
		}
	else
		diagnose(DIAG_ERROR, DBG_VALUE, "vtim", 0, 0,
		         "cannot multiply these types");
	return r;
	}

struct value Value_Over(struct value a, struct value b)
	{
	struct value r = Value_Number(0);
	enum vtype t = result_type(a, b);
	if(Value_Equal(b, Value_Number(0)))
		{
		r = Value_Empty();
		diagnose(DIAG_ERROR,DBG_USER,"vover",0,0,"divide by zero");
		}
	else
		{
		if (t == T_NUMBER)
			r.ival = Value_AsNumber(a) / Value_AsNumber(b);
		else if (t == T_DECIMAL)
			{
			r.vtype = T_DECIMAL;
			r.fval = as_double(a) / as_double(b);
			}
		else
			diagnose(DIAG_ERROR, DBG_VALUE, "vover", 0, 0,
					 "cannot divide these types");
		}			
	return r;
	}


struct value Value_Less(struct value a, struct value b)
	{
	struct value r = Value_False();
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = (Value_AsNumber(a) < Value_AsNumber(b));
	else if (t == T_DECIMAL)
		r.ival = (as_double(a) < as_double(b));
	else if (Value_Type(a) == T_WORD && Value_Type(b) == T_WORD)
		r.ival = (mstring_cmp(a.mval, b.mval) < 0);
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "vlt", 0, 0,
		         "cannot compare these types");
		 }
	r.ival = (r.ival == 0?0:1); /* clean up after any sloppy comparators */
	return r;
	}


struct value Emit_Value_Equal(struct value a, struct value b)
	{
	struct value r;
	if (Value_Equal(a,b)) 
		r = Value_True();
	else
		r = Value_False();
	return(r);
	}

struct value Value_Unequal(struct value a, struct value b)
	{
	struct value r;
	if (Value_Equal(a,b)) 
		r = Value_False();
	else
		r = Value_True();
	return(r);
	}

struct value Value_AtMost(struct value a, struct value b)
	{
	struct value r = Value_False();
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = (Value_AsNumber(a) <= Value_AsNumber(b));
	else if (t == T_DECIMAL)
		r.ival = (as_double(a) <= as_double(b));
	else if (Value_Type(a) == T_WORD && Value_Type(b) == T_WORD)
		r.ival = (mstring_cmp(a.mval, b.mval) <= 0);
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "vam", 0, 0,
		         "cannot compare these types");
		 }
	r.ival = (r.ival == 0?0:1); /* clean up after any sloppy comparators */
	return r;
	}

struct value Value_AtLeast(struct value a, struct value b)
	{
	struct value r = Value_False();
	enum vtype t = result_type(a, b);
	if (t == T_NUMBER)
		r.ival = (Value_AsNumber(a) >= Value_AsNumber(b));
	else if (t == T_DECIMAL)
		r.ival = (as_double(a) >= as_double(b));
	else if (Value_Type(a) == T_WORD && Value_Type(b) == T_WORD)
		r.ival = (mstring_cmp(a.mval, b.mval) >= 0);
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "val", 0, 0,
		         "cannot compare these types");
		 }
	r.ival = (r.ival == 0?0:1); /* clean up after any sloppy comparators */
	return r;
	}

struct value Value_Xor(struct value a, struct value b)
	{
	struct value ret = Value_True();
	enum vtype t = result_type(a, b);
	if (t == T_BOOL)
		ret.ival = (Value_AsBool(a) ^  Value_AsBool(b));
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "vgt", 0, 0,
		         "cannot compare these types");
		}
	return(ret);
	}

struct value Value_And(struct value a, struct value b)
	{
	struct value ret = Value_True();
	enum vtype t = result_type(a, b);
	if (t == T_BOOL)
		ret.ival = (Value_AsBool(a) &&  Value_AsBool(b));
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "vgt", 0, 0,
		         "cannot compare these types");
		}
	return(ret);
	}

struct value Value_Or(struct value a, struct value b)
	{
	struct value ret = Value_True();
	enum vtype t = result_type(a, b);
	if (t == T_BOOL)
		ret.ival = (Value_AsBool(a) || Value_AsBool(b));
	else
		{
		diagnose(DIAG_ERROR, DBG_VALUE, "vgt", 0, 0,
		         "cannot compare these types");
		 }
	return(ret);
	}
