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

extern const char *Compile_Prefix;

static struct mstring *emit_expr(struct expr *e, struct scope *scope);

static struct mstring *emit_mstring_stmt_means(struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_assign(struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_call(struct stmt *s, struct scope *scope);
struct mstring *emit_call(struct callable *c, struct argnode *args, struct scope *scope);

static struct mstring *emit_mstring_stmt_block( struct stmt *s, struct scope *scope);
static struct mstring *emit_mstring_stmt_while( struct stmt *s, struct scope *scope);

static struct mstring *emit_mstring_stmt_if( struct stmt *s, struct scope *scope);
struct mstring *emit_arglist(struct argnode *arglist, struct scope *scope);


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

struct mstring *global_declares; /* init/free by emitc */
struct mstring *global_funcdefs; /* init/free by emitc */

char *
emitc(struct stmt *stmts, struct scope *scope) /* def */
	{
	char *t;
	struct mstring *ret = mstring_new("", "emitc");
	struct mstring *comments = mstring_new("","emitc");
	global_declares = mstring_new("","emitc");
	global_funcdefs = mstring_new("","emitc");
	struct mstring *statements = emit_stmts(stmts, scope); /* appends to declares & funcdefs */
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
	if (callable_is_vararg(c) || callable_is_rest(c))
		{
		int n = arglist_length(args);
		mstring_append_fmt("%d", ret, n);
		if (args) mstring_append(", ", ret);
		}
	/* ordinary arguments */
	for (struct argnode *a = args; a; a = a->next)
		{
		struct mstring *arg = emit_expr(a->expr, scope);
		mstring_append(mstring_cstr(arg), ret);   
		mstring_free(arg, "emit_call");
		if (a->next) mstring_append(", ", ret);
		}
	mstring_append(")", ret);
	return ret;
	}

struct mstring *emit_stmts(struct stmt *s, struct scope *scope) /* def */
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
					{
					struct argnode *args = s->args;
					if (!args)
						{
						diagnose(DIAG_DEBUG, DBG_EMIT, "es-str1", 0, 0, 
							"/* return with null args */");
						mstring_append("return Value_Empty();\n", ret);
						break;
						}
					if (args->next == NULL)
						{
						/* single value: return it directly */
						t = emit_expr(args->expr, scope);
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



static struct mstring *emit_mstring_stmt_assign(struct stmt *s, struct scope *scope)
	{
	struct sym *sym = sym_find_in_scope(s->name, scope);
	struct mstring *ret;
	/* already allocated in this scope and marked constant → refuse */
	if (sym && sym_is_allocated(sym) && Value_IsConstant(&sym->val))
		{
		diagnose(DIAG_ERROR, DBG_EMIT, "emsa", s->line, 0,
		         "cannot assign to constant '%s'", s->name);
		ret = mstring_new("/* rejected assignment to constant */\n", "emsa");
		}
	else if (sym && sym_is_allocated(sym))
		{
		ret = mstring_new("", "emsa");          /* plain assignment */
		}
	else
		{
		if (!sym)
			{
			scope_insert(s->name, scope);
			sym = sym_find_in_scope(s->name, scope);
			}
		/* const on first declaration if this statement is constant */
		ret = mstring_new(stmt_is_const(s) ? "const struct value " : "struct value ", "emsa");
		sym_mark_allocated(sym, 1);
		if (stmt_is_const(s))
			{
			struct value v = Value_Empty();
			Value_Set_Constant(&v);
			sym->val = v;
			}
		}
	mstring_append(s->name, ret);
	mstring_append(" = ", ret);
	struct mstring *rhs = emit_expr(s->expr, scope);
	if (rhs && sym)
		sym_set_vtype(etype_vtype(s->expr, scope), sym);
	if (rhs)
		{
		mstring_append(mstring_cstr(rhs), ret);
		mstring_free(rhs, "emsa");
		}
	else
		mstring_append("Value_Empty()", ret);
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
	if(scope)
		{
		diagnose(DIAG_DEBUG, DBG_EMIT, "emsm", 
		s->line, 0, "/* passed scope: %s %p */\n", scope->name, (void *) scope);
		dump_chain(scope,0);
		}
	if(s && s->func && s->func->emit_name)
		{
		dump_chain(s->func->lexical_scope,0);
		/* this block could use some refactoring */
		struct func *f = s->func;
		struct scope *body_scope = scope_new(f->emit_name, scope);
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
			struct sym *s = sym_find(p->name, body_scope);
			if (s) 
				{
				s->val.vtype = p->vtype;   
				sym_mark_allocated(s, 1);
				}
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
        ret = mstring_new("/* bad call */", "emsc");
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
			ret = mstring_new("", "ee-num");
			if (e->val.vtype == T_DECIMAL)
				mstring_append_fmt("Value_Decimal(%g)", ret, e->val.fval);
			else
				mstring_append_fmt("Value_Number(%ld)", ret, e->val.ival);
			break;
		case EV_BOOL:
			ret =  mstring_new(e->val.ival ? "Value_True()" : "Value_False()", "ee-bool");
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
			int argc = arglist_length(e->args);
			ret = mstring_new("", "ee-list");
			mstring_append_fmt("%slist(%d", ret, Compile_Prefix, argc );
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

