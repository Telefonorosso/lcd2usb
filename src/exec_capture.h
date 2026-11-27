#ifndef EXEC_CAPTURE_H
#define EXEC_CAPTURE_H
/* out must hold width+1 bytes; width <= 40. */
int exec_capture(const char *command, char *out, unsigned width);
int exec_capture_quiet(const char *command, char *out, unsigned width);
#endif
