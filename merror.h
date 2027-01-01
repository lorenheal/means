#ifndef MEANS_ERROR_H
#define MEANS_ERROR_H

#include <stdarg.h>

/* Called by the interpreter and by generated C.  */

void means_error(int line, const char *message); 

#endif /* MEANS_ERROR_H */
