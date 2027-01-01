#include "symtab.h"
#include "help.h"
#include "mstring.h"
#include "emitc.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern char *Compile_Prefix;

struct scope *global_scope = NULL;

static struct sym *sym_new(void);

struct scope *
scope_new(const char *name, struct scope *outer) /* def */
	{
	if(!name)
		{
		diagnose(DIAG_FATAL, DBG_SYMTAB,"scn", 0, 0, "scope needs a name");
		}	
	struct scope *s = calloc(1, sizeof *s);
	if (!s)
		{
		diagnose(DIAG_FATAL, DBG_SYMTAB,"scn", 0, 0, "out of memory");
		}
	s->name = strdup((char *) name);
	s->emit_prefixx = NULL;
	s->outer = outer;
	s->activation = NULL;
	return s;
	}

void dump_chain(const char *where, struct scope *s, int depth)
	{
	FILE*out = stdout;
	struct sym *sym;
	for (; s; s = s->outer, depth++)
		{
		int n = 6;
		fprintf(out, "%s:%*s %s (%p)", where, depth * 2, "",
		        (s->name ? s->name : "?"),  (void *)s);
		if (s->activation)
			fprintf(out, "  act=%s (%p)",
			        s->activation->name ? s->activation->name : "?",
			        (void *)s->activation);
		for(sym = s->syms; sym && n > 0; sym=sym->next,n--) /* just print n syms */
			{
			char buf[24];
			struct value v = sym_value(sym);
			fprintf(out, "%s:%d", value_fmt(buf,24,v), sym_is_allocated(sym));
			}
		fputc('\n', out);
		}
	}

struct sym *scope_syms(struct scope *scope)
	{
	return (scope ? scope->syms : NULL);
	}

struct scope *scope_activation(struct scope *scope)
	{
	return (scope ? scope->activation : NULL);
	}

struct scope *scope_set_activation(struct scope *act, struct scope *scope)
	{
	if(scope)
		scope->activation = act; /* it's ok for act to be NULL */
	else
		diagnose(DIAG_ERROR, DBG_SYMTAB, "ssa", 0,0, "NULL scope");
	return(act);	
	}

struct scope *scope_outer(struct scope *scope)
	{
	return (scope ? scope->outer : NULL);
	}

/* 
* insert a symbol into a scope. The scope owns it.
*/
struct sym *
scope_insert(const char *name, struct scope *scope) /* def */
	{
	struct sym *sym = NULL;
    if (scope && name) 
		{
		struct mstring *m;
		sym = sym_new();
		sym->name = strdup(name);
		m = emit_id_for_var(name, scope);
		sym->emit_name = strdup(mstring_cstr(m));
		mstring_free(m, "si");
		sym->next = scope->syms;   /* scope now owns it */
		sym->scope = scope;   /* scope now owns it */
		scope->syms = sym;
		}
	diagnose(DIAG_DEBUG, DBG_SYMTAB,"si",0,0,"%s [%s] %p", name, sym->emit_name, scope);
	if((sym->scope) == ((struct scope *) -1))
		diagnose(DIAG_ERROR, DBG_SYMTAB,"si",0,0,"%s [%s] %p", name, sym->emit_name, scope);
	return(sym);
	}


void scope_free(struct scope *s)
{
    if (s) {
     /*    fprintf(stderr, "scope_free %p name=%p", (void *)s, (void *)s->name); 
     *   if (s->name)
     *       fprintf(stderr, " '%s'", s->name);
     *   fprintf(stderr, "\n");
	 */
        free(s->name);
        free(s->emit_prefixx);
        sym_free(s->syms);
        free(s);
    }
}

char *sym_emit_name(const struct sym *sym)
	{
	char *ret = NULL;
	if(sym)
		ret = sym->emit_name;	
	else
		diagnose(DIAG_ERROR,DBG_SYMTAB,"sen",0,0,"Null symbol");
	return(ret);	
	}

static void accumulate(struct scope *s, struct mstring *acc)
    {
    if (!s ) return;
    accumulate(s->outer, acc);               /* walk to global first */
    if (s->name)
        {                                    /* only function scopes contribute */
        if (mstring_len(acc))
            mstring_append("_", acc);
        mstring_append(s->name, acc);
        }
    }

struct mstring *scope_emit_prefix(struct scope *s) /* def */ /* probably goes in symtab.c */
	{
	struct mstring *ret = NULL;
	if(s)
		{
		if (!s->emit_prefixx) 
			{
			struct mstring *t = full_emit_prefix(s);
			s->emit_prefixx = strdup((char *) mstring_cstr(t));
			mstring_free(t, "sep");
			}
		}
	else
		diagnose(DIAG_FATAL,DBG_EMIT,"sep",0,0,"Null scope");
    ret = mstring_new(s->emit_prefixx,"sep"); /* caller frees fresh copy */
	return(ret);
	}

