#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "ast.h"
#include "func.h"
#include "call.h"
#include "help.h"

extern int yylineno;

struct etypename etypenames[] =
	{
	{EV_NUM, "EV_NUM"},
	{EV_WORD,"EV_WORD"},
	{EV_BOOL, "EV_BOOL"},
	{EV_LIST, "EV_LIST"},
	{EV_VAR,"EV_VAR"},
	{EV_BINOP,"EV_BINOP"},
	{EV_CALL,"EV_CALL"}
	};

enum vtype
etype_vtype(struct expr *e, struct scope *scope)
	{
	enum vtype ret = T_UNTYPED;
	if (e)
		{
		switch (e->etype)
			{
			case EV_NUM:
				ret = (e->val.vtype == T_DECIMAL) ? T_DECIMAL : T_NUMBER;
				break;
			case EV_BOOL:  ret = T_BOOL;  break;
			case EV_WORD:  ret = T_WORD;  break;
			case EV_LIST:  ret = T_LIST;  break;
			case EV_VAR:
				{
				struct sym *s = scope ? sym_find(e->name, scope) : NULL;
				ret = s ? Value_Type(s->val) : T_UNTYPED;
				}
				break;
			case EV_CALL:
				{
				struct callable *c = old_find_callable(e->name,  e->args, scope);
				if (c && c->user)
					ret = func_result_type(c->user);   /* add this, or default */
				if (!ret || ret == T_UNTYPED)
					ret = T_NUMBER;                    /* temporary fallback */
				if (c) callable_free(c);
				}
				break;
			case EV_BINOP:
				{
				enum vtype lt = etype_vtype(e->left,  scope);
				enum vtype rt = etype_vtype(e->right, scope);
				ret = (lt == T_DECIMAL || rt == T_DECIMAL)
				      ? T_DECIMAL : T_NUMBER;
				}
				break;
			case EV_UNDEF:
			default:
				ret = T_UNTYPED;
				break;
			}
		}
	return ret;
	}

static struct stmt *
stmt_new(enum stype st) /* def */
	{
	struct stmt *s = calloc(1, sizeof *s);
	if (!s)
		{
		diagnose(DIAG_FATAL, DBG_AST, "sn", yylineno, 0, "out of memory");
		/* never reached */
		}
	s->stype = st;
	s->line = yylineno;
	return s;
	}

struct expr *
expr_new(enum etype et) /* def */
	{
	struct expr *e = calloc(1, sizeof *e);
	if (!e)
		{
		diagnose(DIAG_FATAL, DBG_AST, "en", yylineno, 0, "out of memory");
		/* never reached */
		}
	e->etype = et;
	e->line = yylineno;
	return e;
	}

struct stmt *
stmt_append_list(struct stmt *list, struct stmt *s) /* def */
	{
	if (!s)
		return list;
	if (!list)
		return s;
	struct stmt *t = list;
	while (t->next)
		t = t->next;
	t->next = s;
	return list;
	}

struct stmt *
stmt_block(struct stmt *body) /* def */
	{
	struct stmt *s = stmt_new(ST_BLOCK);
	s->body = body;
	return s;
	}

struct stmt *
stmt_assign(char *name, struct expr *expr, int is_const, struct scope *scope) /* def */
	{
	struct stmt *s = stmt_new(ST_ASSIGN);
	s->name = name;
	s->expr = expr;
	s->is_const = is_const;
    if (scope)
        sym_find_in_scope_or_create(name, Value_Empty(), scope);
	return s;
	}

struct stmt *
stmt_means(const char *name, struct param *params, /* def */
           struct stmt *body, struct scope *lex)
	{
    struct func *f = func_define(name, params, body, lex);
    struct stmt *s = stmt_new(ST_MEANS);
    s->func = f;
    return s;
	}

struct stmt *
stmt_return(struct argnode *args) /* def */
	{
	struct stmt *s = stmt_new(ST_RETURN);
	s->args = args;
	return s;
	}

