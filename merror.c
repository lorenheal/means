#include "merror.h"
#include <stdarg.h>
#include <stdio.h>


void means_error(const char *where, int line, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    /* same print path diagnose already uses */
    fprintf(stdout, "[%s:m] ", where ? where : "?");
    if (line > 0)
        fprintf(stdout, "line %d: ", line);
    vfprintf(stdout, fmt, ap);
    fprintf(stdout, "\n");
    va_end(ap);
}
