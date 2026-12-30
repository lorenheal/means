#include "emitc.h"
#include "exec.h"
#include "help.h"
#include "mstring.h"
#include "symtab.h"
#include "e_builtins.h"
#include "builtins.h"
#include "call.h"
#include "comments.h"
#include <limits.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

struct freevar
	{
	char *name;
	struct scope *defining;
	char *emit_name;
	struct freevar *next;
	};

static struct freevar *freevars = NULL;

static void
freevar_add(const char *name, struct scope *defining)
	{
	struct freevar *fv;
	struct mstring *ename;
	if (!name || !defining)
		return;
	for (fv = freevars; fv; fv = fv->next)
		if (strcmp(fv->name, name) == 0)
			return;
	fv = calloc(1, sizeof *fv);
	if (!fv)
		return;
	fv->name = strdup(name);
	fv->defining = defining;
	ename = emit_id_for_var(name, defining);
	fv->emit_name = strdup(mstring_cstr(ename));
	mstring_free(ename, "fvadd");
	fv->next = freevars;
	freevars = fv;
	}

static const char *
freevar_emit_name(const char *name)
	{
	struct freevar *fv;
	for (fv = freevars; fv; fv = fv->next)
		if (strcmp(fv->name, name) == 0)
			return fv->emit_name;
	return NULL;
	}

static void
freevar_clear(void)
	{
	struct freevar *fv;
	struct freevar *next;
	for (fv = freevars; fv; fv = next)
		{
		next = fv->next;
		free(fv->name);
		free(fv->emit_name);
		free(fv);
		}
	freevars = NULL;
	}

static void
collect_free_in_stmt(struct stmt *s, struct func *f)
	{
	struct param *p;
	int is_param;
	if (!s)
		return;
	for (; s; s = stmt_next(s))
		{
		if (stmt_type(s) == ST_ASSIGN)
			collect_free_in_expr(stmt_expr(s), f);
		else if (stmt_type(s) == ST_RETURN)
			collect_free_in_arglist(stmt_args(s), f);
		else if (stmt_type(s) == ST_IF || stmt_type(s) == ST_WHILE ||
		         stmt_type(s) == ST_BLOCK)
			collect_free_in_stmt(stmt_body(s), f);
		else if (stmt_type(s) == ST_CALL)
			collect_free_in_arglist(stmt_args(s), f);
		else if (stmt_type(s) == ST_MEANS)
			collect_free_in_stmt(func_body(stmt_func(s)), stmt_func(s));
		}
	}

static void
collect_free_in_expr(struct expr *e, struct func *f)
	{
	struct param *p;
	int is_param;
	struct scope *sc;
	if (!e)
		return;
	if (expr_type(e) == EV_VAR)
		{
		is_param = 0;
		for (p = func_params(f); p; p = p->next)
			if (strcmp(p->name, expr_name(e)) == 0)
				is_param = 1;
		if (!is_param)
			{
			for (sc = func_lexical_scope(f); sc; sc = scope_outer(sc))
				if (sym_find_in_scope(expr_name(e), sc))
					{
					freevar_add(expr_name(e), sc);
					break;
					}
			}
		}
	else if (expr_type(e) == EV_BINOP)
		{
		collect_free_in_expr(expr_left(e), f);
		collect_free_in_expr(expr_right(e), f);
		}
	else if (expr_type(e) == EV_CALL)
		collect_free_in_arglist(expr_args(e), f);
	}

static void
collect_free_in_arglist(struct argnode *a, struct func *f)
	{
	for (; a; a = argnode_next(a))
		collect_free_in_expr(argnode_expr(a), f);
	}

extern const char *Compile_Prefix;

static struct mstring *emit_expr(struct expr *e, struct scope *scope);

