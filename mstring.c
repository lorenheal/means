#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mstring.h"
#include "help.h"

/*
* Means uses a struct mstring to store C string data. "size" is the size of the
* allocated buffer, including a '\0' at the end. Functions writing to data should
* never exceed size bytes.

struct mstring {
    char *data;      * C string
    int   len;       * strlen(data); O(1) length
    int   size;      * allocated bytes, including the NUL
    int   refcount;
	struct mrefhist *history;      * newest first 
	};

struct mstring *mstring_new(const char *s, const char *who);
struct mstring *mstring_incref(struct mstring *s);
void            mstring_decref(struct mstring *s);
const char     *mstring_cstr(const struct mstring *s);
int             mstring_len(const struct mstring *s);
struct mstring *mstring_split(struct mstring *s, int n);   / * split * /
void            mstring_append(const char *extra, struct mstring *s );
*/

struct mrefhist
	{
	const char *who;
	struct refhist *prev;
	};

int mstring_refcount(const struct mstring *m)
	{
	return m ? m->refcount : 0;
	}

char *mstring_data(struct mstring *m)
	{
	return m ? m->data : NULL;
	}

struct mstring *mstring_new(const char *s, const char *who)
	{
	if(!s)
		{
		s="";
		}
	/* s is OK for strdup() */
	struct mstring *m = calloc(1, sizeof *m);
	if(m)
		{
		m->data = strdup(s);
		m->len  = strlen(m->data);
		m->size = m->len + 1;
		m->refcount = 0; /* going to increment it right now */
		mstring_incref(m, who);
		}
	else
		{
		diagnose(DIAG_FATAL,DBG_MSTRING,"mn",0,0,"mem error in mstring_new");
		exit(1); /* unreachable */
		}
	return m;
	}

void mstring_free(struct mstring *m, const char *who)
	{
	if(m)
		{
		diagnose(DIAG_DEBUG,DBG_MSTRING,"mf",0,0,"free %p by %s on refcount %d",
		         (void *) m, who, m->refcount);
		if ((--m->refcount) <= 0)
			{
			if(m->refcount < 0)
				{
				diagnose(DIAG_WARNING,DBG_MSTRING,"mf",0,0,"free on refcount %d", m->refcount);
				for (struct refhist *h = m->history; h; h = h->prev)
					diagnose(DIAG_DEBUG,DBG_MSTRING,"mf", 0,0,"  held by %s\n", h->who);
				}
			/* free the history chain */
			struct refhist *h = m->history;
			while (h)
				{
				struct refhist *next = h->prev;
				free(h);
				h = next;
				}
			if(m->data)
				free(m->data);
			free(m);
			}
		}
	else
		diagnose(DIAG_ERROR,DBG_MSTRING,"mf",0,0,"attempt to free null mstring");
	}

void mstring_decref(struct mstring *s, const char *who)
	{
	mstring_free(s, who);
	}

struct mstring * mstring_incref(struct mstring *m, const char *who)
	{
	if(m) 
		{
		struct refhist *h = malloc(sizeof *h);
		h->who  = who;
		h->prev = m->history;
		m->history = h;
		m->refcount++;
		}
	return(m);
	}

const char     *mstring_cstr(const struct mstring *m)
	{
	char *ret = NULL;
	if(m) ret = m->data;
	return(ret);
	}

int mstring_len(const struct mstring *m)
	{
	int ret = 0;
	if(m) ret = m->len;
	return(ret);
	}

struct mstring  *mstring_rest(struct mstring *m, int n)
	{
	struct mstring *ret = NULL;
	if (!m || !m->data)
		ret = mstring_new("","mstring_rest");
	else
		{
		if (n < 0) n = 0;
		if (n > m->len) n = m->len;  /* stay inside len, hence inside size */
		ret = mstring_new(m->data + n, "rest");   /* copies [n, len) */
		}
	return ret;
	}

struct mstring  *mstring_split(struct mstring *m, int n)
	{
	struct mstring *ret = NULL;
	if (!m || !m->data)
		ret = mstring_new("", "mstring_split");
	else
		{
		if (n < 0) n = 0;
		if (n > m->len) n = m->len;          /* stay inside len, hence inside size */
		ret = mstring_new(m->data + n, "mstring_split");   /* copies [n, len) */
		m->data[n] = '\0';                   /* truncate original in place */
		m->len = n;
		/* size unchanged; spare capacity is fine */
		}
	return ret;
	}

void mstring_append( const char *extra, struct mstring *m)
	{
	if (!m || !extra) return; /* ERROR: null */
	int extralen = strlen(extra);
	if (extralen == 0) return;
	int need = m->len + extralen + 1;          /* including NUL */
	if (need > m->size)
		{
		int newsize = m->size > 0 ? m->size : 1;
		while (newsize < need) newsize *= 2;
		char *p = realloc(m->data, newsize);
		if (!p)
			diagnose(DIAG_FATAL, DBG_MSTRING, "msa", 0, 0, "cannot grow word");
		m->data = p;
		m->size = newsize;
		}
	memcpy(m->data + m->len, extra, extralen + 1);
	m->len += extralen;
	}

void mstring_append_fmt(const char *fmt, struct mstring *m, ...) 
	{
    va_list ap;
    va_start(ap, fmt);
    int needed = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (needed >= 0) 
		{
		char *tmp = malloc((size_t)needed + 1);
		if (!tmp) 
			diagnose(DIAG_FATAL, DBG_MSTRING,"maf",0,0,"malloc fail");
		else
			{
			va_start(ap, fmt);
			vsnprintf(tmp, (size_t)needed + 1, fmt, ap);
			va_end(ap);
			mstring_append(tmp, m);
			}
		free(tmp);
		}
	}

void mstring_insert(const char *extra, struct mstring *m )
	{
	if (!m || !extra) return;     /* ERROR: null */
	int extralen = strlen(extra);
	if (extralen == 0) return;
	int need = m->len + extralen + 1;          /* including NUL */
	if (need > m->size)
		{
		int newsize = m->size > 0 ? m->size : 1;
		while (newsize < need) newsize *= 2;
		char *p = realloc(m->data, newsize);
		if (!p) return;                        /* FATAL: realloc failed — diagnose and exit or abort */
		m->data = p;
		m->size = newsize;
		}
	memmove(m->data + extralen, m->data, m->len + 1);  /* shift right */
	memcpy(m->data, extra, extralen);                    /* write at front */
	m->len += extralen;
	}

int mstring_cmp(const struct mstring *a, const struct mstring *b)
	{
	return(strcmp(mstring_cstr(a), mstring_cstr(b)));
	}

int mstring_find(const struct mstring *needle, const struct mstring *hay)
	{
	if (!hay || !needle || mstring_len(needle) == 0) return -1;
	const char *h = mstring_cstr(hay);
	const char *p = strstr(h, mstring_cstr(needle));
	return p ? (int)(p - h) : -1;
	}
