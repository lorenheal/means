#include "symtab.h"
#include "ast.h"
#include "params.h"
#include "exec.h"
#include "meanslist.h"
#include "value.h"
#include "func.h"
#include "help.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

static struct value
build_arguments_list(struct argnode *args, struct scope *scope) /* def */
	{
	struct value ret = Value_Empty();
	struct list *lst;
	struct argnode *a;
	/**/
	lst = list_new();
	for (a = args; a; a = argnode_next(a))
		{
		struct value v = eval_expr(argnode_expr(a), scope);
		list_append(v, lst);
		Value_Free(v,"build_arguments_list");  /* list_append copies */
		}
	ret = Value_List(lst);
	list_decref(lst, "build_arguments_list");
	return(ret);
	}

/* Temporary array of evaluated arguments for overload matching.
   Caller frees the array and each value. */
static struct value *
values_new(int n)
{
    if (n <= 0)
        return NULL;
    struct value *v = calloc(n, sizeof *v);
    /* FIXME diagnose on failure */
    return v;
}

/* Temporary array only for overload matching;  */
/* FIXME this is completely creaky; see the reimplementation note in params.h  */
static struct value *
eval_args_for_match(struct argnode *args, struct scope *scope, int *argc_out) /* def */
	{
	struct value *ret = NULL;
	int n = 0;
	struct argnode *a, *one = NULL;
	/**/
	if(args)
		{
		if(!argnode_next(args)) /* only one item */
			{
			/* single node: if its expression is not already a list, wrap it */
			struct expr *e = argnode_expr(args); /* treats arglist as an arg */
			if (expr_type(e) != EV_LIST)
				{
				one = arglist_new(e);
				args = one;
				}
			}
			/* else it is already a list; keep it */
			/* multi-node arglist (the AND form) is already correct */
		for (a = args; a; a = argnode_next(a))
			n++;
		ret = values_new(n); /* exits on failure, so presume ret is OK */
		int i = 0;
		for (a = args; a; a = argnode_next(a), i++)
			{
			ret[i] = eval_expr(argnode_expr(a), scope);
			diagnose(DIAG_DEBUG, DBG_EXEC, "eafm", 0, 0, "arg[%d] etype=%d vtype=%d lval=%p",
					 i, a->expr->etype, ret[i].vtype,
					 (ret[i].vtype == T_LIST) ? (void *)ret[i].lval : NULL);
			}
		}
		/* else args is NULL and n is 0. */
	*argc_out = n;
	if(one) arglist_free(one); 
	return ret;
	}

static struct func *
find_matching_func(const char *name, struct value *argv, int argc,
                   struct scope *scope, match_info *out_mi)
	{
	struct func *first = sym_find_function(name, scope);
	struct func *f = first;
	match_info mi = { MATCH_TYPE_MISMATCH, NULL, T_UNTYPED, argc };
	while (f)
		{
		mi = params_match(f, argv, argc);
		if (mi.code == MATCH_OK)
			break;
		f = func_next_overload(f);
		}
	if (out_mi)
		*out_mi = mi;
	return f ? f : first;
	}

struct value
call_func(const char *name, struct argnode *args, struct scope *scope) /* def */
	{
	int argc = 0;
	struct value *argv = eval_args_for_match(args, scope, &argc);
	struct value result = Value_Empty();
	match_info mi = { MATCH_NULL_FUNC, NULL, T_UNTYPED, 0 };
	struct func *f = find_matching_func(name, argv, argc, scope, &mi);
	diagnose(DIAG_DEBUG, DBG_EXEC, "cf", 0, 0, "match %s %d mr: %d",
	         (f && f->name) ? f->name : "(null)", argc, mi.code);
	if (f && mi.code == MATCH_OK)
		{
		struct list *arglst = list_new();
		struct scope *lex = func_lexical_scope(f);
		struct scope *parent = scope_outer(lex);
		struct scope *local = scope_new(func_name(f), lex);
		struct value arguments = Value_Empty();
		/* push the call's activation scope */
		scope_set_activation(local, parent?parent:lex);
		if(DEBUG(DBG_EXEC)) dump_chain(local,0);
		if (argc > 0)
			{
			arguments = Value_List(arglst); /* 2 refs for arglst */
			for (int i = 0; i < argc; i++)
				list_append(argv[i], Value_AsList(arguments));
			}
		sym_set_value("arguments", arguments, local);
		if (func_param_count(f) > 0)
			bind_fixed_params(f, arguments, local);
		if (func_builtin(f))
			result = func_builtin(f)(local);
		else
			result = exec_stmts(func_body(f), local);
		struct value owned = Value_Copy(result);
		/* pop the call's activation scope */
		scope_set_activation(NULL, parent?parent:lex);
		Value_Free(result, "call_func:result");
		result = owned;
		Value_Free(arguments, "call_func:arguments");
		/* list_decref(arglst, "call_func"); */
		if(argv) 	
			free(argv);
		scope_free(local);
		}
	else
		{
		report_match_failure(name, &mi);
		}
	return result;
	}

