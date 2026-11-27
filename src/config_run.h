#ifndef CONFIG_RUN_H
#define CONFIG_RUN_H
#include "config.h"
#include "lcdcore.h"
#include <exec/types.h>
/* attempt(): 0 connected, 1 retryable (fully cleaned), -1 fatal. */
/* Returns 0 connected, 1 Ctrl+C, 10 error/deadline. */
int config_wait_usb(unsigned giveup,int (*attempt)(void));
int config_run(struct config *,struct l2u *,unsigned mask,volatile ULONG *,ULONG release_signal);
#endif