struct stmt *
stmt_if(struct expr *cond, struct stmt *thenb, struct stmt *elseb) /* def */
	{
	struct stmt *s = stmt_new(ST_IF);
	s->expr = cond;
	s->body = thenb;
	s->else_body = elseb;
	return s;
	}

struct stmt *
stmt_while(struct expr *cond, struct stmt *body) /* def */
	{
	struct stmt *s = stmt_new(ST_WHILE);
	s->expr = cond;
	s->body = body;
	return s;
	}

struct stmt *
stmt_call(char *name, struct argnode *args) /* def */
	{
	struct stmt *s = stmt_new(ST_CALL);
	s->name = name;
	s->args = args;
	return s;
	}

struct argnode *pack_if_multi(struct argnode *args) /* def */
	{
	struct argnode *ret = args;
	int n = 0;
	for (struct argnode *a = args; a; a = argnode_next(a)) /* doesn't alter args */
		n++;
	if (n > 1)
		ret = arglist_new(ev_list(args));
	return ret;
	}

struct expr *
ev_binop(int op, struct expr *left, struct expr *right) /* def */
	{
	struct expr *e = expr_new(EV_BINOP);
	e->op = op;
	e->left = left;
	e->right = right;
	return e;
	}

struct expr *
ev_number(int ival) /* def */
	{
	struct expr *e = expr_new(EV_NUM);
	e->val = Value_Number(ival);
	return e;
	}

struct expr *
ev_decimal(float fval) /* def */
	{
	struct expr *e = expr_new(EV_NUM);
	e->val = Value_Decimal(fval);
	return e;
	}

struct expr *
ev_word(char *lexs) /* def */
	{
	struct expr *e = expr_new(EV_WORD);
	e->val = Value_Word(lexs);
	return e;
	}

struct expr *
ev_bool(int b) /* def */
	{
	struct expr *e = expr_new(EV_BOOL);
	e->val = Value_Bool(b);
	return e;
	}

struct expr *ev_list(struct argnode *nodes) /* def */
	{
	struct expr *e = expr_new(EV_LIST);   /* new etype */
	e->args = nodes;                      /* reuse the existing argnode chain */
	return e;
	}

struct expr *
ev_var(char *name) /* def */
	{
	struct expr *e = expr_new(EV_VAR);
	e->name = name;
	return e;
	}

struct expr *
ev_call(char *name, struct argnode *args) /* def */
	{
	struct expr *e = expr_new(EV_CALL);
	e->name = name;
	e->args = args;
	return e;
	}

struct argnode *expr_args(const struct expr *e)
	{
	return(e ? e->args : NULL); 
	}

struct value expr_value(const struct expr *e)
	{
	return(e ? e->val : Value_Empty()); 
	}

char *expr_name(const struct expr *e)
	{
	return(e ? e->name : NULL); 
	}

enum etype expr_type(const struct expr *e)
	{
	return(e ? e->etype : EV_UNDEF); 
	}

int expr_op(const struct expr *e)
	{
	return(e ? e->op : 0 ); 
	}
	

/* for tree walking */
/* in ast.c — one-liners */
struct expr *expr_left(const struct expr *e) /* def */
	{
	return e ? e->left  : NULL;
	}
struct expr *expr_right(const struct expr *e) /* def */
	{
	return e ? e->right : NULL;
	}
struct stmt *stmt_body(const struct stmt *s) /* def */
	{
	return s ? s->body  : NULL;
	}
struct stmt *stmt_else(const struct stmt *s) /* def */
	{
	return s ? s->else_body : NULL;
	}
struct stmt *stmt_next(const struct stmt *s) /* def */
	{
	return s ? s->next  : NULL;
	}
enum stype stmt_type(const struct stmt *s) /* def */
	{
	return s ? s->stype  : ST_UNDEF;  /* FIXME error */
	}
