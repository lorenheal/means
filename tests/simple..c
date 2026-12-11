#include <stdio.h>
#include "value.h"
#include "e_builtins.h"

int debug_mask = 0;

int main(void)
{
/* comment */
struct value bigword = Value_Word("circumnavigable");
e_print(bigword);
e_print(e_length(bigword));
struct value bb = Value_Number(2);
e_print(bb);
return 0;
}
