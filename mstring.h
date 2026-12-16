#ifndef MSTRING_INC
#define MSTRING_INC

#include "means.h"
#include <stddef.h>
#include <stdarg.h>


/*
* Means uses a struct mstring to store C string data. "size" is the size of the
* allocated buffer, including a '\0' at the end. Functions writing to data should
* never exceed size bytes.
*/

struct refhist {
	const char *who;
	struct refhist *prev;
};


struct mstring {
    char *data;      /* C string */
    int   len;       /* strlen(data); O(1) length */
    int   size;      /* allocated bytes, including the NUL */
	struct refhist *history;   /* newest first */
    int   refcount;
};


struct mstring *mstring_new(const char *s, const char *who);
struct mstring *mstring_incref(struct mstring *s, const char *who);
void            mstring_decref(struct mstring *s, const char *who);
void            mstring_free(struct mstring *m, const char *who);
const char     *mstring_cstr(const struct mstring *s);
int             mstring_len(const struct mstring *s);
struct mstring *mstring_split(struct mstring *m, int n);
struct mstring *mstring_rest(struct mstring *m, int n);
void            mstring_append(const char *extra, struct mstring *s );
void            mstring_append_fmt(const char *fmt, struct mstring *m,...);
void            mstring_insert(const char *extra, struct mstring *m );
int             mstring_find(const struct mstring *needle, const struct mstring *hay );
int             mstring_refcount(const struct mstring *m);
int             mstring_cmp(const struct mstring *a, const struct mstring *b);
char           *mstring_data(struct mstring *m);   /* non-const for the rare mutator */


#endif /* MSTRING_INC */
