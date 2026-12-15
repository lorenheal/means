#include "emitc.h"
#include "exec.h"
#include "help.h"
#include "mstring.h"
#include "symtab.h"
#include "e_builtins.h"
#include "builtins.h"
#include "call.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>


static struct mstring *emit_expr(struct expr *e, struct scope *scope);

static struct mstring *emit_mstring_stmt_means(struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_assign(struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_call(struct stmt *s, struct scope *scope);
struct mstring *emit_call(struct callable *c, struct argnode *args, struct scope *scope);

static struct mstring *emit_mstring_stmt_block( struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_while( struct stmt *s, struct scope *scope);

static struct mstring *emit_mstring_stmt_if( struct stmt *s, struct scope *scope);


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

struct mstring *global_declares;
struct mstring *global_funcdefs;

void
emitc(FILE *outf, struct stmt *stmts, struct scope *scope) /* def */
	{
	global_declares = mstring_new("","emitc");
	global_funcdefs = mstring_new("","emitc");
	struct mstring *statements = emit_stmts(stmts, scope); /* appends to declares & funcdefs */
	
	d_fprintf(0,outf,"#include <stdio.h>\n");
	d_fprintf(0,outf,"#include \"value.h\"\n");
	d_fprintf(0,outf,"#include \"e_builtins.h\"\n");
	d_fprintf(0,outf,"\n");
	d_fprintf(0,outf,"int debug_mask = 0;\n");
	d_fprintf(0,outf,"\n");
	d_fprintf(0,outf,mstring_cstr(global_declares));
	d_fprintf(0,outf,"int main(void)\n");
	d_fprintf(0,outf,"{\n");
	d_fprintf(0,outf, mstring_cstr(statements));
	d_fprintf(0,outf,"return 0;\n");
	d_fprintf(0,outf,"}\n");

	d_fprintf(0,outf,mstring_cstr(global_funcdefs));
	}

struct mstring *emit_call(struct callable *c,
                          struct argnode *args,
                          struct scope *scope)
	{
	(void)scope;
	const char *nm = callable_name(c);
	if (c->user && c->user->emit_name)
		nm = c->user->emit_name;
	struct mstring *ret =  mstring_new(nm, "ec");
	mstring_append("(", ret);
	/* vararg builtins expect a leading argc */
	if (callable_is_vararg(c))
		{
		int n = 0;
		for (struct argnode *a = args; a; a = a->next) n++;
		char buf[16];
		snprintf(buf, sizeof buf, "%d", n);
		mstring_append(buf, ret);
		if (args) mstring_append(", ", ret);
		}

	/* ordinary arguments */
	for (struct argnode *a = args; a; a = a->next)
		{
		struct mstring *arg = emit_expr(a->expr, scope);
		mstring_append(mstring_cstr(arg), ret);   /* or whatever your append is called */
		mstring_free(arg, "emit_call");
		if (a->next) mstring_append(", ", ret);
		}
	mstring_append(")", ret);
	return ret;
	}

struct mstring *emit_stmts(struct stmt *s, struct scope *scope) /* def */
	{
	struct mstring *ret = mstring_new("/* */\n","emit_stmt");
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
					t =  emit_mstring_stmt_means(s, scope);
					mstring_append(mstring_cstr(t), global_funcdefs);
					break;
				case ST_ASSIGN:
					{
					t = emit_mstring_stmt_assign(s, scope);
					mstring_append(mstring_cstr(t), ret);
					}
					break;
				case ST_RETURN:
					break;
				case ST_IF:
					t = emit_mstring_stmt_if(s, scope);
					mstring_append(mstring_cstr(t),ret);
					break;
				case ST_WHILE:
					t = emit_mstring_stmt_while(s, scope);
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
					t = emit_mstring_stmt_block(s, scope);
					mstring_append(mstring_cstr(t),ret);
					}	
					break;
				default:
					{
					char buf[32];
					snprintf(buf, sizeof(buf), "/* line: %d */\n", s->line);
					mstring_append(buf,ret);
					}
				break;
				}
			if(t) mstring_free(t,"emit_stmts");
			s = stmt_next(s);
			}
		}
	return(ret);
	}

