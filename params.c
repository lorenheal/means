#include "params.h"
#include "meanslist.h"
#include "value.h"
#include "symtab.h"
#include "func.h"
#include "exec.h"
#include "help.h"

#include <stdlib.h>
#include <string.h>

struct param *param_new(const char *name, struct value init) /* def */
	{
	struct param *p = calloc(1, sizeof *p);
	if (!p)
		{
		diagnose(DIAG_FATAL, DBG_PARAMS,"pn", 0,0,"memory alloc fail in param_new");
		return NULL; /* never reached */
		}
	p->name = strdup(name);
	p->vtype = init.vtype;
	p->init = Value_Copy(init);   /* store the compile-time value */
	p->required = 0;
	p->next = NULL;
	return p;
	};

/*
struct param {
char *name;
enum vtype vtype;
struct value init;          compile-time default
struct param *next;
int required;    1 = IS LIKE, 0 = has default
int is_rest;
*/

void show_param(struct param *p, const char *where, int line)
	{
	if (!where) where="where?";
	if(p)
		diagnose(DIAG_DEBUG,DBG_PARAMS,where,line,0,
		         "[(%d) p:%s [def:%s] n:%p %s %s]", (int) p->vtype, p->name,
		         p->init, p->next, (p->required?"required":"default"), (p->is_rest?"rest":"not rest"));
	else
		diagnose(DIAG_DEBUG,DBG_PARAMS,where,line,0,"p:(nil)");
	}


int param_is_required(struct param *p)
	{
	int ret = -1;
	if(p) 
		ret = p->required;
	else	
		diagnose(DIAG_ERROR,DBG_PARAMS,"pir",0,0,"NULL parameter");
	return(ret);
	}

struct value  param_default(struct param *p)
	{
	return(p ? (p->init):Value_Empty());
	}



struct param *param_append(struct param *list, const char *name, struct value init) /* def */
	{
	struct param *p = param_new(name, init);
	if (!list)
		return p;
	struct param *tail = list;
	while (tail->next)
		tail = tail->next;
	tail->next = p;
	return list;
	}

struct param *param_from_decl(const char *name, struct expr *exemplar,    /* def */
                              int has_default, struct scope *scope)
	{
	/* Discover type (and default value if has_default!=0) from the exemplar. */
	struct value v = eval_expr(exemplar, scope);
	struct param *p = param_new(name, v);
	if(Value_Type(v) ==T_LIST) /* FIXME */
		p->is_rest = 1;
	p->required = !has_default;
	Value_Free(v, "param_from_decl");
	return p;
	}

struct param *param_append_from_decl(struct param *list,  const char *name, /* def */
                                     struct expr *e, int init, struct scope *scope)
	{
	struct param *p = param_from_decl(name, e, init, scope);
	if (!p)
		return list;
	if (!list)
		return p;
	struct param *tail = list;
	while (tail->next)
		tail = tail->next;
	tail->next = p;
	return list;
	}

struct param *param_from_type(const char *name, enum vtype t, int required) /* def */
	{
	struct value v = Value_EmptyType(t);
	struct param *p = param_new(name, v);   /* copies the empty value */
	p->required = required;
	return p;
	}

struct param *param_link(struct param *list, struct param *p) /* def */
	{
	if (!p) return list;
	if (!list) return p;

	/* reject anything after a rest parameter */
	for (struct param *q = list; q; q = q->next)
		if (q->is_rest)
			{
			diagnose(DIAG_ERROR, DBG_PARAMS, "pl", 0, 0,
			         "parameter after rest parameter");
			param_free(p);
			return list;
			}

	struct param *tail = list;
	while (tail->next)
		tail = tail->next;
	tail->next = p;
	return list;
	}

void
param_free(struct param *list) /* def */
	{
	while (list)
		{
		struct param *n = list->next;
		free(list->name);
		free(list);
		list = n;
		}
	}

struct expr *
argnode_expr(const struct argnode *a) /* def */
	{
	return((a)?(a->expr):(NULL));
	}

struct argnode *
argnode_next(const struct argnode *a) /* def */
	{
	return((a)?(a->next):(NULL));
	}

struct argnode *
argnode_new(struct expr *e) /* def */
	{
	struct argnode *a = calloc(1, sizeof *a);
	if (!a)
		{
		diagnose(DIAG_FATAL, DBG_PARAMS, "an", 0, 0, "out of memory");
		}
	a->expr = e;
	a->next = NULL;
	return a;
	}

struct argnode *
arglist_new(struct expr *e) /* def */
	{
	return argnode_new(e);
	}


void arglist_free(struct argnode *n) {
    while (n) {
        struct argnode *next = n->next;
        /* free_expr(n->expr);    */ 
        free(n);
        n = next;
    }
}

struct argnode *
arglist_append(struct expr *e, struct argnode *list) /* def */
	{
	struct argnode *n = argnode_new(e);
	if (!list)
		return n;
	struct argnode *t = list;
	while (t->next)
		t = t->next;
	t->next = n;
	return list;
	}

