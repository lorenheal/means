#include "merror.h"
#include <stdarg.h>
#include <stdio.h>

void 
means_error(int line, const char *msg) /* def */
	{
    if (line > 0)
        fprintf(stdout, "line %d: ", line);
    if (msg)
        fputs(msg, stdout);
    fputc('\n', stdout);
	}
