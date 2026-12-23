#ifndef VALUE_H
#define VALUE_H

#include "means.h"
#include <stddef.h>
#include <stdbool.h>

enum vtype 
	{
	T_UNTYPED,
	T_EMPTY,
	T_NUMBER, 
	T_DECIMAL, 
	T_BOOL,
	T_WORD,
	T_LIST,
	T_FUNC,
	T_ANY=100
	};

struct vtypename { enum vtype vtype; char *name; };

struct list;          /* defined later */
struct func;          /* defined later */
struct mstring;          /* defined later */

struct value
	{
	enum vtype      vtype;
	long            ival;
	double          fval;
	struct mstring *mval;     /* owned C string when type == T_WORD */
	struct list    *lval;     /* owned when type == T_LIST */
	struct func    *fnval;     
	int             is_const; /* constants can only be assigned to once  */
	int             initialized; /* Almost always 1; 0 for type but unassigned arguments */
	};

char * value_fmt(char *buf, size_t n, struct value v);

/* emitter dependencies */
void print_value(struct value v);

/**/
int  Value_IsInit(struct value v);          /* 1 if the value may be used */
int Value_IsConstant(const struct value *v); 
void Value_Set_Constant(struct value *v); 

#define Value_Empty() ((struct value ){ .vtype = T_EMPTY, .initialized = 1 })

struct value Value_Init(struct value v, int init);   /* uninitialized = 0, initialized = 1 */
struct value Value_Uninit(struct value v);  /* makes v uninitialized  */
/* struct value Value_Empty(void); */
struct value Value_True(void);
struct value Value_False(void);
struct value Value_Copy(struct value v);          /* returns an owned copy */
void         Value_Free(struct value v, const char *who);          /* free owned copy with this */
int         Value_Print(const struct value *v);   /* number of items printed */
struct value Value_EmptyType(enum vtype t);
/**/
/* the Value_As* functions pull out a type from the Value abstraction */
const char * Value_AsCStr(struct value v);
double       Value_AsDecimal(struct value v);
long         Value_AsNumber(struct value v);
bool         Value_AsBool(struct value v);
struct func *Value_AsFunc(struct value v);
struct list *Value_AsList(struct value v);
struct mstring *Value_AsWord(struct value v);
/**/
/* Value_Type and Value_Is* just return enum or bool values */
int          Value_Equal(struct value a, struct value b); 
enum vtype   Value_Type(struct value v);        /*  */
const char * Value_TypeName(enum vtype t);        /*  */
int          Value_IsDecimal(struct value v);
int          Value_IsEmpty(struct value v);
int          Value_IsTrue(struct value v);
int          Value_IsList(const struct value v);
int          Value_IsNumber(struct value v);
int          Value_IsWord(struct value v);
/**/
struct value Value_Bool(int b);
struct value Value_Decimal(double n);
struct value Value_Number(long n);
struct value Value_Word(const char *s);
struct value Value_List(struct list *lst);
struct value Value_Func(struct func *f);
/**/

double as_double(struct value v);
enum vtype result_type(struct value a, struct value b);
struct value Value_Greater(struct value a, struct value b);
struct value Value_Less(struct value a, struct value b);
struct value Value_AtLeast(struct value a, struct value b);
struct value Value_AtMost(struct value a, struct value b);
struct value Emit_Value_Equal(struct value a, struct value b);
struct value Value_Unequal(struct value a, struct value b);
struct value Value_Sub(struct value a, struct value b);
struct value Value_Plus(struct value a, struct value b);
struct value Value_Times(struct value a, struct value b);
struct value Value_Over(struct value a, struct value b);
struct value Value_Xor(struct value a, struct value b);
struct value Value_Or(struct value a, struct value b);
struct value Value_And(struct value a, struct value b);

#endif /* VALUE_H */