/*
*return T_DECIMAL if either operand is decimal,
* else T_NUMBER if both are numbers,
* else T_UNTYPED
*/
enum vtype result_type(struct value a, struct value b) /* def */
	{
	int ret = T_UNTYPED;
	if ((Value_Type(a) == T_DECIMAL) || (Value_Type(b) == T_DECIMAL))
		ret = T_DECIMAL;
	else if ((Value_Type(a) == T_NUMBER) && (Value_Type(b) == T_NUMBER))
		ret = T_NUMBER;
	return ret;
	}
/* promote a number value to double; caller has already checked it is numeric */
static double as_double(struct value v) /* def */
	{
	return (Value_Type(v) == T_DECIMAL) ? Value_AsDecimal(v)
	       : (double)Value_AsNumber(v);
	}

struct value
eval_expr(struct expr *e, struct scope *scope) /* def */
	{
	struct value z = Value_Empty();
	if (!e)
		return z;
	switch (expr_type(e))
		{
		case EV_NUM:
		case EV_WORD:
		case EV_BOOL:
			return Value_Copy(expr_value(e));
		case EV_VAR:
			{
			struct sym *s = sym_find(expr_name(e), scope);
			if (!s)
				{
				diagnose(DIAG_ERROR,DBG_EXEC,"exv1",e->line,0, "undefined variable: %s\n", e->name);
				return z;
				}
			diagnose(DIAG_DEBUG, DBG_EXEC,"exv2", 0, 0, "lookup %s type %d", e->name, Value_Type(s->val));
			return Value_Copy(sym_value(s));
			}
		case EV_BINOP:
			{
			struct value l = eval_expr(expr_left(e), scope);
			struct value r = eval_expr(expr_right(e), scope);
			struct value result = Value_Empty();

			switch (expr_op(e))
				{
				/* logical — truth-value only */
				case LOGICAL_AND:
				case LOGICAL_OR:
				case EXCLUSIVE_OR:
					{
					int lb = Value_IsTrue(l);
					int rb = Value_IsTrue(r);
					int res = (expr_op(e) == LOGICAL_AND) ? (lb && rb)
					          : (expr_op(e) == LOGICAL_OR)  ? (lb || rb)
					          :                          (lb != rb);
					result = Value_Bool(res);
					break;
					}

				/* everything else is numeric / comparison */
				default:
					{
					enum vtype rt = result_type(l, r);
					if (rt == T_UNTYPED)
						{
						diagnose(DIAG_ERROR, DBG_EXEC,"exb", e->line, 0,
						         "non-numeric operands for operator");
						break;
						}
					double ld = as_double(l);
					double rd = as_double(r);
					int is_comparison = 0;
					double res = 0.0;

					switch (expr_op(e))
						{
						case PLUS:
							res = ld + rd;
							break;
						case MINUS:
							res = ld - rd;
							break;
						case TIMES:
							res = ld * rd;
							break;
						case OVER:
							if (rd == 0.0)
								diagnose(DIAG_WARNING, DBG_USER,"exb", e->line, 0, "division by zero");
							res = (rd != 0.0) ? ld / rd : 0.0;
							break;
						case GREATER_THAN:
							res = ld >  rd;
							is_comparison = 1;
							break;
						case LESS_THAN:
							res = ld <  rd;
							is_comparison = 1;
							break;
						case EQUAL_TO:
							res = ld == rd;
							is_comparison = 1;
							break;
						case UNEQUAL_TO:
							res = ld != rd;
							is_comparison = 1;
							break;
						case AT_LEAST:
							res = ld >= rd;
							is_comparison = 1;
							break;
						case AT_MOST:
							res = ld <= rd;
							is_comparison = 1;
							break;
						case STAYS:
							res = ld == rd;
							is_comparison = 1;
							break;
						default:
							diagnose(DIAG_ERROR, DBG_EXEC,"exb", e->line, 0, "unknown operator");
							break;
						}

					if (is_comparison)
						result = Value_Bool(res != 0.0);
					else
						result = (rt == T_DECIMAL) ? Value_Decimal(res)
						         : Value_Number((long)res);
					break;
					}
				}
			Value_Free(l, "EV_BINOP:l");
			Value_Free(r, "EV_BINOP:r");
			return result;
			}
		case EV_CALL:
			return call_func(expr_name(e), expr_args(e), scope);
		case EV_LIST:
			{
			struct value ret = Value_Empty();
			struct list *lst = list_new();
			struct argnode *a;
			for (a = expr_args(e); a; a = argnode_next(a))
				{
				struct value v = eval_expr(argnode_expr(a), scope);
				list_append(v, lst);
				Value_Free(v,"EV_LIST:v");
				}
			ret = Value_List(lst);
			list_decref(lst, "EV_LIST");
			return(ret);
			}
		default:
			return z;
		}
	}