struct mstring *full_emit_prefix(struct scope *s) /* def */
{
    struct mstring *acc = mstring_new(Compile_Prefix, "fep");
    /* start at the outer scope so the function’s own emit_name is omitted */
    accumulate(s ? s->outer : NULL, acc);
    mstring_append("_", acc);
    return acc;
}


static struct sym *sym_new(void) /* def */
	{
	struct sym *sym = calloc(1, sizeof *sym);
	if (!sym)
		{
		diagnose(DIAG_FATAL, DBG_SYMTAB,"syn", 0, 0, "out of memory");
		}
	sym_mark_unallocated(sym);	
	sym->scope = (struct scope *) -1; /* poison value; scope_insert resets */
	return(sym);
	}

void sym_free(struct sym *sym) /* def */
	{
	if(sym)
		{
		if(sym->name) free(sym->name);		
		Value_Free(sym->val, "sym_free");
		if(sym->next) sym_free(sym->next);		
        free(sym->emit_name);
		free(sym);
		}
	}

struct sym *sym_next(struct sym *sym)
	{
	struct sym *ret = NULL;
	if(sym) 
		ret = sym->next;
	return(ret);
	}

enum vtype  sym_value_type(const struct sym *s)
	{ 
	enum vtype ret = T_UNTYPED;
	if(s)
		{
		ret = s->vtype;
		}
	return ret;
	}

void sym_set_value_type(enum vtype t, struct sym *s)
	{ 
	if(s) 
		s->vtype = t; 
	else
		diagnose(DIAG_ERROR, DBG_SYMTAB, "ssvt", 0,0, "set value type %d of null symbol", (int) t);
	if(s->vtype != s->val.vtype)
		diagnose(DIAG_DEBUG, DBG_SYMTAB, "ssvt", 0,0, "%s->vtype '%s' != %s->val.vtype '%s'", 
				s->name, Value_TypeName(s->vtype), s->name, Value_TypeName(s->val.vtype));
	}

void sym_and_value_set_vtype(enum vtype vt, struct sym *sym) 
	{
	if(sym)
		{
		sym->vtype = vt;
		sym->val.vtype = vt;
		}
	if (vt != sym->val.vtype)
		diagnose(DIAG_WARNING,DBG_SYMTAB,"ssv",0,0,"sym vtype %d sym->val.type %d",
			vt, sym->val.vtype);
	}

struct value sym_value(const struct sym *s) /* def */
	{
	struct value ret = Value_Empty();
	if(s != NULL)
		ret = s->val;
	else
		diagnose(DIAG_DEBUG,DBG_SYMTAB,"sv",0,0,"NULL sym in sym_value");
	return ret;
	}
	
void sym_set_value(struct value v, struct sym *s)   /* no find, no create, no constant check */
	{ 
	if(s) 
		s->val = v; 
	else
		diagnose(DIAG_ERROR, DBG_SYMTAB, "ssv", 0,0, "sym set value null symbol");
	}	

void
sym_define_function(const char *name, struct func *f, struct scope *scope) /* def */
	{
	diagnose(DIAG_DEBUG, (DBG_SYMTAB & DBG_VERBOSE),"sdf1", 0, 0, "sym_define_function(%s, %p, %p)",
	         name ? name : "(null)", (void *)f, (void *)scope);
	if (!scope || !name || !f)  /* ERROR: null args — diagnose */
		return;
	diagnose(DIAG_DEBUG, (DBG_SYMTAB & DBG_VERBOSE),"sdf2", 0, 0, "defining %s in scope %p (%s)",
	         name, (void *)scope, scope->name ? scope->name : "?");
	struct sym *existing = sym_find_in_scope(name, scope);
	if (existing && existing->vtype == T_FUNC)
		{
		/* prepend to the overload list */
		f->next_overload = existing->func;
		existing->func = f;
		}
	else
		{
		struct sym *sym = scope_insert(name, scope);
		sym_set_value_type(T_FUNC, sym); /* just sym->vtype, not sym->val.vtype */
		sym->func = f;
		struct mstring *m = emit_id_for_func(f);
		if(sym->emit_name) free(sym->emit_name);
		sym->emit_name = strdup(mstring_cstr(m));
		mstring_free(m, "sdf");
		}
	}


struct sym *
sym_find_in_scope(const char *name, struct scope *scope) /* def */
	{
	struct sym *s = NULL;
	/**/
	if(scope && name)
		{
		for (s = scope->syms; s; s = s->next)
			{
			if (s->scope != scope)
				{
				diagnose(DIAG_ERROR,DBG_SYMTAB,"sfis",0,0,"stray sym %s:%p in %s:%p ",
					 s->name, (void *)s->scope,
					 scope? scope->name:"(null)", (void *)scope);
				}
			diagnose(DIAG_DEBUG,DBG_SYMTAB&DBG_VERBOSE,"sfis",0,0,"[{%s, %s, %p}]",
				 name ? name : "(null)", s->name, (void *)scope);
			if (strcmp(s->name, name) == 0)
				break;
			}
		}
	return s;
	}