static struct mstring *emit_mstring_stmt_assign(struct stmt *s, struct scope *scope)
	{
	struct sym *sym = sym_find_in_scope(s->name, scope);   /* current scope only */
	struct mstring *ret;
	if (sym && sym_is_allocated(sym))
		{
		/* already a local in this C block — plain assignment */
		ret = mstring_new("", "emsa");
		}
	else
		{
		/* new local (or previously inserted but not yet allocated) */
		if (!sym)
			{
			scope_insert(s->name, scope);          /* scope owns it */
			sym = sym_find_in_scope(s->name, scope);
			}
		ret = mstring_new("struct value ", "emsa");
		sym_mark_allocated(sym, 1);
		}
	mstring_append(s->name, ret);
	mstring_append(" = ", ret);
	struct mstring *rhs = emit_expr(s->expr, scope);
	if (rhs)
		{
		mstring_append(mstring_cstr(rhs), ret);
		mstring_free(rhs, "emsa");
		}
	else
		{
		mstring_append("Value_Empty()", ret);
		}
	mstring_append(";\n", ret);
	return ret;
	}

static void emit_params(struct func *f, struct mstring *ret)
{
    int first = 1;
	if(f)
    for (struct param *p = f->params; p; p = p->next) {
        if (!first) mstring_append(", ", ret);
        first = 0;
        mstring_append("struct value ", ret);
        mstring_append(p->name, ret);
    }
    if (first) mstring_append("void", ret);   /* zero-arg */
}

static struct mstring *emit_mstring_stmt_means( struct stmt *s, struct scope *scope)
	{
	struct mstring *ret = mstring_new("struct value " ,"emsm");
	struct mstring *decl = mstring_new("struct value " ,"emsm");
	if(scope) diagnose(DIAG_DEBUG, DBG_EMIT, "emsm", 
		s->line, 0, "/* passed scope: %s %p */\n", scope->name, (void *) scope);
	if(s && s->func && s->func->emit_name)
		{
		/* this block could use some refactoring */
		struct func *f = s->func;
		struct scope *body_scope = scope_new(f->emit_name, f->lexical_scope);
		mstring_append(f->emit_name,ret); 
		/**/
		mstring_append(f->emit_name,decl); 
		/**/
		mstring_append("(",ret);
		mstring_append("(",decl);
		/**/
		emit_params(s->func, ret);
		emit_params(s->func, decl);
		/**/
		mstring_append(") /* def */\n", ret);
		mstring_append(");\n", decl);
		/**/
		mstring_append(mstring_cstr(decl), global_declares);
		mstring_free(decl,"emsm");
		/**/
		mstring_append("{\n", ret);
		/* bind parameters so the body emitter sees them as already allocated */
		for (struct param *p = f->params; p; p = p->next) 
			{
			scope_insert(p->name, body_scope);
			sym_mark_allocated(sym_find(p->name, body_scope), 1);
			}
		struct mstring *bs = emit_stmts(f->body, body_scope);  
		if(bs)
			{
			mstring_append(mstring_cstr(bs), ret);
			mstring_free(bs, "emsm"); 
			}
		mstring_append("\n}\n", ret);
		}
	else
		{
		diagnose(DIAG_ERROR,DBG_FUNC,"emsm",s? s->line:0,0,"null function");
		}
	return ret;
	}

static struct mstring *emit_mstring_stmt_block( struct stmt *s, struct scope *scope)
	{
	struct mstring *ret = mstring_new("{\n","emsb");
	struct mstring *bs = emit_stmts( s->body, scope);   /* or emit_stmts */
	if(bs)
		{
		mstring_append(mstring_cstr(bs), ret);
		mstring_free(bs, "emsb");
		}
	mstring_append("}\n", ret);
	return ret;
	}

static struct mstring *emit_mstring_stmt_while( struct stmt *s, struct scope *scope)
	{
	struct mstring *ret = mstring_new("while(Value_AsBool(","emsw");
	struct mstring *cond = emit_expr(s->expr, scope); /* while condition */
	mstring_append(mstring_cstr(cond),ret);
	mstring_append("))\n",ret);
	mstring_free(cond,"emsw");
	mstring_append("{\n", ret);
	struct mstring *wb = emit_stmts( s->body, scope);   /* while body */
	if(wb)
		{
		mstring_append(mstring_cstr(wb), ret);
		mstring_free(wb, "emsw");
		}
	mstring_append("}\n", ret);
	return ret;
	}

