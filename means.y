%{
#include "symtab.h"
#include "ast.h"
#include "func.h"
#include "exec.h"
#include "help.h"
#include "means.tab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int yylineno;
void yyerror(const char *s);
extern int yylex(void);

struct scope *defining_scope;
struct stmt *cur_head;
%}
/*
* (not) %glr-parser
*/
%union {
    int               ival;
    float             fval;
    char             *sval;
    struct expr      *eptr;
    struct stmt      *sptr;
    struct stmt      *stmtl;
    struct argnode   *argl;
    struct param     *pinfo;
    struct func      *fptr;
	struct scope     *scope;
    int               type;
}

%token <ival>  NUMBER BOOLVAL
%token <fval>  DECIMAL
%token <sval>  IDENT WORD 

%destructor { free($$); } <sval>

%token THE THEN ARE IS CONJ LIKE IF WHILE ELSE TO MEANS DO DONE RETURN
%token AND PLUS MINUS TIMES OVER
%token LOGICAL_AND LOGICAL_OR EXCLUSIVE_OR
%token GREATER_THAN LESS_THAN EQUAL_TO UNEQUAL_TO AT_LEAST AT_MOST
%token QUANTITY END CONSTANT STAYS DOT
%token EMPTY 

%type <eptr>   expr primary call_expr arg 
%type <sptr>   statement assignment return_stmt if_stmt while_stmt call_stmt
%type <stmtl>  statement_list block opt_statement_list 
%type <argl>   expr_list arglist 
%type <pinfo>  paramlist param
%type <sptr>   funcdef
%type <ival>   const_or_not cmp_op
/* %type <sval>   */

%nonassoc THEN
%nonassoc ELSE
%left LOGICAL_OR LOGICAL_AND EXCLUSIVE_OR
%left EQUAL_TO UNEQUAL_TO GREATER_THAN LESS_THAN AT_LEAST AT_MOST
%left PLUS MINUS
%left TIMES OVER


%%

program
    : opt_statement_list
        { cur_head = $1; }
    ;

opt_statement_list
    : /* empty */                 { $$ = NULL; }
    | statement_list              { $$ = $1; }
    ;

statement_list
    : statement                   { $$ = $1; }
    | statement_list statement    { $$ = stmt_append_list($1, $2); }
    ;

/* Every form that has a natural terminator carries it.
   Compound forms (if/while/funcdef) do not add an extra DOT. */
statement
    : assignment DOT              { $$ = $1; }
    | return_stmt                 { $$ = $1; }
    | if_stmt                     { $$ = $1; }
    | while_stmt                  { $$ = $1; }
    | call_stmt   DOT             { $$ = $1; }
    | block DOT                   { $$ = stmt_block($1); }
    | funcdef                     { $$ = $1; }
    ;

const_or_not
    : /* empty */                 { $$ = 0; }
    | CONSTANT                    { $$ = 1; }
    ;

is_are
	: IS 
	| ARE 
	;

assignment
    : THE IDENT is_are const_or_not expr
        { $$ = stmt_assign($2, $5, $4, defining_scope); }
    | THE IDENT is_are const_or_not expr_list AND expr
        { $$ = stmt_assign($2, ev_list(arglist_append_tail(arglist_new($7), $5)), $4, defining_scope); }
    ;

return_stmt
    : RETURN expr DOT          { $$ = stmt_return(arglist_new($2)); }
    | RETURN expr_list DOT     { $$ = stmt_return($2); }
    ;

if_stmt
    : IF expr THEN statement
        { $$ = stmt_if($2, $4, NULL); }
    | IF expr THEN statement ELSE statement
        { $$ = stmt_if($2, $4, $6); }
    ;

while_stmt
    : WHILE expr block
        { $$ = stmt_while($2, $3); }
    | WHILE expr STAYS expr block
        { $$ = stmt_while(ev_binop(STAYS, $2, $4), $5); }
    ;

block
    : DO opt_statement_list DONE  { $$ = $2; }
    ;

