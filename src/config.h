#ifndef LCD_CONFIG_H
#define LCD_CONFIG_H
#include <stdio.h>
#include <stdint.h>
#define CFG_MAX_FIELDS 32
#define CFG_MAX_VALUE 511
#define CFG_MIN_MS 100u
#define CFG_MAX_MS 86400000u
#define CFG_GIVEUP_DEFAULT 60u
#define CFG_GIVEUP_MAX 86400u
#define CFG_RETRY_MS 2000u
struct cfg_field {
    unsigned row,col,width,period;
    char value[CFG_MAX_VALUE+1];
    char cache[41];
    uint64_t due;
};
struct config {
    unsigned w,h,count,giveup;
    int brightness,contrast;
    struct cfg_field fields[CFG_MAX_FIELDS];
};
int config_read(FILE *,struct config *,char *,size_t);
/* 0 = expired; otherwise delay until next retry/deadline (ms). */
unsigned config_retry_delay(uint64_t start,uint64_t now,unsigned giveup);
uint64_t config_next(uint64_t due,unsigned period,uint64_t now);
int config_diff(const char *old,const char *newtext,unsigned width,unsigned *start,unsigned *length);
#endif