char *stmt_name(const struct stmt *s) /* def */
	{
	return s ? s->name  : NULL;
	}
struct func *stmt_func(const struct stmt *s) /* def */
	{
	return s ? s->func : NULL;
	}
struct argnode *stmt_args(const struct stmt *s) /* def */
	{
	return s ? s->args  : NULL;
	}
struct expr *stmt_expr(const struct stmt *s) /* def */
	{
	return s ? s->expr  : NULL;
	}
int stmt_line(const struct stmt *s) /* def */
	{
	return s ? s->line  : 0;
	}
int stmt_is_const(const struct stmt *s) /* def */
	{
	return s ? s->is_const  : 0;
	}

void
free_expr(struct expr *e) /* def */
	{
	if (!e) return;   /* WARN: args chain not freed */
	free_expr(expr_left(e));
	free_expr(expr_right(e));
	/* free args list if present */
	Value_Free(e->val, e->name?e->name:"free_expr");
	free(e->name);
	free(e);
	}

/*
 free_stmts():

* Each case frees only what that statement owns. The common free(s) 
* and the advance to next sit outside the switch so every statement 
* is released exactly once.
*/
void free_stmts(struct stmt *s) /* def */
{
    while (s) {
        struct stmt *next = s->next;

        switch (stmt_type(s)) {
        case ST_CALL:
        case ST_RETURN:
            arglist_free(stmt_args(s));
            break;

        case ST_IF:
            free_stmts(stmt_body(s));
            free_stmts(stmt_else(s));
            free_expr(stmt_expr(s));
            break;

        case ST_WHILE:
            free_stmts(stmt_body(s));
            free_expr(stmt_expr(s));
            break;

        case ST_BLOCK:
            free_stmts(stmt_body(s));
            break;

        case ST_ASSIGN:
            free_expr(stmt_expr(s));
            free(s->name);
            break;
        case ST_UNDEF:
        default:
            break;
        }

        free(s);
        s = next;
    }
}

void
print_expr(struct expr *e) /* def */
	{
	if(NULL != e)
		{
		printf("(");
		switch (e->etype)
			{
			case EV_NUM:
			case EV_WORD:
			case EV_BOOL:
				Value_Print(&e->val);
				break;
			case EV_VAR:
				printf("%s", e->name ? e->name : "?");
				break;
			case EV_BINOP:
				print_expr(expr_left(e));
				printf(" %d ", e->op);          /* or a name for the op */
				print_expr(expr_right(e));
				break;
			case EV_CALL:
				printf("%s", e->name ? e->name : "?");
				/* walk e->args if you have an arg printer */
				break;
			default:
				printf("?");
				break;
			}
		}
	printf(")");
	}

void
print_stmts(struct stmt *s) /* def */
	{
	while (s)
		{
		struct stmt *next = stmt_next(s);
		printf("[");
		switch (s->stype)
			{
			case ST_ASSIGN:
				printf("assign %s = ", s->name ? s->name : "?");
				print_expr(s->expr);
				break;
			/* case ST_PRINT:
			    printf("print ");
			    print_expr(s->expr);
			    break;*/
			case ST_RETURN:
				printf("return ");
				print_expr(s->expr);
				break;
			case ST_IF:
				printf("if ");
				print_expr(s->expr);
				printf(" then ");
				print_stmts(stmt_body(s));
				if (stmt_else(s))
					{
					printf(" else ");
					print_stmts(stmt_else(s));
					}
				break;
			case ST_WHILE:
				printf("while ");
				print_expr(s->expr);
				printf(" ");
				print_stmts(stmt_body(s));
				break;
			case ST_CALL:
				printf("call %s", s->name ? s->name : "?");
				break;
			case ST_BLOCK:
				printf("block ");
				print_stmts(stmt_body(s));
				break;
			default:
				printf("stmt %d", s->stype);
				break;
			}
		printf("]\n");
		s = next;
		}
	}
