#include "emitc.h"
#include "help.h"
#include "ast.h"
#include "symtab.h"
#include <stdlib.h>
#include <string.h>

extern char *Compile_Prefix;

struct mstring *global_declares;
struct mstring *global_funcdefs;

static struct mstring *
emit_mstring_stmt_means(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals);

char * emitc(struct stmt *stmts, struct scope *scope)
	{
	char *t;
	struct mstring *ret = mstring_new("", "emitc");
	struct mstring *comments = mstring_new("", "emitc");
	struct mstring *locals = mstring_new("/* main locals */\n", "emitc");
	struct emit_ctx ctx;
	struct mstring *statements;
	global_declares = mstring_new("\n/* Declarations */\n", "emitc");
	global_funcdefs = mstring_new("\n/* Function definitions */\n", "emitc");
	ctx.prefix = Compile_Prefix;
	ctx.global_prefix = Compile_Prefix;
	ctx.current = NULL;
	ctx.scope = scope;
	ctx.locals = NULL;
	statements = emit_stmts(stmts, &ctx, locals);
	mstring_append(mstring_cstr(locals), global_declares);
	mstring_append_fmt("#include \"%s.h\"\n", ret, "value");
	mstring_append_fmt("#include \"%s.h\"\n", ret, "e_builtins");
	mstring_append_fmt("#include <%s.h>\n", ret, "stdio");
	mstring_append_fmt("#include <%s.h>\n", ret, "stdbool");
	mstring_append("int debug_mask = 0;\n", ret);
	mstring_append(mstring_cstr(global_declares), ret);
	mstring_append_fmt("int main(void)\n{\n%sreturn %d;\n}\n\n",
	                   ret, mstring_cstr(statements), error_count);
	mstring_append(mstring_cstr(global_funcdefs), ret);
	mstring_append(mstring_cstr(comments), ret);
	mstring_free(comments, "emitc");
	mstring_free(global_funcdefs, "emitc");
	mstring_free(global_declares, "emitc");
	mstring_free(statements, "emitc");
	t = strdup(mstring_cstr(ret));
	mstring_free(ret, "emitc");
	return t;
	}


struct mstring * emit_value(const struct value v)
	{
	struct mstring *ret = mstring_new("", "ev");
	switch (Value_Type(v))
		{
		case T_NUMBER:
			mstring_append_fmt("Value_Number(%ld)", ret, Value_AsNumber(v));
			break;
		case T_DECIMAL:
			mstring_append_fmt("Value_Decimal(%g)", ret, Value_AsDecimal(v));
			break;
		case T_WORD:
			mstring_append("Value_Word(\"", ret);
			mstring_append(mstring_cstr(Value_AsWord(v)), ret);
			mstring_append("\")", ret);
			break;
		case T_BOOL:
			mstring_append(Value_AsBool(v) ? "Value_True()" : "Value_False()", ret);
			break;
		default:
			mstring_append("Value_Empty()", ret);
			break;
		}
	return ret;
	}


static int
local_has(const struct local *l, const char *name)
	{
	int ret = 0;
	for (; l && !ret; l = l->next)
		if (strcmp(l->name, name) == 0)
			ret = 1;
	return ret;
	}

static void
local_add(struct local **list, const char *name)
	{
	struct local *n;
	if (!name || local_has(*list, name))
		return;
	n = calloc(1, sizeof *n);
	if (n)
		{
		n->name = strdup(name);
		n->next = *list;
		*list = n;
		}
	}

static void
local_clear(struct local **list)
	{
	struct local *n;
	struct local *next;
	for (n = *list; n; n = next)
		{
		next = n->next;
		free(n->name);
		free(n);
		}
	*list = NULL;
	}


struct mstring *
emit_id_for_var(const char *name, const struct scope *defining_scope)
	{
	struct mstring *ret = mstring_new("", "eifv");
	struct mstring *prefix = scope_emit_prefix((struct scope *)defining_scope);
	if (mstring_len(prefix))
		mstring_append(mstring_cstr(prefix), ret);
	mstring_append(name, ret);
	return ret;
	}

struct mstring *
emit_id_for_func(const struct func *f)
	{
	struct mstring *ret = mstring_new("", "eiff");
	struct mstring *prefix = NULL;
	prefix = scope_emit_prefix(func_lexical_scope(f));
	if (mstring_len(prefix) > 0)
		mstring_append(mstring_cstr(prefix), ret);
	mstring_append((const char *)func_emit_name(f), ret);
	if (prefix)
		mstring_free(prefix, "ec");
	return ret;
	}

