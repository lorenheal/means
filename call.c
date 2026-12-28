#include "symtab.h"
#include "ast.h"
#include "call.h"
#include "exec.h" /* for find_matching_func */
#include "help.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
/*
struct callable {
    char        *name;
    int          param_count;
    int          is_rest;
    int          is_vararg;
    struct value (*builtin)(struct value *args, int argc, struct scope *);
    struct func  *user;
    struct callable *next;          / * overload chain if needed * /
};
*/
struct callable *callable_new(const char *name) /* def */
	{
	struct callable *ret = NULL;
	ret = calloc(1, sizeof(*ret));
	if(!ret)
		{
		diagnose(DIAG_FATAL,DBG_CALL,"cn",0,0,"calloc failure");
		/* doesn't return */
		}
	else
		{
		ret->name = strdup(name);
		ret->param_count = 0;
		ret->is_rest     = 0;
		ret->is_vararg   = 0;
		ret->builtin     = NULL; /* NULL if not builtin */
		ret->user        = NULL; /* NULL if not user function */
		ret->next        = NULL; /* for overloads */
		}
	return ret;
	}

void 
callable_free(struct callable *c) /* def */
	{
	if(c)
		{
		if (c->name) free(c->name);
		free(c);
		}
	return;
	}


/* field wrappers – use these instead of touching the struct */
const char *callable_name(const struct callable *c) /* def */
	{
	return(c?c->name:NULL);
	}

int callable_param_count(const struct callable *c) /* def */
	{
	return(c?c->param_count:0);
	}

int callable_is_rest(const struct callable *c) /* def */
	{
	return(c?c->is_rest:0);
	}

int callable_is_vararg(const struct callable *c) /* def */
	{
	return(c?c->is_vararg:0);
	}

void callable_set_builtin(struct callable *c, struct value (*fn)(struct value *, int, struct scope *)) /* def */
	{
	if(c && fn)
		{
		c->builtin = fn;
		c->user = NULL;
		}
	else if (!c)
		{
		diagnose(DIAG_ERROR, DBG_CALL, "csb", 0, 0, "null callable");
		}
	else if (!fn)
		{
		diagnose(DIAG_WARNING, DBG_CALL, "csb", 0, 0,
		         "setting null builtin on %s", c->name);
		}
	}


void callable_set_user(struct callable *c, struct func *f) /* def */
	{
	if (c && f)
		{
		c->builtin = NULL;
		c->user = f;
		}
	else if (!c)
		{
		diagnose(DIAG_ERROR, DBG_CALL, "csu", 0, 0, "null callable");
		return;
		}
	else if (!f)
		{
		diagnose(DIAG_WARNING, DBG_CALL, "csu", 0, 0,
		         "setting null user func on %s", c->name);
		}
	}

struct func *
callable_user(const struct callable *c)
	{
	return c ? c->user : NULL;
	}

struct value (*callable_builtin(const struct callable *c))(struct value *, int, struct scope *)
	{
	return c ? c->builtin : NULL;
	}

/* helper: walk the param list against the arg expressions */
static int
params_match_args(const struct func *f, struct argnode *args, struct scope *scope) /* def */
	{
	struct param *p;
	struct argnode *a;
	enum vtype got; 
	int ok = 1;
	if (!f)
		ok = 0;
	else
		{
		for (p = f->params, a = args; p && a && ok; p = p->next, a = a->next)
			{
			got = etype_vtype(a->expr, scope);   
			diagnose(DIAG_DEBUG, DBG_CALL, "pma", 0, 0, "param %s want=%d got=%d", 
					p->name, p->vtype, got);
			if (p->vtype != T_ANY && p->vtype != got)
				ok = 0;
			}
		/* remaining params or args means mismatch (unless rest) */
		if (ok && (p || a) && !f->is_rest)
			ok = 0;
		}
	return ok;
	}

struct callable *
find_callable(const char *name, struct argnode *args, struct scope *scope)
	{
	struct callable *ret = NULL;
	int argc = 0;
	struct value *argv = eval_args_for_match(args, scope, &argc); 
	match_info mi;
	struct func *f = find_matching_func(name, argv, argc, scope, &mi);
	if (f && mi.code == MATCH_OK)
		{
		ret = callable_new(name);
		callable_set_user(ret, f);
			ret->param_count = f->param_count;
		ret->is_rest     = f->is_rest;
		if (f->emit_name)
			ret->emit_name = strdup(f->emit_name);
		}
	else
		diagnose(DIAG_ERROR, DBG_CALL, "fc", 0, 0, "undefined function: %s", name);
	if (argv) free(argv);
	return ret;
	}

struct callable *
old_find_callable(const char *name, struct argnode *args, struct scope *scope) /* def */
	{
	struct callable *ret = NULL;
	struct func *chosen = NULL;
	if (!name)
		{
		diagnose(DIAG_ERROR, DBG_CALL, "fc", 0, 0, "null name");
		}
	else
		{
		for (struct scope *sc = scope; sc && !chosen; sc = sc->outer)
			{
			for (struct sym *sym = sc->syms; sym && !chosen; sym = sym->next)
				{
				if (sym->vtype == T_FUNC && sym->func &&
				    strcmp(sym->name, name) == 0)
					{
					for (struct func *f = sym->func; f && !chosen; f = f->next_overload)
						{
						if (params_match_args(f, args, scope))
							chosen = f;
						}
					}
				}
			}
		if (chosen)
			{
			ret = callable_new(name);
			callable_set_user(ret, chosen);
			ret->param_count = chosen->param_count;
			ret->is_rest     = chosen->is_rest;
			if (chosen->emit_name)
				ret->emit_name = strdup(chosen->emit_name);
			}
		else
			{
			diagnose(DIAG_DEBUG, DBG_CALL, "fc", 0, 0,
            		 "lookup failed for '%s'; chain:", name ? name : "(null)");
			if(DEBUG(DBG_CALL)) dump_chain("fc", scope, 0);
			diagnose(DIAG_ERROR, DBG_CALL, "fc", 0, 0, "undefined function: %s", name);
			}
		}
	return ret;
	}

struct value call_callable(struct callable *c,
                           struct value *args, int argc,
                           struct scope *s)
	{
	struct value ret = Value_Empty();
	if (!c)
		{
		diagnose(DIAG_ERROR, DBG_CALL, "cc", 0, 0, "null callable");
		}
	else if (c->builtin)
		ret =  c->builtin(args, argc, s);
	else if (c->user)
		{
		/* temporary bridge – replace with a real call once exec_func
		   is moved behind this layer */
		diagnose(DIAG_WARNING, DBG_CALL, "cc", 0, 0,
		         "user function %s not yet dispatched", c->name);
		}
	else
		diagnose(DIAG_ERROR, DBG_CALL, "cc", 0, 0,
	         "callable %s has neither builtin nor user body", c->name);
	return ret;
	}
