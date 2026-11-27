#ifndef EXEC_TEXT_H
#define EXEC_TEXT_H
#include <stddef.h>
/* Format one output line; return 0, or -1 for empty/unusable input. */
int exec_text(const unsigned char *data, size_t len, char *out, size_t width, int *truncated);
#endif