struct mstring *
func_emit_prefix(const struct func *f)
	{
	struct mstring *ret = mstring_new("", "fep");
	const char *name = func_emit_name(f);
	if (name)
		{
		mstring_append(name, ret);
		mstring_append("_", ret);
		}
	return ret;
	}

static struct func *
sym_search_free_var(const char *name, struct func *current)
	{
	struct func *ret = NULL;
	struct scope *sc;
	if (!name || !current)
		return NULL;
	for (sc = func_lexical_scope(current); sc && !ret; sc = scope_outer(sc))
		{
		struct sym *sy;
		for (sy = scope_syms(sc); sy && !ret; sy = sym_next(sy))
			{
			if (sym_value_type(sy) == T_FUNC)
				{
				struct func *f = sy->func;
				struct param *p;
				for (p = func_params(f); p && !ret; p = p->next)
					if (strcmp(p->name, name) == 0)
						ret = f;
				}
			}
		}
	return ret;
	}

struct mstring *
emit_var_name(const char *name, const struct emit_ctx *ctx)
	{
	struct mstring *ret = NULL;
	struct scope *fn_scope = NULL;
	struct sym *s = NULL;
	/* 1. current function’s own scope (parameters and locals) */
	if (ctx->current)
		{
		fn_scope = func_lexical_scope(ctx->current);
		s = sym_find_in_scope(name, fn_scope);
		if (s && s->scope == fn_scope)
			return emit_ident(ctx->prefix, name);
		}
	/* 2. global scope */
	if (global_scope && (s = sym_find_in_scope(name, global_scope)))
		return emit_ident(ctx->global_prefix, name);
	/* 3. free-variable search (temporary) */
		{
		struct func *enclosing = sym_search_free_var(name, ctx->current);
		if (enclosing)
			{
			struct mstring *prefix = func_emit_prefix(enclosing);
			ret = emit_ident(mstring_cstr(prefix), name);
			mstring_free(prefix, "evn");
			return ret;
			}
		}
	/* 4. not found */
	diagnose(DIAG_ERROR, DBG_MEANS, "evn", 0, 0,
	         "undefined variable: %s", name ? name : "nonexistent");
	return mstring_new("Value_Empty()", "evn");
	}


static struct func *
find_func(const char *name, struct scope *scope)
	{
	struct func *ret = NULL;
	struct sym *sy;
	for (; scope && !ret; scope = scope_outer(scope))
		{
		sy = sym_find_in_scope(name, scope);
		if (sy && sym_value_type(sy) == T_FUNC)
			ret = sy->func;
		}
	return ret;
	}

static struct mstring *
emit_expr(struct expr *e, struct emit_ctx *ctx)
	{
	struct mstring *ret = NULL;
	if (!e)
		ret = mstring_new("/* null expr */", "ee");
	else
		switch (expr_type(e))
			{
			case EV_VAR:
				ret = emit_var_name(expr_name(e), ctx);
				break;
			case EV_NUM:
			case EV_BOOL:
			case EV_WORD:
				ret = emit_value(expr_value(e));
				break;
			case EV_BINOP:
				{
				struct mstring *left = emit_expr(expr_left(e), ctx);
				struct mstring *right = emit_expr(expr_right(e), ctx);
				const char *fn = "Value_Unknown";
				switch (expr_op(e))
					{
					case GREATER_THAN:
						fn = "Value_Greater";
						break;
					case LESS_THAN:
						fn = "Value_Less";
						break;
					case EQUAL_TO:
						fn = "Emit_Value_Equal";
						break;
					case PLUS:
						fn = "Value_Plus";
						break;
					case MINUS:
						fn = "Value_Sub";
						break;
					case TIMES:
						fn = "Value_Times";
						break;
					case OVER:
						fn = "Value_Over";
						break;
					case LOGICAL_AND:
						fn = "Value_And";
						break;
					case LOGICAL_OR:
						fn = "Value_Or";
						break;
					case EXCLUSIVE_OR:
						fn = "Value_Xor";
						break;
					case UNEQUAL_TO:
						fn = "Value_Unequal";
						break;
					case AT_LEAST:
						fn = "Value_AtLeast";
						break;
					case AT_MOST:
						fn = "Value_AtMost";
						break;
					default:
						break;
					}
				ret = mstring_new(fn, "binop");
				mstring_append("(", ret);
				mstring_append(mstring_cstr(left), ret);
				mstring_append(", ", ret);
				mstring_append(mstring_cstr(right), ret);
				mstring_append(")", ret);
				mstring_free(left, "binop");
				mstring_free(right, "binop");
				}
			break;
			case EV_CALL:
				{
				struct func *f = find_func(expr_name(e), ctx->scope);
				if (f)
					{
					ret = mstring_new(func_emit_name(f), "ee-call");
					mstring_append("(", ret);
					if (func_is_rest(f))
						mstring_append_fmt("%d, ", ret, arglist_length(expr_args(e)));
					struct mstring *args = emit_call_args(f, expr_args(e), ctx);
					mstring_append(mstring_cstr(args), ret);
					mstring_free(args, "ee-call");
					mstring_append(")", ret);
					}
				else
					{
					diagnose(DIAG_ERROR, DBG_EMIT, "ee", 0, 0,
					         "undefined function: %s", expr_name(e));
					ret = mstring_new("Value_Empty()", "ee-badcall");
					}
				}
			break;
			default:
				ret = mstring_new("Value_Empty()", "ee-def");
				break;
			}
	return ret;
	}

