#ifndef SYMTAB_H
#define SYMTAB_H


#include "mstring.h"
#include "means.h"
#include "value.h"   /* enum vtype */
#include "params.h"   /* enum vtype */
#include "func.h"      /* struct func, struct expr, struct stmt */

struct scope;	

struct sym
	{
	char        *name;
	char        *emit_name;
	enum vtype   vtype;
	struct value val;
	struct func *func;        /* non-NULL when this symbol is a verb */
	union {                /* allocation flag/id*/
        int declared;      /* C just 0/1 */
        int alloca_id;    /* LLVM IR int id*/
        int stack_slot;   /* assembly */
    } gen;
	struct scope *scope;	
	struct sym  *next;
	};

struct scope
	{
	char         *name;        /* debugging only */
	char         *emit_snname;   /* appended to nested function/variable names in emitter */
	char         *emit_prefixx; /* cached name found by scope_emit_prefix in emitter */
	struct sym   *syms;        /* symbol table */
	struct scope *activation;  /* runtime; set while this scope's function runs */
	struct scope *outer;       /* enclosing scope, null at global  */
	};

void dump_chain(const char *where, struct scope *s, int depth);
extern struct scope *global_scope;


struct mstring *scope_emit_prefix(struct scope *s);
struct mstring *full_emit_prefix(struct scope *s);

struct scope *scope_new(const char *name, struct scope *outer);
struct sym *scope_syms(struct scope *scope);
struct scope *scope_activation(struct scope *scope);
struct scope *scope_set_activation(struct scope *act, struct scope *scope);
struct scope *scope_outer(struct scope *scope);
void          scope_free(struct scope *s);
struct sym  *scope_insert(const char *name, struct scope *scope);

enum vtype  sym_value_type(const struct sym *s);
void        sym_set_value_type(enum vtype t, struct sym *s);
void        sym_set_value(struct value v,struct sym *s);  /* no find, no create, no constant check */
struct value sym_value(const struct sym *s);

struct sym *sym_next(struct sym *sym);

struct sym   *sym_find_in_scope(const char *name, struct scope *scope);
struct sym   *sym_find(const char *name, struct scope *scope);
struct sym   *sym_lookup_or_create(const char *name, struct scope *scope);
void          sym_find_in_scope_or_create(const char *name, struct value v, struct scope *scope);
char *sym_emit_name(const struct sym *sym);

/* manage allocated union */
void sym_mark_unallocated(struct sym *s);   /* called from sym_new */
void sym_mark_allocated(struct sym *s, int id);     /* C: just sets the flag to 1 */
int  sym_is_allocated(const struct sym *s);
void          sym_free(struct sym *sym);

/* #define sym_get_value(N,S) (sym_value(sym_find_in_scope((N),(S)))) */
struct value sym_get_value(char *name, struct scope *scope);

void          sym_define_function(const char *name, struct func *f, struct scope *scope);
struct func  *sym_find_function(const char *name, struct scope *scope);

void sym_and_value_set_vtype (enum vtype vt, struct sym *sym);

#endif /* SYMTAB_H */