struct value
exec_stmts(struct stmt *s, struct scope *scope) /* def */
	{
	struct value result = Value_Empty();
	int done = 0;
	while (s && !done)
		{
		diagnose(DIAG_DEBUG,DBG_EXEC,"es",0,0,"stype=%d\n", s->stype);
		switch (stmt_type(s))
			{
			case ST_ASSIGN:
				{
				struct value v = eval_expr(stmt_expr(s), scope);
				if (stmt_is_const(s)) Value_Set_Constant(&v);
				sym_set_value(stmt_name(s), v, scope);
				Value_Free(v, "ST_ASSIGN");
				break;
				}
			case ST_CALL:
				{
				struct value r = call_func(stmt_name(s), stmt_args(s), scope);
				diagnose(DIAG_DEBUG, DBG_EXEC,"esc", 0, 0,
				         "received empty=%d\n", Value_IsEmpty(r));
				Value_Free(r, "ST_CALL");
				break;
				}
			case ST_BLOCK:
				{
				struct value r = exec_stmts(stmt_body(s), scope);
				if (!Value_IsEmpty(r))
					{
					result = r;
					done = 1;
					break;
					}
				Value_Free(r, "ST_BLOCK");
				break;
				}
			case ST_RETURN:
				{
				int len = arglist_length(stmt_args(s));
				if(len == 0)
					{
					result = Value_Empty();
					done = 1;
					} 
				else if (len > 1)
					{
					result = build_arguments_list(stmt_args(s), scope);
					done = 1;
					}
				else if (len == 1) 
					{
					struct value v = eval_expr(argnode_expr(stmt_args(s)), scope);
					if (Value_Type(v) == T_LIST)
						{
						Value_Free(v, "ST_RETURN");
						result = build_arguments_list(stmt_args(s), scope);  /* already a list */
						}
					else
						{
						result = v;   /* bare value */
						}
					done = 1;
					}
				break;
				}
			case ST_IF:
				{
				struct value cond = eval_expr(stmt_expr(s), scope);
				struct value r;
				if (Value_IsTrue(cond))
					r = exec_stmts(stmt_body(s), scope);
				else
					r = exec_stmts(stmt_else(s), scope);
				Value_Free(cond, "ST_IF:cond");
				if (!Value_IsEmpty(r))
					{
					result = r;
					done = 1;
					}
				else
					Value_Free(r, "ST_IF:r");
				break;
				}
			case ST_WHILE:
				{
				struct value cond = eval_expr(s->expr, scope);
				/* WARN: possible infinite loop if cond never becomes false */
				while (Value_IsTrue(cond))
					{
					struct value r = exec_stmts(stmt_body(s), scope);
					Value_Free(cond, "ST_WHILE");
					if (!Value_IsEmpty(r))
						{
						result = r; /* taking ownership */
						done = 1;
						break;
						}
					else
						{
						Value_Free(r, "ST_WHILE");
						cond = eval_expr(stmt_expr(s), scope);
						}
					}
				Value_Free(cond, "ST_WHILE:cond");
				break;
				}
			default:
				diagnose(DIAG_ERROR, DBG_GRAMMAR, "xs", s->line, 0, 
					"unknown statment n:%s %d", s->name, (int) s->stype);
				break;
			}
		s = stmt_next(s);
		}
	return result;
	}
