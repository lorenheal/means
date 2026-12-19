#ifndef COMMENTS_H
#define COMMENTS_H
#include "mstring.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>


struct comment {
    int line;
    char *text;
    struct comment *next;
};

void comment_push(int line, const char *text);
void comment_flush_up_to(int line, struct mstring *out);
void comment_flush_all(struct mstring *out);

#endif /* COMMENTS_H */