struct sym *
sym_find(const char *name, struct scope *scope)
{
    struct sym *sym = NULL;
    if (name)
    {
        for (; scope; scope = scope->outer)
        {
            diagnose(DIAG_DEBUG, DBG_SYMTAB, "sf", 0, 0,
                     "seek '%s' in '%s' (%p) act=%p",
                     name, scope->name ? scope->name : "?",
                     (void *)scope,
                     (void *)scope->activation);
            if (scope->activation)
            {
                sym = sym_find_in_scope(name, scope->activation);
                if (sym)
                {
                    diagnose(DIAG_DEBUG, DBG_SYMTAB, "sf-hit", 0, 0,
                             "found '%s' emit_name='%s'",
                             name, sym_emit_name(sym) ? sym_emit_name(sym) : "(null)");
                    break;
                }
            }
            sym = sym_find_in_scope(name, scope);
            if (sym)
            {
                diagnose(DIAG_DEBUG, DBG_SYMTAB, "sf-hit", 0, 0,
                         "found '%s' emit_name='%s'",
                         name, sym_emit_name(sym) ? sym_emit_name(sym) : "(null)");
                break;
            }
            /* show what is actually in this scope */
            for (struct sym *s = scope->syms; s; s = s->next)
                diagnose(DIAG_DEBUG, DBG_SYMTAB, "sf-sym", 0, 0,
                         "  '%s' emit_name='%s'",
                         s->name, sym_emit_name(s) ? sym_emit_name(s) : "(null)");
        }
    }
    return sym;
}

struct sym *
osym_find(const char *name, struct scope *scope) /* def */
	{
	struct sym *sym = NULL;
	/**/
	if(name)
		{
		for (; scope; scope = scope->outer)
			{
			diagnose(DIAG_DEBUG, DBG_SYMTAB, "sf", 0, 0,
                     "seek '%s' in '%s' (%p) act=%p",
                     name, scope->name ? scope->name : "?",
                     (void *)scope,
                     (void *)scope->activation);
			if(scope->activation) 
				{
				sym = sym_find_in_scope(name, scope->activation);
				if (sym)
					break;
				}
			sym = sym_find_in_scope(name, scope);
			if (sym)
				break;
			}
		}
	return sym;
	}

struct func *
sym_find_function(const char *name, struct scope *scope) /* def */
	{
	struct func *ret = NULL;
	struct sym *s = sym_find(name, scope);
	/**/
	diagnose(DIAG_DEBUG, (DBG_SYMTAB & DBG_VERBOSE),"sff", 0, 0,
	         "find %s in %p -> %p", name, (void *)scope, (void *)s);
	if (sym_value_type(s) == T_FUNC)
		ret = s->func;
	return ret;
	}

void
sym_find_in_scope_or_create(const char *name, struct value v, struct scope *scope) /* def */
	{
	struct sym *s = sym_find_in_scope(name, scope);
	diagnose(DIAG_DEBUG, DBG_SYMTAB, "sfisoc", 0, 0,
		         "set %s type %d found sym %p", name, (int) Value_Type(v), (void *) s);
	if (!s)
		{
		s = scope_insert(name, scope);
		}
	if (s && Value_IsConstant(&(s->val)))
		{
		diagnose(DIAG_ERROR, DBG_SYMTAB, "sfisoc", 0, 0,
		       "cannot assign to constant '%s'", name);
		}
	else if(s)
		{
		Value_Free(s->val, "sym_set_value");
		s->val = Value_Copy(v);
		s->vtype = Value_Type(v);
		}
	else
		{
		diagnose(DIAG_ERROR, DBG_SYMTAB, "sfisoc", 0, 0,
		       "failed to insert [%s] into %p", name, scope);
		}
	}

struct value sym_get_value(char *name, struct scope *scope) /* def */
	{
	struct value ret = Value_Empty();
	struct sym *s = NULL;
	if (name)
		{
		s = sym_find_in_scope(name, scope);
		}
	if(s)
		{
		ret = sym_value(s);
		}
	return (ret);
	}

void sym_mark_unallocated(struct sym *s)
	{
	if (s) s->gen.declared = 0;
	}

void sym_mark_allocated(struct sym *s, int id)
	{
	if (s) s->gen.declared = id;   /* C: 1; LLVM: alloca id; asm: stack slot */
	}

int sym_is_allocated(const struct sym *s)
	{
	return s && s->gen.declared;   /* non-zero means already allocated */
	}