struct mstring * emit_arglist(struct argnode *a, struct emit_ctx *ctx)
	{
	struct mstring *ret = mstring_new("", "ea");
	int first = 1;
	for (; a; a = argnode_next(a))
		{
		struct mstring *e = emit_expr(argnode_expr(a), ctx);
		if (!first)
			mstring_append(", ", ret);
		first = 0;
		mstring_append(mstring_cstr(e), ret);
		mstring_free(e, "ea");
		}
	return ret;
	}

struct mstring * emit_call_args(struct func *f, struct argnode *args, struct emit_ctx *ctx) /* def */
	{
	struct mstring *ret = mstring_new("", "eca");
	struct param *p = func_params(f);
	struct argnode *a = args;
	int first = 1;
	for (; p; p = p->next)
		{
		struct mstring *e = NULL;
		if (!first)
			mstring_append(", ", ret);
		first = 0;
		if (a)
			{
			e = emit_expr(argnode_expr(a), ctx);
			a = argnode_next(a);
			}
		else
			e = emit_value(param_default(p));
		mstring_append(mstring_cstr(e), ret);
		mstring_free(e, "eca");
		}
	return ret;
	}

static struct mstring *
emit_mstring_stmt_assign(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals)
	{
	struct mstring *ret = NULL;
	struct mstring *id = NULL;
	struct mstring *rhs = NULL;
	int is_local = 0;

/*
	if (ctx->current)
		{
		for (struct param *p = func_params(ctx->current); p && !is_local; p = p->next)
			if (strcmp(p->name, stmt_name(s)) == 0)
				is_local = 1;
		if (!is_local)
			{
			local_add(&ctx->locals, stmt_name(s));
			is_local = 1;
			}
		}
*/
	id = emit_var_name(stmt_name(s), ctx);

	/* only declare if we got a real identifier, not Value_Empty() */
	if (id && strncmp(mstring_cstr(id), "Value_Empty", 11) != 0 &&
	        !strstr(mstring_cstr(global_declares), mstring_cstr(id)) &&
	        !strstr(mstring_cstr(locals), mstring_cstr(id)))
		{
		struct mstring *decl = mstring_new("struct value ", "emsa");
		mstring_append(mstring_cstr(id), decl);
		mstring_append(" = Value_Empty();\n", decl);
		if (is_local && ctx->current)
			mstring_append(mstring_cstr(decl), locals);
		else
			mstring_append(mstring_cstr(decl), global_declares);
		mstring_free(decl, "emsa");
		}

	rhs = emit_expr(stmt_expr(s), ctx);
	ret = mstring_new("", "emsa");
	if (id && strncmp(mstring_cstr(id), "Value_Empty", 11) != 0)
		{
		mstring_append(mstring_cstr(id), ret);
		mstring_append(" = ", ret);
		}
	mstring_append(mstring_cstr(rhs), ret);
	mstring_append(";\n", ret);
	mstring_free(id, "emsa");
	mstring_free(rhs, "emsa");
	return ret;
	}

