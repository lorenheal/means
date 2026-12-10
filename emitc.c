#include "emitc.h"
#include "exec.h"
#include "help.h"
#include "mstring.h"
#include "symtab.h"
#include "e_builtins.h"
#include "builtins.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>


static struct mstring *emit_expr(struct expr *e);

static struct mstring *emit_mstring_stmt_assign(struct stmt *s);
static struct mstring *emit_mstring_stmt_call(struct stmt *s);


void d_fprintf(int depth, FILE *stream,  const char *format, ...) {
    for (int i = 0; i < depth; i++) {
        fputc('\t', stream);
    }
    va_list args;
    va_start(args, format);
    vfprintf(stream, format, args);
    va_end(args);
}


void
emitc(FILE *outf, struct stmt *stmts, struct scope *scope) /* def */ 
	{
	/* scope is probably global */
    d_fprintf(0,outf,"#include <stdio.h>\n");
    d_fprintf(0,outf,"#include \"value.h\"\n");     
    d_fprintf(0,outf,"#include \"e_builtins.h\"\n");   
    d_fprintf(0,outf,"\n");
    d_fprintf(0,outf,"int debug_mask = 0;\n");
    d_fprintf(0,outf,"\n");
    d_fprintf(0,outf,"int main(void)\n");
    d_fprintf(0,outf,"{\n");
    emit_stmts(0, outf, stmts, scope);
    d_fprintf(0,outf,"return 0;\n");
    d_fprintf(0,outf,"}\n");
	}

void emit_stmts(int depth, FILE *outf, struct stmt *s, struct scope *scope) /* def */
	{
	(void)scope;
	/*	diagnose(DIAG_FATAL, DBG_EMIT, "ecs", 0, 0, "null scope" ); */
	if(s && (depth >= 0)) 
		{
		struct mstring *curst = mstring_new("/* comment */\n","emit_stmt");
		while(s)
			{
			struct mstring *t = mstring_new("\n","emit_stmt,type"); 
			switch(stmt_type(s))
				{
				case ST_ASSIGN: 
					{
					struct mstring *t = emit_mstring_stmt_assign(s);
					mstring_append(mstring_cstr(t), curst);
					mstring_free(t, "emit_stmts");
					}
				break;
				case ST_RETURN: break;
				case ST_IF: break;
				case ST_WHILE: break;
				case ST_CALL: 
					{
					t = emit_mstring_stmt_call(s);
					mstring_append(mstring_cstr(t),curst);
					}
					break;
				case ST_BLOCK: break;
				default: 
					{
					d_fprintf(depth,outf,"/* default */\n");
					}
					break;
				}
			if(t) mstring_free(t,"emit_stmts");
			s = stmt_next(s);
			}
			d_fprintf(depth, outf, "%s", mstring_cstr(curst));	
			if(curst) 
				mstring_free(curst,"emit_stmts"); 
		}
	else
		diagnose(DIAG_FATAL, DBG_EMIT, "ecs", 0, 0, "null statement or depth problem" );
	}

static struct mstring *emit_mstring_stmt_assign(struct stmt *s)
{
    struct mstring *ret = mstring_new("struct value ", "emsa");
    mstring_append(s->name, ret);
    mstring_append(" = ", ret);

    struct mstring *rhs = emit_expr(s->expr);
    if (rhs) {
        mstring_append(mstring_cstr(rhs), ret);
        mstring_free(rhs, "emsa");
    } else {
        mstring_append("Value_Empty()", ret);
    }
    mstring_append(";\n", ret);
    return ret;
}

static struct mstring *emit_mstring_stmt_call(struct stmt *s)
	{
	struct mstring *ret = NULL;
	char ename[256];
	int first = 1;
	/**/
	if (is_builtin(s->name))
		snprintf(ename, sizeof ename, "e_%s", s->name);
	else
		snprintf(ename, sizeof ename, "%s", s->name);
	if (!strcmp(s->name, "exit"))
		{
		char buf[32];
		int argc = arglist_length(stmt_args(s));
		snprintf(buf, sizeof buf, "e_exit(%d", argc);
		ret = mstring_new(buf, "emsc");
		first = 0;
		}
	else
		{
		ret = mstring_new(ename, "emsc");
		mstring_append("(", ret);
		}
	struct argnode *a;
	for (a = stmt_args(s); a; a = argnode_next(a))
		{
		if (!first) mstring_append(", ", ret);
		first = 0;
		/**/
		struct mstring *argtxt = emit_expr(a->expr);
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

static struct mstring *emit_expr(struct expr *e)
{
    if (!e) return mstring_new("/* null expr */", "ee");

    struct mstring *ret = NULL;
    switch (e->etype) {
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
    case EV_CALL:
        {
		char ename[256]; /* the next few lines need an mstring_prepend */
		if(is_builtin(e->name))
			snprintf(ename, sizeof ename, "e_%s", e->name);
		else
			snprintf(ename, sizeof ename, "%s", e->name);
        ret = mstring_new(ename, "ee-call");
        mstring_append("(", ret);
        struct argnode *a;
        int first = 1;
        for (a = e->args; a; a = argnode_next(a)) {
            if (!first) mstring_append(", ", ret);
            first = 0;
            struct mstring *at = emit_expr(a->expr);
            if (at) {
                mstring_append(mstring_cstr(at), ret);
                mstring_free(at, "ee-call");
            }
        }
        mstring_append(")", ret);
        }
        break;
    default:
        ret = mstring_new("/* unhandled expr */", "ee-def");
        break;
    }
    return ret;
}