funcdef
    : TO IDENT paramlist MEANS TO
        {
          $<scope>$ = defining_scope;          /* save */
          defining_scope = scope_new($2, defining_scope);
        }
      statement
        {
          struct scope *lex = defining_scope;
          defining_scope = $<scope>6;          /* restore */
          $$ = stmt_means($2, $3, $7, lex);
        }
    ;

param 
	: THE IDENT is_are primary
		{
		diagnose(DIAG_DEBUG, DBG_GRAMMAR, "yp1", yylineno, 0, "%s (default)", $2);
		$$ = param_from_decl($2, $4, 1, defining_scope);
		free_expr($4);
		}
	| THE IDENT is_are LIKE primary
		{
		diagnose(DIAG_DEBUG, DBG_GRAMMAR, "yp2", yylineno, 0,
				 "%s (required)", $2);
		$$ = param_from_decl($2, $5, 0, defining_scope);
		free_expr($5);
		}
	;

paramlist
    : /* empty */           { $$ = NULL; }
    | param                 { $$ = $1; }
    | paramlist AND param   { $$ = param_link($1, $3); }
    ;

primary
    : NUMBER                              { $$ = ev_number($1); }
    | DECIMAL                             { $$ = ev_decimal($1); }
    | WORD                                { $$ = ev_word($1); }
    | BOOLVAL                             { $$ = ev_bool($1); }
    | EMPTY                               { $$ = ev_list(NULL); }
	| THE IDENT                           { $$ = ev_var($2); }
    ;

arg
    : primary
    | call_expr
    | QUANTITY expr END QUANTITY  { $$ = $2; }
    ;

arglist
    : arg
        { $$ = arglist_new($1); }
    | arglist CONJ arg
        { $$ = arglist_append_tail(arglist_new($3), $1); }
    ;

/* statements: AND lists of general expressions; not nestable as arguments */
call_stmt
    : IDENT
        { $$ = stmt_call($1, NULL); }
    | IDENT expr_list
        { $$ = stmt_call($1, $2); }
    ;

/* expressions: VERB + CONJ list of simple things; nestable */
call_expr
    : IDENT
        { $$ = ev_call($1, NULL); }
    | IDENT arglist
        { $$ = ev_call($1, $2); }
    ;

/* AND separates general expressions */
expr_list
    : expr
        { $$ = arglist_new($1); }
    | expr_list AND expr
        { $$ = arglist_append_tail(arglist_new($3), $1); }
    ;

cmp_op
    : GREATER_THAN   { $$ = GREATER_THAN; }
    | LESS_THAN      { $$ = LESS_THAN; }
    | EQUAL_TO       { $$ = EQUAL_TO; }
    | UNEQUAL_TO     { $$ = UNEQUAL_TO; }
    | AT_LEAST       { $$ = AT_LEAST; }
    | AT_MOST        { $$ = AT_MOST; }
    ;

expr
    : call_expr
    | primary
    | expr PLUS expr          { $$ = ev_binop(PLUS, $1, $3); }
    | expr MINUS expr         { $$ = ev_binop(MINUS, $1, $3); }
    | expr TIMES expr         { $$ = ev_binop(TIMES, $1, $3); }
    | expr OVER expr          { $$ = ev_binop(OVER, $1, $3); }
    | expr LOGICAL_AND expr   { $$ = ev_binop(LOGICAL_AND, $1, $3); }
    | expr LOGICAL_OR expr    { $$ = ev_binop(LOGICAL_OR, $1, $3); }
    | expr EXCLUSIVE_OR expr  { $$ = ev_binop(EXCLUSIVE_OR, $1, $3); }
    | expr IS cmp_op expr     %prec GREATER_THAN  { $$ = ev_binop($3, $1, $4); }
    | QUANTITY expr END QUANTITY  { $$ = $2; }
    ;
%%

void yyerror(const char *s)
{
    diagnose(DIAG_ERROR, DBG_GRAMMAR,"yye", yylineno, 0, "%s", s);
}