struct mstring *
emit_ident(const char *prefix, const char *name)
	{
	struct mstring *ret = mstring_new("", "ei");
	if (prefix && prefix[0])
		mstring_append(prefix, ret);
	if (name)
		mstring_append(name, ret);
	return ret;
	}

void
emit_params(struct func *f, struct mstring *ret)
	{
	int first = 1;
	struct mstring *prefix = func_emit_prefix(f);
	if (f)
		for (struct param *p = func_params(f); p; p = p->next)
			{
			struct mstring *pname = emit_ident(mstring_cstr(prefix), p->name);
			if (!first)
				mstring_append(", ", ret);
			first = 0;
			mstring_append("struct value ", ret);
			mstring_append(mstring_cstr(pname), ret);
			mstring_free(pname, "ep");
			}
	if (first)
		mstring_append("void", ret);
	mstring_free(prefix, "ep");
	}

static struct mstring *
emit_mstring_stmt_means(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals)
	{
	struct func *f = stmt_func(s);
	struct mstring *ret = mstring_new("", "emsm");
	struct mstring *cname = NULL;
	struct mstring *sig = NULL;
	struct emit_ctx nested;
	struct mstring *body = NULL;
	struct mstring *prefix = NULL;
	(void)locals;
	if (!s || !f || !func_emit_name(f))
		{
		diagnose(DIAG_ERROR, DBG_FUNC, "emsm", s ? s->line : 0, 0, "null function");
		mstring_append("/* null function */\n", ret);
		}
	else
		{
		cname = emit_ident(func_emit_name(f), NULL);
		sig = mstring_new("struct value ", "emsm");
		mstring_append(mstring_cstr(cname), sig);
		mstring_append("(", sig);
		emit_params(f, sig);
		mstring_append(")", sig);
		if (!strstr(mstring_cstr(global_declares), mstring_cstr(sig)))
			{
			mstring_append(mstring_cstr(sig), global_declares);
			mstring_append(";\n", global_declares);
			}
		mstring_append(mstring_cstr(sig), ret);
		mstring_append(" /* def */\n{\n", ret);
		mstring_free(sig, "emsm");
		prefix = func_emit_prefix(f);
		nested.prefix = mstring_cstr(prefix);
		nested.global_prefix = ctx->global_prefix;
		nested.current = f;
		nested.scope = func_lexical_scope(f);
		nested.locals = NULL;
		for (struct param *p = func_params(f); p; p = p->next)
			local_add(&nested.locals, p->name);
		body = mstring_new("", "emsm");
			{
			struct mstring *body_locals = mstring_new("", "emsm");
			struct mstring *bs = emit_stmts(func_body(f), &nested, body_locals);
			mstring_append(mstring_cstr(body_locals), body);
			if (bs)
				{
				mstring_append(mstring_cstr(bs), body);
				mstring_free(bs, "emsm");
				}
			mstring_free(body_locals, "emsm");
			}
		mstring_append(mstring_cstr(body), ret);
		mstring_append("}\n", ret);
		mstring_free(body, "emsm");
		local_clear(&nested.locals);
		mstring_free(cname, "emsm");
		mstring_free(prefix, "emsm");
		}
	return ret;
	}

static struct mstring *
emit_mstring_stmt_return(struct stmt *s, struct emit_ctx *ctx)
	{
	struct mstring *ret = mstring_new("", "emsr");
	struct argnode *args = stmt_args(s);
	if (!args)
		mstring_append("return Value_Empty();\n", ret);
	else if (argnode_next(args) == NULL)
		{
		struct mstring *e = emit_expr(argnode_expr(args), ctx);
		mstring_append("return ", ret);
		mstring_append(mstring_cstr(e), ret);
		mstring_append(";\n", ret);
		mstring_free(e, "emsr");
		}
	else
		{
		struct mstring *a = emit_arglist(args, ctx);
		mstring_append("return m_list(", ret);
		mstring_append_fmt("%d, ", ret, arglist_length(args));
		mstring_append(mstring_cstr(a), ret);
		mstring_append(");\n", ret);
		mstring_free(a, "emsr");
		}
	return ret;
	}