struct argnode *
arglist_append_tail(struct argnode *arglist_tail, struct argnode *list) /* def */
	{
	struct argnode *ret = arglist_tail;
	if(list)
		{
		ret = list;
		struct argnode *t = list;
		while (t->next)
			t = t->next;
		t->next = arglist_tail;
		}
	return ret;
	}

struct argnode *
arglist_last(struct argnode *donkey)
	{
	if (!donkey)
		return NULL;
	while (donkey->next)
		donkey = donkey->next;
	return donkey;
	}

int
arglist_length(struct argnode *donkey) /* def */
	{
	int ret = 0;
	for(ret = 0; donkey; donkey=donkey->next)
		{
		ret++;
		}
	return ret;
	}

match_info
params_match(const struct func *f, struct value *argv, int argc) /* def */
	{
	match_info result = { MATCH_OK, NULL, T_UNTYPED, argc };
	const struct param *p;
	int pos, fixed;

	if (!f)
		{
		result.code = MATCH_NULL_FUNC;
		return result;
		}

	fixed = func_param_count(f);
	if (argc > fixed && !func_is_rest(f))
		{
		result.code = MATCH_TOO_MANY;
		return result;
		}

	for (p = f->params, pos = 0; p && result.code == MATCH_OK; p = p->next, pos++)
		{
		if (p->required && pos >= argc)
			{
			result.code   = MATCH_TOO_FEW;
			result.failed = p;
			result.got    = T_UNTYPED;
			}
		else if (pos < argc && !p->is_rest)
			{
			enum vtype want = p->vtype;
			enum vtype got  = Value_Type(argv[pos]);
			if (want != T_UNTYPED && want != T_ANY && want != got)
				{
				result.code   = MATCH_TYPE_MISMATCH;
				result.failed = p;
				result.got    = got;
				}
			}
		}
	return result;
	}

void
report_match_failure(const char *name, const match_info *mi) /* def */
	{
	if (!mi->failed)
		{
		diagnose(DIAG_ERROR, DBG_PARAMS, "rmf", 0, 0,
		         "%s: %s", name,
		         mi->code == MATCH_TOO_FEW  ? "too few arguments" :
		         mi->code == MATCH_TOO_MANY ? "too many arguments" :
		         "no match");
		return;
		}

	const char *want = Value_TypeName(mi->failed->vtype);
	if (mi->got == T_UNTYPED)
		diagnose(DIAG_ERROR, DBG_PARAMS, "rmf", 0, 0,
		         "%s requires 1 %s argument, not %d arguments",
		         name, want, mi->argc);
	else
		diagnose(DIAG_ERROR, DBG_PARAMS, "rmf", 0, 0,
		         "%s requires 1 %s argument, not 1 %s",
		         name, want, Value_TypeName(mi->got));
	}

void
bind_fixed_params(struct func *f, struct value arguments, struct scope *scope) /* def */
	{
	struct value cur = Value_Copy(arguments);
	struct param *p;
	int i = 0;
	if (f)
		{
		for (p = f->params; p && i < func_param_count(f); p = p->next, i++)
			{
			struct value v;
			enum vtype want = p->vtype;
			if (!Value_AsList(cur) || list_isempty(Value_AsList(cur)))
				{
				v = Value_Copy(p->init);
				}
			else
				{
				v = list_first(Value_AsList(cur));
				struct list *next = list_rest(Value_AsList(cur));
				struct value nextv = Value_List(next);
				Value_Free(cur, "bind_fixed_params:cur1");
				cur = nextv;
				list_decref(next, "bind_fixed_params:next1");
				}
			if (p->is_rest)
				{
				struct list *rest_list = list_new();
				list_append(v, rest_list);
				while (Value_AsList(cur) && !list_isempty(Value_AsList(cur)))
					{
					list_append(list_first(Value_AsList(cur)), rest_list);
					struct list *next = list_rest(Value_AsList(cur));
					struct value nextv = Value_List(next);
					Value_Free(cur, "bind_fixed_params:cur2");
					cur = nextv;
					list_decref(next, "bind_fixed_params:next2");
					}
				Value_Free(v, "bind_fixed_params:v1");
				v = Value_List(rest_list);
				}
			if (want != T_UNTYPED && want != T_ANY && want != Value_Type(v))
				{
				diagnose(DIAG_ERROR, DBG_PARAMS, "bfp", 0, 0,
				         "type mismatch for %s", p->name ? p->name : "?");
				Value_Free(v, "bind_fixed_params:v2");
				Value_Free(cur, "bind_fixed_params:cur3");
				return;
				}
			sym_find_in_scope_or_create(p->name, v, scope);
			Value_Free(v, "bind_fixed_params:v3");
			}
		Value_Free(cur, "bind_fixed_params:cur4");
		}
	}

void
params_free(struct param *params, int count) /* def */
	{
	int i;
	/**/
	if (!params)
		return;
	for (i = 0; i < count; i++)
		free(params[i].name);
	free(params);
	}
