#include "comments.h"
#include "mstring.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static struct comment *head, *tail;   /* both NULL until first push */

void comment_push(int line, const char *text)
{
    struct comment *c = calloc(1, sizeof *c);
    c->line = line;
    c->text = strdup(text);
    if (tail)
        tail->next = c;
    else
        head = c;          /* first push initializes head */
    tail = c;
}

void comment_flush_up_to(int line, struct mstring *out)
{
    while (head && head->line <= line) {
        mstring_append_fmt("/*%d: %s */\n", out, head->line, head->text);
        struct comment *c = head;
        head = head->next;
        if (!head) tail = NULL;
        free(c->text);
        free(c);
    }
}

void comment_flush_all(struct mstring *out)
{
    comment_flush_up_to(INT_MAX, out);
}
