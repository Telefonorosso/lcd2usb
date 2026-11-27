#ifndef LCDCORE_H
#define LCDCORE_H
#include <stddef.h>
#define L2U_VID 0x0403
#define L2U_PID 0xc630
#define L2U_ECHO 0x00
#define L2U_VERSION 0x80
#define L2U_KEYS 0x88
#define L2U_CONTROLLERS 0x90
#define L2U_CONTRAST 0x60
#define L2U_BRIGHTNESS 0x68
/* Backend returns 0 only on a successful, exact-length transfer. */
typedef int (*l2u_transfer)(void *, unsigned, unsigned, unsigned, unsigned, unsigned char *, unsigned);
struct l2u { l2u_transfer transfer; void *ctx; };
int l2u_get(struct l2u *, unsigned, unsigned, unsigned *);
int l2u_set(struct l2u *, unsigned, unsigned);
int l2u_bytes(struct l2u *, unsigned, int, const unsigned char *, size_t);
int l2u_clear(struct l2u *, unsigned);
int l2u_geometry(const char *, unsigned *, unsigned *);
int l2u_write(struct l2u *, unsigned, unsigned, unsigned, unsigned, unsigned, const char *);
#endif