struct mstring *emit_call(struct callable *c, struct argnode *args, struct scope *scope);
static struct mstring *emit_mstring_stmt_means(struct stmt *s, struct scope *scope, struct mstring *);
static struct mstring *emit_mstring_stmt_assign(struct stmt *s, struct scope *scope, struct mstring *);
static struct mstring *emit_mstring_stmt_call(struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_block( struct stmt *s, struct scope *scope, struct mstring *);
static struct mstring *emit_mstring_stmt_while( struct stmt *s, struct scope *scope, struct mstring *);
static struct mstring *emit_mstring_stmt_if( struct stmt *s, struct scope *scope, struct mstring *);
struct mstring *emit_arglist(struct argnode *arglist, struct scope *scope);
static void emit_params(struct func *f, struct scope *scope, struct mstring *ret);
/* These are the only things that know how to build emitnames.  */
struct mstring *emit_id_for_func(const struct func *f);
struct mstring *emit_id_for_var(const char *name, const struct scope *defining_scope);
struct mstring *emit_prefix_for_scope(const struct scope *s);
/* static struct mstring *full_emit_name(struct func *f); */
void
sym_set_constant(struct sym *s);
struct mstring * emit_value(const struct value v);


void d_fprintf(int depth, FILE *stream,  const char *format, ...);  

struct mstring *global_declares; /* init/free by emitc */
struct mstring *global_funcdefs; /* init/free by emitc */

char *
emitc(struct stmt *stmts, struct scope *scope) /* def */
	{
	char *t;
	struct mstring *ret = mstring_new("", "emitc");
	struct mstring *comments = mstring_new("","emitc");
	struct mstring *locals = mstring_new("/* main locals */\n","emitc");
	global_declares = mstring_new("\n/* Declarations */\n","emitc");
	global_funcdefs = mstring_new("\n/* Function definitions */\n","emitc");
		/* emit_stmts appends to declares & funcdefs */
	struct mstring *statements = emit_stmts(stmts, scope, locals); 
	mstring_append(mstring_cstr(locals), global_declares); /* capture top-level var */
	mstring_append_fmt("#include \"%s.h\"\n", ret, "value");
	mstring_append_fmt("#include \"%s.h\"\n", ret, "e_builtins");
	mstring_append_fmt("#include <%s.h>\n", ret, "stdio");
	mstring_append_fmt("#include <%s.h>\n", ret, "stdbool");
	mstring_append("int debug_mask = 0;\n", ret);
	mstring_append(mstring_cstr(global_declares), ret);
	mstring_append_fmt("int main(%s)\n", ret, "void");
	mstring_append("{\n", ret);
	mstring_append( mstring_cstr(statements), ret);
	mstring_append_fmt("return %d;\n}\n\n", ret, error_count);
	mstring_append(mstring_cstr(global_funcdefs), ret);
	comment_flush_all(comments);
	mstring_append(mstring_cstr(comments), ret);
	mstring_free(comments, "emitc");
	mstring_free(global_funcdefs, "emitc");
	mstring_free(global_declares, "emitc");
	mstring_free(statements, "emitc");
	t = strdup(mstring_cstr(ret));
	mstring_free(ret,"emitc");
	return(t);
	}

struct mstring *emit_stmts(struct stmt *s, struct scope *scope, struct mstring *locals) /* def */
	{
	struct mstring *ret = mstring_new("","emit_stmt");
	if(!s)
		diagnose(DIAG_ERROR, DBG_EMIT, "ecs", 0, 0, "null statement" ); 
	else
		{
		while(s)
			{
			struct mstring *t = mstring_new("\n","emit_stmt,type");
			switch(stmt_type(s))
				{
				case ST_MEANS: 
					struct mstring *sublocals = mstring_new("","es");
					t =  emit_mstring_stmt_means(s, scope, sublocals);
					mstring_append(mstring_cstr(t), global_funcdefs);
					break;
				case ST_ASSIGN:
					{
					t = emit_mstring_stmt_assign(s,scope,locals);
					mstring_append(mstring_cstr(t), ret);
					}
					break;
				case ST_RETURN:
					{
					struct argnode *args = stmt_args(s);
					if (!args)
						{
						diagnose(DIAG_DEBUG, DBG_EMIT, "es-str1", 0, 0, 
							"/* return with null args */");
						mstring_append("return Value_Empty();\n", ret);
						break;
						}
					if (argnode_next(args) == NULL)
						{
						/* single value: return it directly */
						t = emit_expr(argnode_expr(args), scope);
						mstring_append("return ", ret);
						mstring_append(mstring_cstr(t), ret);
						mstring_append(";\n", ret);
						}
					else
						{
						/* several values: wrap them so C sees one struct value */
						t = emit_arglist(args, scope);
						mstring_append("return m_list(", ret);
						int n = arglist_length(args);
						mstring_append_fmt("%d, ", ret, n);
						mstring_append(mstring_cstr(t), ret);
						mstring_append(");\n", ret);
						}
					}
					break;
				case ST_IF:
					t = emit_mstring_stmt_if(s, scope, locals);
					mstring_append(mstring_cstr(t),ret);
					break;
				case ST_WHILE:
					t = emit_mstring_stmt_while(s, scope, locals);
					mstring_append(mstring_cstr(t),ret);
					break;
				case ST_CALL:
					{
					t = emit_mstring_stmt_call(s, scope);
					mstring_append(mstring_cstr(t),ret);
					}
					break;
				case ST_BLOCK:
					{
					t = emit_mstring_stmt_block(s, scope, locals);
					mstring_append(mstring_cstr(t),ret);
					}	
					break;
				default:
					{
					diagnose(DIAG_FATAL, DBG_EMIT, "es-std", 0, 0, 
							"/* Unknown statement line %d", s->line);
					}
				break;
				}
			if(t) mstring_free(t,"emit_stmts");
			s = stmt_next(s);
			}
		}
	return(ret);
	}

/*
* These are the only things that know how to build emitnames.
*/
struct mstring *emit_prefix_for_scope(const struct scope *s);

struct mstring *emit_id_for_var(const char *name, const struct scope *defining_scope)
	{
	struct mstring *ret = mstring_new("", "eifv");
	struct mstring *prefix = scope_emit_prefix((struct scope *) defining_scope);
	if (mstring_len(prefix))
		mstring_append(mstring_cstr(prefix), ret);
	mstring_append(name, ret);
	return(ret);
	}


struct mstring *emit_id_for_func(const struct func *f) /* def */
	{
	struct mstring *ret = mstring_new("","eiff");
	struct mstring *prefix = NULL;
	prefix = scope_emit_prefix(func_lexical_scope(f));
	if (mstring_len(prefix) > 0)
		mstring_append(mstring_cstr(prefix), ret);
	mstring_append((const char *) func_emit_name(f), ret);
	if (prefix) 
		mstring_free(prefix, "ec");
	return(ret);
	}

int
sym_is_constant(const struct sym *s)
	{
	int ret = 0;
	if (s)
		{
		struct value v = sym_value(s);
		ret = Value_IsConstant(&v);
		}
	return ret;
	}


static int
assign_is_constant(struct stmt *s, struct sym *sym)
	{
	int ret = 0;
	if (sym && sym_is_allocated(sym) && sym_is_constant(sym))
		ret = 1;
	else if (stmt_is_const(s))
		ret = 1;
	return ret;
	}

static struct mstring *
assign_decl_string(const char *emit_id, int is_const)
	{
	struct mstring *ret = mstring_new("", "ads");
	mstring_append(is_const ? "const struct value " : "struct value ", ret);
	mstring_append(emit_id, ret);
	mstring_append(" = Value_Empty();\n", ret);
	return ret;
	}

static struct mstring *
assign_rhs_string(struct stmt *s, struct scope *scope)
	{
	struct mstring *ret = emit_expr(s->expr, scope);
	if (!ret)
		{
		diagnose(DIAG_ERROR, DBG_EMIT, "ars", s->line, 0, "%s no rhs", stmt_name(s));
		ret = mstring_new("Value_Empty()", "ars");
		}
	return ret;
	}

static struct mstring *
assign_statement_string(const char *emit_id, struct mstring *rhs)
	{
	struct mstring *ret = mstring_new("", "ass");
	mstring_append(emit_id, ret);
	mstring_append(" = ", ret);
	mstring_append(mstring_cstr(rhs), ret);
	mstring_append(";\n", ret);
	return ret;
	}

static struct mstring *
emit_mstring_stmt_assign(struct stmt *s, struct scope *scope, struct mstring *locals)
	{
	struct mstring *ret = NULL;
	struct mstring *emit_id = NULL;
	struct mstring *decl = NULL;
	struct mstring *rhs = NULL;
	struct mstring *stmt = NULL;
	struct sym *sym = NULL;
	struct mstring *decls = NULL;
	int is_const;
	emit_id = emit_id_for_var(stmt_name(s), scope);
	sym = sym_find_in_scope(stmt_name(s), scope);
	if (!sym)
		sym = scope_insert(stmt_name(s), scope);
	is_const = assign_is_constant(s, sym);
	if (sym && sym_is_allocated(sym) && sym_is_constant(sym))
		{
		ret = mstring_new("means_error(\"rejected assignment to constant \");\n", "emsa");
		}
	else
		{
		if (!sym_is_allocated(sym))
			{
			decls = (scope_outer(scope) == NULL) ? global_declares : locals;
			decl = assign_decl_string(mstring_cstr(emit_id), is_const);
			mstring_append(mstring_cstr(decl), decls);
			mstring_free(decl, "emsa");
			sym_mark_allocated(sym, 1);
			if (is_const)
				sym_set_constant(sym);
			}
		rhs = assign_rhs_string(s, scope);
		stmt = assign_statement_string(mstring_cstr(emit_id), rhs);
		ret = stmt;
		mstring_free(rhs, "emsa");
		}
	mstring_free(emit_id, "emsa");
	return ret;
	}

void
sym_set_constant(struct sym *s)
	{
	if (s)
		{
		struct value v = sym_value(s);
		Value_Set_Constant(&v);
		sym_set_value(v, s);
		}
	}

static void emit_params(struct func *f, struct scope *scope, struct mstring *ret) /* def */
{
    int first = 1;
	if(f)
		{
		struct mstring *prefix = scope_emit_prefix(scope);
		for (struct param *p = f->params; p; p = p->next) 
			{
			if (!first) mstring_append(", ", ret);
			first = 0;
			mstring_append("struct value ", ret);
			mstring_append(mstring_cstr(prefix), ret);
			mstring_append(p->name, ret);
			}
		mstring_free(prefix,"ep");
		}
    if (first) mstring_append("void", ret);   /* zero-arg */
}


static struct mstring *emit_mstring_stmt_block( struct stmt *s, struct scope *scope, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("{\n","emsb");
	struct mstring *bs = emit_stmts( s->body, scope, locals);   /* or emit_stmts */
	if(bs)
		{
		mstring_append(mstring_cstr(bs), ret);
		mstring_free(bs, "emsb");
		}
	mstring_append("}\n", ret);
	return ret;
	}

static struct mstring *emit_mstring_stmt_while( struct stmt *s, struct scope *scope, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("while(Value_AsBool(","emsw");
	struct mstring *cond = emit_expr(s->expr, scope); /* while condition */
	mstring_append(mstring_cstr(cond),ret);
	mstring_append("))\n",ret);
	mstring_free(cond,"emsw");
	mstring_append("{\n", ret);
	struct mstring *wb = emit_stmts( s->body, scope, locals);   /* while body */
	if(wb)
		{
		mstring_append(mstring_cstr(wb), ret);
		mstring_free(wb, "emsw");
		}
	mstring_append("}\n", ret);
	return ret;
	}

struct mstring *emit_default_args(struct param *p, struct argnode *a, struct scope *scope)
	{
	struct mstring *ret = mstring_new("","eda");
	int first = 1;
	while (p)
		{
		if (!first)
			mstring_append(", ", ret);
		first = 0;
		if (a)
			{
			/* supplied argument */
			struct mstring *e = emit_expr(a->expr, scope);
			mstring_append(mstring_cstr(e), ret);
			mstring_free(e, "ec");
			a = argnode_next(a);
			}
		else if (!param_is_required(p)) 
			{
			/* missing argument — emit the default */
			struct mstring *d = emit_value(param_default(p));
			mstring_append(mstring_cstr(d), ret);
			mstring_free(d, "ec");
			}
		else
			{
			diagnose(DIAG_ERROR, DBG_EMIT, "ec", 0, 0,
					 "missing required argument for %s ", p->name);
			mstring_append("Value_Empty()", ret);
			}
		p = p->next;
		}
	return(ret);
	}

struct mstring *
emit_call(struct callable *c, struct argnode *args, struct scope *scope) /* def */
	{
	struct mstring *ret = mstring_new("", "ec");
	struct mstring *arg = NULL;
	struct func *user = c ? callable_user(c) : NULL;
	int n;
	if (user)
		{
		struct mstring *mid = emit_id_for_func(user);
		mstring_append(mstring_cstr(mid), ret);
		free(mid);
		}
	else
		mstring_append(callable_name(c), ret);
	mstring_append("(", ret);
	if (callable_is_vararg(c) || callable_is_rest(c))
		{
		n = arglist_length(args);
		mstring_append_fmt("%d", ret, n);
		if (args)
			mstring_append(", ", ret);
		}
	if (c && (callable_builtin(c) || callable_is_vararg(c) || callable_is_rest(c)))
		arg = emit_arglist(args, scope);
	else if (user)
		arg = emit_default_args(user->params, args, scope);
	else
		arg = emit_arglist(args, scope);
	if (arg)
		{
		mstring_append(mstring_cstr(arg), ret);
		mstring_free(arg, "ec");
		}
	mstring_append(")", ret);
	return ret;
	}

/*
static int
body_has_nested(struct stmt *s)
	{
	int found = 0;
	for (; s && !found; s = stmt_next(s))
		{
		if (stmt_type(s) == ST_MEANS)
			found = 1;
		else if (stmt_type(s) == ST_BLOCK ||
		         stmt_type(s) == ST_IF ||
		         stmt_type(s) == ST_WHILE)
			found = body_has_nested(stmt_body(s));
		}
	return found;
	}
*/

static struct mstring *
emit_mstring_stmt_means(struct stmt *s, struct scope *scope, struct mstring *locals) /* def */
	{
	struct func *f = stmt_func(s);
	struct mstring *ret = NULL;
	struct mstring *cname = NULL;
	struct mstring *sig = NULL;
	struct mstring *decl = NULL;
	struct mstring *bs = NULL;
	struct scope *body_scope = NULL;
	struct mstring *decls = NULL;
	int nested;
	if (DEBUG(DBG_EMIT))
		dump_chain("emsm1", scope, 0);
	if (!s || !f || !func_emit_name(f))
		{
		diagnose(DIAG_ERROR, DBG_FUNC, "emsm", s ? s->line : 0, 0, "null function");
		ret = mstring_new("/* null function */\n", "emsm");
		}
	else
		{
		if (DEBUG(DBG_EMIT))
			dump_chain("emsm2", f->lexical_scope, 0);
		nested = 1; /* body_has_nested(f->body); */
		decls = nested ? global_declares : locals;
		cname = emit_id_for_func(f);
		body_scope = scope_new(f->name, f->lexical_scope);
		sig = mstring_new("struct value ", "emsm");
		mstring_append(mstring_cstr(cname), sig);
		mstring_append("(", sig);
		emit_params(f, body_scope, sig);
		mstring_append(")", sig);
		decl = mstring_new(mstring_cstr(sig), "emsm");
		mstring_append(";\n", decl);
		mstring_append(mstring_cstr(decl), global_declares); /* prototypes always file-scope */
		mstring_free(decl, "emsm");
		ret = mstring_new(mstring_cstr(sig), "emsm");
		mstring_append(" /* def */\n{\n", ret);
		mstring_free(sig, "emsm");
		for (struct param *p = f->params; p; p = p->next)
			{
			struct sym *sy = scope_insert(p->name, body_scope);
			if (sy)
				{
				sy->val.vtype = p->vtype;
				sym_mark_allocated(sy, 1);
				}
			else
				diagnose(DIAG_ERROR, DBG_EMIT, "emsm", s->line, 0,
				         "cannot scope_insert %s", p->name);
			}
			/* insert free variables into the scope nested functions will walk */
		for (struct stmt *st = f->body; st; st = stmt_next(st))
			{
			/* free local variables are stored in the global scope under their
			* mangled names
			*/
			if (stmt_type(st) == ST_ASSIGN)
				{
				struct mstring *ename = emit_id_for_var(stmt_name(st), f->lexical_scope);
		/*		mstring_append("struct value ", global_declares);
				mstring_append(mstring_cstr(ename), global_declares);
				mstring_append(" = Value_Empty();\n", global_declares);
				struct sym *sy = scope_insert(stmt_name(st), global_scope);
		*/
				struct sym *sy = scope_insert(stmt_name(st), f->lexical_scope);
				if (sy)
					{
					sy->emit_name = strdup(mstring_cstr(ename));
					sym_mark_allocated(sy, 1);
					}
				mstring_free(ename, "emsm");
				}
			}
		if(DEBUG(DBG_SYMTAB)) dump_chain("emsm", body_scope, 0);
		bs = emit_stmts(f->body, body_scope, locals);
		if (bs)
			{
			mstring_append(mstring_cstr(locals), decls); /* variable decls follow decls */
			mstring_append(mstring_cstr(bs), ret);
			mstring_free(bs, "emsm");
			}
		mstring_append("\n}\n", ret);
		mstring_free(cname, "emsm");
		mstring_free(locals, "emsm");
		}
	return ret;
	}
	

static struct mstring *emit_mstring_stmt_if( struct stmt *s, struct scope *scope, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("if(Value_AsBool(","emsi");
	struct mstring *cond = emit_expr(s->expr, scope); /* if condition */
	mstring_append(mstring_cstr(cond),ret);
	mstring_append("))\n",ret);
	mstring_free(cond,"emsw");
	mstring_append("{\n", ret);
	mstring_new("/* if_body local */", "emsi");
	struct mstring *ib = emit_stmts( s->body, scope, locals);   /* if body */
	if(ib)
		{
		mstring_append(mstring_cstr(ib), ret);
		mstring_free(ib, "emsi");
		}
	mstring_append("}\n", ret);
	if(s->else_body)
		{
		struct mstring *eb = emit_stmts( s->else_body, scope, locals );   /* else body */
		if(eb)
			{
			mstring_append("else {\n", ret);
			mstring_append(mstring_cstr(eb), ret);
			mstring_free(eb, "emsie");
			mstring_append("}\n", ret);
			}
		}
	return ret;
	}

static struct mstring *emit_mstring_stmt_call(struct stmt *s, struct scope *scope)
	{
	struct mstring *ret;
	struct callable *c = NULL;;
	if(s)
		c = find_callable(s->name, s->args, scope);
	else
		diagnose(DIAG_FATAL, DBG_EMIT, "emsc", 0, 0, "null statement" );
	if (c) {
        ret = emit_call(c, stmt_args(s), scope);
        mstring_append(";\n", ret);
        callable_free(c);
		} 
	else 
		{
		diagnose(DIAG_ERROR, DBG_EMIT, "emsc", 0, 0, "undefined function: %s", s->name);
        ret = mstring_new("/* bad call ", "emsc");
		mstring_append_fmt(" %s */\n", ret, s->name);
		}
	return ret;
	}

struct mstring *emit_arglist(struct argnode *arglist, struct scope *scope)
{
	struct mstring *ret = mstring_new("", "emit_arglist");
	if (!arglist)
		return ret;
	for (struct argnode *a = arglist; a; a = a->next)
		{
		struct mstring *e = emit_expr(a->expr, scope);
		if (a != arglist)
			mstring_append(", ", ret);
		mstring_append(mstring_cstr(e), ret);
		mstring_free(e,"ea");
		}
	return ret;
}

static struct mstring *emit_expr(struct expr *e, struct scope *scope) /* def */
	{
	if (!e) return mstring_new("/* null expr */", "ee");

	struct mstring *ret = NULL;
	switch (e->etype)
		{
		case EV_BINOP: 
			{
			struct mstring *left  = emit_expr(e->left,  scope);
			struct mstring *right = emit_expr(e->right, scope);
			char *fn    = NULL;

			switch (e->op) {
			case GREATER_THAN: fn = "Value_Greater"; break;
			case LESS_THAN:    fn = "Value_Less"; break;
			case STAYS:       
			case EQUAL_TO:     fn = "Emit_Value_Equal"; break;
			case PLUS:         fn = "Value_Plus"; break;
			case MINUS:        fn = "Value_Sub"; break;
			case TIMES:        fn = "Value_Times"; break;
			case OVER:         fn = "Value_Over"; break;
			case LOGICAL_AND:  fn = "Value_And" ; break;
			case LOGICAL_OR:   fn = "Value_Or" ; break;
			case EXCLUSIVE_OR: fn = "Value_Xor" ; break;
			case UNEQUAL_TO:   fn = "Value_Unequal" ; break;
			case AT_LEAST:     fn = "Value_AtLeast" ; break;
			case AT_MOST:      fn = "Value_AtMost" ; break;
			default:           
				diagnose(DIAG_FATAL, DBG_EMIT, "ee",0,0,"op unknown: %d", (int) e->op);
				fn = "Value_Unknown";  /* never reached */
				break;
			}
			struct mstring *ret = mstring_new(fn, "binop");
			mstring_append("(", ret);
			mstring_append(mstring_cstr(left),  ret);
			mstring_append(", ", ret);
			mstring_append(mstring_cstr(right), ret);
			mstring_append(")", ret);
			mstring_free(left,  "binop");
			mstring_free(right, "binop");
			return ret;
			}
		case EV_NUM:
			ret = emit_value(e->val);
			/*
			if (e->val.vtype == T_DECIMAL)
				mstring_append_fmt("Value_Decimal(%g)", ret, e->val.fval);
			else
				mstring_append_fmt("Value_Number(%ld)", ret, e->val.ival);
			*/
			break;
		case EV_BOOL:
			ret = emit_value(e->val);
			break;
		case EV_WORD:
			ret = emit_value(e->val);
			break;
		case EV_VAR:
			{
			struct sym *sy = sym_find(expr_name(e), scope);
			if (sy && sym_emit_name(sy))
				ret = mstring_new(sym_emit_name(sy), "ee-var");
			else
				{
				diagnose(DIAG_ERROR, DBG_EMIT, "ee", 0, 0,
						 "undefined variable: %s", expr_name(e));
				ret = mstring_new("Value_Empty()", "ee-var");
				}
			break;
			}
		case EV_LIST:/* This is hard-coded and creaky */
			{
			int argc = arglist_length(e->args); 
			ret = mstring_new("", "ee-list");
			mstring_append_fmt("%s_list(%d", ret, Compile_Prefix, argc );
			for (struct argnode *a = e->args; a; a = argnode_next(a))
				{
				mstring_append(", ", ret);
				struct mstring *elt = emit_expr(a->expr, scope);
				if (elt)
					{
					mstring_append(mstring_cstr(elt), ret);
					mstring_free(elt, "ee-list");
					}
				else
					{
					mstring_append("Value_Number(0)", ret);
					}
				}
			mstring_append(")", ret);
			}
		break;
		case EV_CALL:
			{
			struct callable *c = find_callable(e->name, e->args, scope);
			if (c)
				{
				ret = emit_call(c, e->args, scope);   /* uses c->emit_name if set */
				callable_free(c);
				}
			else
				{
				diagnose(DIAG_ERROR, DBG_EMIT, "ee", 0, 0,
						 "undefined function: %s", e->name);
				ret = mstring_new("Value_Number(0)", "ee-badcall");
				}
			break;
			}
		default:
			diagnose(DIAG_FATAL, DBG_EMIT, "ee",0,0,"expr unknown: %d", (int) e->etype);

			ret = mstring_new("/* unhandled expression */ Value_Empty()", "ee-def");
			break;
		}
	return ret;
	}

struct mstring * emit_value(const struct value v) /* def */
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

void d_fprintf(int depth, FILE *stream,  const char *format, ...)  /* def */
	{
	for (int i = 0; i < depth; i++)
		{
		fputc('\t', stream);
		}
	va_list args;
	va_start(args, format);
	vfprintf(stream, format, args);
	va_end(args);
	}
