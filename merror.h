#ifndef MEANS_ERROR_H
#define MEANS_ERROR_H

#include <stdarg.h>

/* Called by the interpreter and by generated C.
*   Prints exactly like diagnose(DIAG_ERROR, ...) 
*   and increments error_count. 
*/
void means_error(const char *where, int line, const char *fmt, ...);

#endif /* MEANS_ERROR_H */
