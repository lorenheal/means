#include "emitc.h"
#include "exec.h"
#include "help.h"
#include "mstring.h"
#include "symtab.h"
#include <stdarg.h>
#include <stdio.h>

void print_value(struct value v) /* def */
{
    Value_Print(&v);
    putchar('\n');
}

struct mstring *emit_mstring_stmt_call(struct stmt *s);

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
    d_fprintf(0,outf,"#include \"value.h\"\n");   /* or whatever header defines struct value */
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
				case ST_ASSIGN: break;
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

struct mstring *emit_mstring_stmt_call(struct stmt *s) /* def */
{
    struct mstring *ret = mstring_new("print_value", "emsc");
    mstring_append("(", ret);

    struct argnode *a;
    int first = 1;
    for (a = stmt_args(s); a; a = argnode_next(a)) {
        if (!first) mstring_append(", ", ret);
        first = 0;
        /* for now emit a placeholder; later emit the real argument expression */
        mstring_append("/* arg */", ret);
    }

    mstring_append(");\n", ret);
    return ret;
}