static struct mstring *
emit_mstring_stmt_call(struct stmt *s, struct emit_ctx *ctx)
	{
	struct mstring *ret = NULL;
	struct func *f = find_func(stmt_name(s), ctx->scope);
	if (f)
		{
		ret = mstring_new(func_emit_name(f), "emsc");
		mstring_append("(", ret);
		if (func_is_rest(f))
			{
			mstring_append_fmt("%d", ret, arglist_length(stmt_args(s)));
			if (stmt_args(s))
				mstring_append(", ", ret);
			struct mstring *args = emit_arglist(stmt_args(s), ctx);
			mstring_append(mstring_cstr(args), ret);
			mstring_free(args, "emsc");
			}
		else
			{
			struct mstring *args = emit_call_args(f, stmt_args(s), ctx);
			mstring_append(mstring_cstr(args), ret);
			mstring_free(args, "emsc");
			}
		mstring_append(");\n", ret);
		}
	else
		{
		diagnose(DIAG_ERROR, DBG_EMIT, "emsc", 0, 0, "undefined function: %s", stmt_name(s));
		ret = mstring_new("/* bad call ", "emsc");
		mstring_append_fmt("%s */\n", ret, stmt_name(s));
		}
	return ret;
	}

static struct mstring *
emit_mstring_stmt_if(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("if(Value_AsBool(", "emsi");
	struct mstring *cond = emit_expr(stmt_expr(s), ctx);
	mstring_append(mstring_cstr(cond), ret);
	mstring_append("))\n{\n", ret);
	mstring_free(cond, "emsi");
	struct mstring *body = emit_stmts(stmt_body(s), ctx, locals);
	if (body)
		{
		mstring_append(mstring_cstr(body), ret);
		mstring_free(body, "emsi");
		}
	mstring_append("}\n", ret);
	if (stmt_else(s))
		{
		struct mstring *eb = emit_stmts(stmt_else(s), ctx, locals);
		if (eb)
			{
			mstring_append("else {\n", ret);
			mstring_append(mstring_cstr(eb), ret);
			mstring_free(eb, "emsie");
			mstring_append("}\n", ret);
			}
		}
	return ret;
	}

static struct mstring *
emit_mstring_stmt_while(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("while(Value_AsBool(", "emsw");
	struct mstring *cond = emit_expr(stmt_expr(s), ctx);
	mstring_append(mstring_cstr(cond), ret);
	mstring_append("))\n{\n", ret);
	mstring_free(cond, "emsw");
	struct mstring *body = emit_stmts(stmt_body(s), ctx, locals);
	if (body)
		{
		mstring_append(mstring_cstr(body), ret);
		mstring_free(body, "emsw");
		}
	mstring_append("}\n", ret);
	return ret;
	}

struct mstring *
emit_stmts(struct stmt *s, struct emit_ctx *ctx, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("", "es");
	for (; s; s = stmt_next(s))
		{
		struct mstring *t = NULL;
		switch (stmt_type(s))
			{
			case ST_ASSIGN:
				t = emit_mstring_stmt_assign(s, ctx, locals);
				break;
			case ST_RETURN:
				t = emit_mstring_stmt_return(s, ctx);
				break;
			case ST_CALL:
				t = emit_mstring_stmt_call(s, ctx);
				break;
			case ST_IF:
				t = emit_mstring_stmt_if(s, ctx, locals);
				break;
			case ST_WHILE:
				t = emit_mstring_stmt_while(s, ctx, locals);
				break;
			case ST_MEANS:
				{
				struct mstring *def = emit_mstring_stmt_means(s, ctx, locals);
				if (def)
					{
					mstring_append(mstring_cstr(def), global_funcdefs);
					mstring_free(def, "es");
					}
				}
			break;
			case ST_BLOCK:
				t = emit_stmts(stmt_body(s), ctx, locals);
				break;
			default:
				diagnose(DIAG_FATAL, DBG_EMIT, "es", 0, 0, "unknown statement");
				break;
			}
		if (t)
			{
			mstring_append(mstring_cstr(t), ret);
			mstring_free(t, "es");
			}
		}
	return ret;
	}

/* returns a caller-owned mstring of a C statement */
struct mstring *
emit_means_error(int line, const char *message)
	{
	struct mstring *ret = mstring_new("","eme");
	mstring_append_fmt("means_error(%d, \"%s\");\n", ret, line, message);
	return(ret);
	}
