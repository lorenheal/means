#include "help.h"
#include "merror.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <stdbool.h>
#include <execinfo.h>
#include <ctype.h>
#include <stdarg.h>

#define OPT_HAS_ARG (true)
#define OPT_NO_ARG (false)

unsigned int error_count = 0;
static int emitting = 0;

void set_emitting(int on)
	{
	emitting = on;
	}

int are_emitting()
	{
	return (emitting);
	}


/*
* OptString is the list of getopt(3) options.
* Used in help(), getopthelp(), and main().
*/

void help(char *progname, char *optstring, char *helptext) /* def */
	{
	printf("Usage:\n%s ", progname);
	getopthelp(optstring);
	printf("%s\n", helptext);
	}

void nhelp(char *progname, const Option *opttable) /* def */
	{
	char * optstring;
	printf("Usage:\n%s ", progname);
	optstring = buildOptString(opttable);
	getopthelp(optstring);
	for(Option *o = (Option *) opttable; o && o->flag; o++)
		{
		if(*(o->arg))
			printf(" -%s [%s] %s\n", o->flag, o->arg, o->func);
		else
			printf(" -%s %s\n", o->flag, o->func);
		}
	debug_usage();
	}

/*
* getopthelp - decode and display getopt(3) options
* -- optstring is a string of getopt(3) options
* --
*/

void
getopthelp(char *optstring) /* def */
	{
	int i;
	int grouping = false;
	char *s, c;
	s = strdup(optstring);
	if(DEBUG(DBG_GETOPT)) printf("optstring: %s\n",s);
	for(i = 0; (c = s[i]) != 0; i++)
		{
		if(isalpha(c))
			{
			if(s[i+1] == ':')
				{
				if(grouping)
					{
					printf("] ");
					grouping = false;
					}
				printf("-%c arg ", c);
				}
			else
				{
				if(!grouping)
					{
					printf("-[");
					grouping = true;
					}
				printf("%c", c);
				}
			}
		else
			{
			if(grouping) printf("] ");
			grouping = false;
			}
		}
	if(grouping)
		{
		printf("] ");
		grouping = false;
		}
	printf("[args ...]\n");
	free(s);
	}


/************************************************************
 * getopttablesize()
 * 	Takes an Option *table
 * 	Returns the number  of entries
 *
 ************************************************************/

int
getopttablesize(const Option *table) /* def */
	{
	int ret = 0;
	if(table)
		{
		while(table[ret].flag != NULL)
			ret++;
		}
	return(ret);
	}

char *debug_optstring(void) /* def */
	{
	char *s = malloc(DBG_NBITS + 1);
	if(s) memset(s, 0, DBG_NBITS+1);
	int i = 0;
	for (const struct dbgopt *d = dbgopts; d->letter; d++)
		s[i++] = d->letter;
	s[i] = '\0';
	return s;
	}

/*
* buildOptstring - turn a help table into a string for getopt(3)
*
*/
char *
buildOptString (const Option *opttable) /* def */
	{
	int i = 0, options = 0;
	char *s;
	char *ret = NULL;
	if(opttable == NULL)
		{
		printf("Null opttable");
		return(ret);
		}
	options = getopttablesize(opttable);
	ret = malloc((2*options)+1);
	if(ret)
		memset(ret, 0, (2*options)+1);
	s = ret;
	for(i=0; opttable[i].flag != NULL ; s++,i++)
		{
		*s=*(opttable[i].flag);
		if(strlen(opttable[i].arg)>0)
			*(++s) = ':';
		}
	*s='\0';
	return (ret);
	}

unsigned setdebug(const char *options) /* def */
	{
	unsigned ret = debug_mask;
	if (!options) return ret;
	for (const char *p = options; *p; p++)
		{
		const struct dbgopt *d = dbgopts;
		for (; d->letter; d++)
			if (d->letter == *p)
				{
				ret |= d->bit;
				break;
				}
		if (!d->letter)            /* unknown letter */
			{
			diagnose(DIAG_WARNING,DBG_GETOPT, "hsd", 0,0, "Unknown debug area '%c'\n", *p);
			debug_usage();
			}
		}
	return ret;
	}

void debug_usage(void) /* def */
	{
	fputs("debug areas:", stderr);
	for (const struct dbgopt *d = dbgopts; d->letter; d++)
		fprintf(stderr, " %c=%s", d->letter, d->help);
	fputc('\n', stderr);
	}


static const char *area_letters(unsigned area, char *buf, int n)
	{
	int i = 0;
	for (const struct dbgopt *d = dbgopts; d->letter && i < n - 1; d++)
		if (area & d->bit)
			buf[i++] = d->letter;
	buf[i] = '\0';
	return buf;
	}


/*
* diagnose(severity, area, where, line, col, fmt, \ldots)
* - errors always print and increment a count; debug prints only if the area bit is set.
* - where is a unique informal code: module initial, the first letters of function name 
* - yyerror and the runtime “undefined” paths call it.
* - main returns non-zero if the count is non-zero. One exit point.
* - Optional: print the offending line with a caret.
*/
/* enum severity { DIAG_FATAL, DIAG_ERROR, DIAG_WARNING, DIAG_DEBUG};*/
/* diagnose may read members directly; it must not fail */

void diagnose(enum severity sev, unsigned area, const char *where,  /* def */
              int line, int col, const char *fmt, ...)
	{
	(void)col;
	FILE *out = stdout;
	int should_print = 0, should_count = 0, should_exit = 0, exit_code = 0;
	char letters[8];
		/**/
	switch (sev)
		{
		case DIAG_DEBUG:
			should_print = DEBUG(area);
			break;
		case DIAG_WARNING:
			should_print = 1;
			break;
		case DIAG_ERROR:
			should_print = 1;
			should_count = 1;
			if (area == DBG_MEANS)
        {
        char buf[512];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof buf, fmt, ap);  
        va_end(ap);
        means_error(line, buf);                
        should_print = 0;
        /* should_count stays 1; diagnose does the single increment */
        }
			break;
		case DIAG_FATAL:
			should_print = 1;
			should_count = 1;
			should_exit = 1;
			exit_code = (area != DBG_OK) ? (int)area : 1;
			break;
		default:
			break;
		}
		/**/
	if (should_print && fmt)
		{
		area_letters(area, letters, sizeof letters);
		fprintf(out, "%s", are_emitting()?"/*":"");
		fprintf(out, "[%s:%s] ", where ? where : "?", letters);
		if (line > 0)
			fprintf(out, "line %d: ", line);
		va_list ap;
		va_start(ap, fmt);
		vfprintf(out, fmt, ap);
		fprintf(out, "%s\n", are_emitting()?"*/":"");
		va_end(ap);
		}
	if (should_count)
		error_count++;
	if (should_exit)
		exit(exit_code);
	}