static struct mstring *emit_mstring_stmt_if( struct stmt *s, struct scope *scope)
	{
	struct mstring *ret = mstring_new("if(Value_AsBool(","emsi");
	struct mstring *cond = emit_expr(s->expr, scope); /* if condition */
	mstring_append(mstring_cstr(cond),ret);
	mstring_append("))\n",ret);
	mstring_free(cond,"emsw");
	mstring_append("{\n", ret);
	struct mstring *ib = emit_stmts( s->body, scope);   /* if body */
	if(ib)
		{
		mstring_append(mstring_cstr(ib), ret);
		mstring_free(ib, "emsi");
		}
	mstring_append("}\n", ret);
	if(s->else_body)
		{
		struct mstring *eb = emit_stmts( s->else_body, scope);   /* if body */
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
	/* else DIAG_FATAL, */
	if (c) {
        ret = emit_call(c, stmt_args(s), scope);
        mstring_append(";\n", ret);
        callable_free(c);
		} 
	else 
		{
        ret = mstring_new(s->name, "emsc-bad");
        mstring_append("();\n", ret);
		}
	mstring_append("(", ret);
	int first = 1;
	if (!strcmp(s->name, "exit")||(!strcmp(s->name, "print")))
		{
		char buf[16];
		int argc = arglist_length(stmt_args(s));
		snprintf(buf, sizeof buf, "%d", argc);
		mstring_append(buf, ret);
		mstring_append(", ", ret);
		}
	struct argnode *a;
	for (a = stmt_args(s); a; a = argnode_next(a))
		{
		if (!first) mstring_append(", ", ret);
		first = 0;
		/**/
		struct mstring *argtxt = emit_expr(a->expr, scope);
		if (argtxt)
			{
			mstring_append(mstring_cstr(argtxt), ret);
			mstring_free(argtxt, "emsc");
			}
		else
			{
			mstring_append("/* bad arg */", ret);
			}
		}
	/**/
	mstring_append(");\n", ret);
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
			case EQUAL_TO:     fn = "Value_Equal"; break;
			case PLUS:         fn = "Value_Add"; break;
			case MINUS:        fn = "Value_Sub"; break;
			/* \ldots other operators \ldots */
			default:           fn = "Value_Unknown"; 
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
			{
			char buf[64];
			snprintf(buf, sizeof buf, "Value_Number(%ld)", e->val.ival);
			ret = mstring_new(buf, "ee-num");
			}
		break;
		case EV_WORD:
			{
			ret = mstring_new("Value_Word(\"", "ee-word");
			/* later: proper C escaping of the contents */
			mstring_append(mstring_cstr(e->val.mval), ret);
			mstring_append("\")", ret);
			}
		break;
		case EV_VAR:
			ret = mstring_new(e->name, "ee-var");
			break;
		case EV_LIST:
			{
			int argc = 0;
			char buf[32];
			argc = arglist_length(e->args);
			snprintf(buf, sizeof buf, "list(%d", argc);
			ret = mstring_new(buf, "ee-list");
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
				ret = emit_call(c, e->args, scope);  
				callable_free(c);                     /* if find_ returned a fresh wrapper */
				}
			else
				{
				diagnose(DIAG_ERROR, DBG_EMIT, "ee", 0, 0,
				         "undefined function: %s", e->name);
				ret = mstring_new("0", "ee-badcall");
				}
			break;
			}
		/*
		{
		ret = mstring_new(e->name, "ee-call");
		mstring_append("(", ret);
		struct argnode *a;
		int first = 1;
		for (a = e->args; a; a = argnode_next(a)) {
		    if (!first) mstring_append(", ", ret);
		    first = 0;
		    struct mstring *at = emit_expr(a->expr, scope);
		    if (at) {
		        mstring_append(mstring_cstr(at), ret);
		        mstring_free(at, "ee-call");
		    }
		}
		mstring_append(")", ret);
		}
		break;
		*/
		default:
			ret = mstring_new("/* unhandled expr */", "ee-def");
			break;
		}
	return ret;
	}
