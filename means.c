#include "means.h"
#include "symtab.h"
#include "ast.h"
#include "exec.h"
#include "emitc.h"
#include "params.h"
#include "builtins.h"
#include "means.tab.h"
#include "help.h"

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>

extern FILE *yyin;
extern int yylineno;
void yyerror(const char *s);
extern int yylex(void);
int yylex_destroy(void);

extern struct stmt *cur_head;

unsigned int debug_mask = 0;

extern struct scope *defining_scope;
char *Compile_Prefix = "m_";


static const Option OptTable[] =
	{
		{ "W", "",             "suppress multi-return warning" },
		{ "f", "filename",     "Input file" },
		{ "d", "xxx",          "debug mask" },
		{ "e", "[target]",     "emit: i interpret, c C" },
		{ "h", "",             "Show help" },
		{ "o", "outfile",      "Output file" },
		{ "c", "",             "Compile only (do not link)" },
		{ "S", "",             "Emit assembly" },
		{ "E", "",             "Dump AST" },
		{ "g", "",             "Generate debug info" },
		{ "O", "level",        "Optimisation level" },
		{ "P", "prefix",       "Prefix for function names" },
		{ "I", "dir",          "Add include path" },
		{ "L", "dir",          "Add library path" },
		{ "l", "lib",          "Link with library" },
		{ "D", "name[=value]", "Define constant" },
		{ "v", "",             "Verbose" },
		{ "target", "triple",  "Target triple" },
		{ NULL, NULL, NULL }
	};

int main(int argc, char *argv[])
	{
	FILE *outf = stdout;
	char *lang = "c";
	char *optstring = buildOptString(OptTable);
	char *outfile = NULL;
	char *prefix = NULL;
	int opt;
	int emit = 0;

	diagnose(DIAG_DEBUG, DBG_EXEC,"m", 0, 0,
	         "ST_CALL=%d ST_RETURN=%d ST_BLOCK=%d\n",
	         ST_CALL, ST_RETURN, ST_BLOCK);
	diagnose(DIAG_DEBUG, DBG_GETOPT, "m", 0, 0, "optstring: %s\n", optstring);

	while ((opt = getopt(argc, argv, optstring)) != -1)
		{
		switch (opt)
			{
			case 'W':
				/* warn_multi_return = 0; -- later */
				break;
			case 'f':
				yyin = fopen(optarg, "r");
				if (!yyin)
					{
					diagnose(DIAG_ERROR, DBG_STDIO, "m", 0, 0,
					         "cannot open %s", optarg);
					return 1;
					}
				break;
			case 'd':
				debug_mask = setdebug(optarg);
				break;
			case 'o':
				outfile = optarg;
				break;
			case 'P':
				prefix = strdup(optarg);
				Compile_Prefix = prefix;
				break;
			case 'h':
				nhelp(argv[0], OptTable);
				return 0;
			case 'e': emit = 1; set_emitting(emit); lang = optarg; /* just C for now */
				break;
			default:
				nhelp(argv[0], OptTable);
				return 1;
			}
		}

	if (outfile)
		{
		if ((access(outfile, F_OK) == 0) && (access(outfile, W_OK) != 0))
			{
			diagnose(DIAG_FATAL, DBG_STDIO,"main", 0, 0,
			         "no write access to %s", outfile);
			 /* exits */
			}
		}

	if (argc > optind && !yyin)
		{
		yyin = fopen(argv[optind], "r");
		if (!yyin)
			{
			diagnose(DIAG_ERROR, DBG_STDIO,"m", 0, 0,
			         "cannot open %s", argv[optind]);
			return 1;
			}
		}
	if (!yyin)
		yyin = stdin;

	global_scope = scope_new("global", NULL);
	defining_scope = global_scope;
	register_builtins(global_scope);

	int rc = yyparse();
	if (rc || error_count)
		return 1;
	struct stmt *top = cur_head;   /* or whatever holds the top-level list */
	diagnose(DIAG_DEBUG, DBG_EXEC, "m", 0, 0,
         "emit=%d lang=%s\n", emit, lang ? lang : "(null)");
	
	if(emit && lang && (*lang == 'c'))
		{
		char *compiler_output = emitc(cur_head, global_scope);
		if(compiler_output)
			{
			outf = fopen(outfile, "w"); 
			if(outf) 
				{
				fwrite(compiler_output, strlen(compiler_output), 1,  outf );
				fclose(outf);
				}
			free(compiler_output);
			}
		}
	else
		exec_stmts(cur_head, global_scope);

	if (yyin != stdin)
		fclose(yyin);
	free_stmts(top);               /* then release it */
	for (struct sym *sym = global_scope->syms; sym; sym = sym->next)
		if (sym->func) 
			func_free(sym->func);
	scope_free(global_scope);
	yylex_destroy();
	if(prefix) free(prefix);
	if(optstring) free(optstring);
	return error_count ? 1 : 0;
	}
