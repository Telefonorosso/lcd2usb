#include <exec/types.h>
#include <exec/ports.h>
#include <exec/io.h>
#include <devices/timer.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <stdio.h>
#include <string.h>
#include "config_run.h"
#include "exec_capture.h"

/* Use the exact type declared by the installed NDK, not a guessed ABI. */
__typeof__(TimerBase) TimerBase;
static uint64_t now_ms(ULONG freq) {
    struct EClockVal e;
    uint64_t t;
    ReadEClock(&e);
    t=((uint64_t)e.ev_hi<<32)|e.ev_lo;
    return (t/freq)*1000u+((t%freq)*1000u)/freq;
}
/* Separate startup wait phase: no USB binding or pipe is retained on retry.
   Close timer before entering the existing CONFIG scheduler. */
int config_wait_usb(unsigned giveup,int (*attempt)(void)) {
    struct MsgPort *port=NULL;
    struct timerequest *tr=NULL;
    struct EClockVal e;
    ULONG freq,sigs;
    uint64_t start,now;
    unsigned delay;
    int opened=0,rc=10,a;
    port=CreateMsgPort(); if(!port) goto done;
    tr=(struct timerequest *)CreateIORequest(port,sizeof *tr); if(!tr) goto done;
    if(OpenDevice(TIMERNAME,UNIT_MICROHZ,(struct IORequest *)tr,0)) goto done;
    opened=1; TimerBase=(__typeof__(TimerBase))tr->tr_node.io_Device;
    freq=ReadEClock(&e); if(!freq) goto done;
    start=now_ms(freq);
    printf("[CONNECT] GIVEUP=%u seconds (0=infinite)\n",giveup);
    for(;;) {
        if(SetSignal(0,0)&SIGBREAKF_CTRL_C) { rc=1; goto done; }
        a=attempt();
        if(a==0) { rc=0; goto done; }
        if(a<0) goto done;
        if(SetSignal(0,0)&SIGBREAKF_CTRL_C) { rc=1; goto done; }
        now=now_ms(freq); delay=config_retry_delay(start,now,giveup);
        if(!delay) { puts("[CONNECT] GIVEUP expired"); goto done; }
        tr->tr_node.io_Command=TR_ADDREQUEST;
        tr->tr_time.tv_secs=(ULONG)(delay/1000u);
        tr->tr_time.tv_micro=(ULONG)((delay%1000u)*1000u);
        SendIO((struct IORequest *)tr);
        sigs=Wait(SIGBREAKF_CTRL_C|(1UL<<port->mp_SigBit));
        if(!CheckIO((struct IORequest *)tr)) AbortIO((struct IORequest *)tr);
        WaitIO((struct IORequest *)tr);
        if(sigs&SIGBREAKF_CTRL_C) { rc=1; goto done; }
        if(tr->tr_node.io_Error) { puts("[CONNECT] timer I/O error"); goto done; }
        if(!config_retry_delay(start,now_ms(freq),giveup)) {
            puts("[CONNECT] GIVEUP expired"); goto done;
        }
    }
done:
    if(opened) CloseDevice((struct IORequest *)tr);
    TimerBase=NULL;
    if(tr) DeleteIORequest((struct IORequest *)tr);
    if(port) DeleteMsgPort(port);
    if(rc) printf("[CONNECT] %s\n",rc==1?"cancelled":"stopped with error");
    return rc;
}
static int update(struct l2u *d,unsigned mask,struct config *c,struct cfg_field *f,const char *s) {
    char part[41]; unsigned a,n;
    if(!config_diff(f->cache,s,f->width,&a,&n)) return 0;
    memcpy(part,s+a,n); part[n]=0;
    if(l2u_write(d,mask,c->w,c->h,f->row,f->col+a,part)) return -1;
    memcpy(f->cache,s,f->width); return 0;
}
int config_run(struct config *c,struct l2u *d,unsigned mask,volatile ULONG *released,ULONG release_signal) {
    struct MsgPort *port=NULL;
    struct timerequest *tr=NULL;
    struct EClockVal e;
    ULONG freq,waitmask,sigs;
    unsigned i; uint64_t now,next,delta;
    int rc=10,opened=0;
    char text[41];
    port=CreateMsgPort(); if(!port) goto done;
    tr=(struct timerequest *)CreateIORequest(port,sizeof *tr); if(!tr) goto done;
    if(OpenDevice(TIMERNAME,UNIT_MICROHZ,(struct IORequest *)tr,0)) goto done;
    opened=1; TimerBase=(__typeof__(TimerBase))tr->tr_node.io_Device;
    freq=ReadEClock(&e); if(!freq) goto done;
    waitmask=SIGBREAKF_CTRL_C|release_signal|(1UL<<port->mp_SigBit);
    if(l2u_clear(d,mask)) goto done;
    if(c->brightness>=0&&l2u_set(d,L2U_BRIGHTNESS,(unsigned)c->brightness)) goto done;
    if(c->contrast>=0&&l2u_set(d,L2U_CONTRAST,(unsigned)c->contrast)) goto done;
    for(i=0;i<c->count;++i) {
        struct cfg_field *f=&c->fields[i];
        if(f->period) continue;
        memset(text,' ',f->width); memcpy(text,f->value,strlen(f->value)); text[f->width]=0;
        if(update(d,mask,c,f,text)) goto done;
    }
    now=now_ms(freq);
    for(i=0;i<c->count;++i) c->fields[i].due=now;
    printf("[CONFIG] %ux%u fields=%u; Ctrl+C to stop\n",c->w,c->h,c->count);
    for(;;) {
        if(*released) { puts("[CONFIG] USB released; stopping"); goto done; }
        if(SetSignal(0,0)&SIGBREAKF_CTRL_C) { rc=0; goto done; }
        for(i=0;i<c->count;++i) {
            struct cfg_field *f=&c->fields[i];
            int captured;
            if(*released) goto done;
            if(SetSignal(0,0)&SIGBREAKF_CTRL_C) { rc=0; goto done; }
            if(!f->period||now_ms(freq)<f->due) continue;
            captured=exec_capture_quiet(f->value,text,f->width);
            if(*released) goto done;
            if(SetSignal(0,0)&SIGBREAKF_CTRL_C) { rc=0; goto done; }
            if(!captured&&update(d,mask,c,f,text)) goto done;
            f->due=config_next(f->due,f->period,now_ms(freq));
        }
        next=UINT64_MAX;
        for(i=0;i<c->count;++i) if(c->fields[i].period&&c->fields[i].due<next) next=c->fields[i].due;
        if(next==UINT64_MAX) {
            sigs=Wait(SIGBREAKF_CTRL_C|release_signal);
            if(*released || (sigs&release_signal)) goto done;
            if(sigs&SIGBREAKF_CTRL_C) { rc=0; goto done; }
            continue;
        }
        now=now_ms(freq); if(next<=now) continue;
        delta=next-now;
        tr->tr_node.io_Command=TR_ADDREQUEST;
        tr->tr_time.tv_secs=(ULONG)(delta/1000u); tr->tr_time.tv_micro=(ULONG)((delta%1000u)*1000u);
        SendIO((struct IORequest *)tr);
        sigs=Wait(waitmask);
        if(!CheckIO((struct IORequest *)tr)) AbortIO((struct IORequest *)tr);
        WaitIO((struct IORequest *)tr);
        if(!(sigs&(SIGBREAKF_CTRL_C|release_signal))&&tr->tr_node.io_Error) { puts("[CONFIG] timer I/O error"); goto done; }
        /* Wait consumes signals; explicitly handle Ctrl+C before next iteration. */
        if(*released || (sigs&release_signal)) goto done;
        if(sigs&SIGBREAKF_CTRL_C) { rc=0; goto done; }
    }
done:
    if(opened) CloseDevice((struct IORequest *)tr);
    TimerBase=NULL;
    if(tr) DeleteIORequest((struct IORequest *)tr);
    if(port) DeleteMsgPort(port);
    printf("[CONFIG] %s\n",rc?"stopped with error":"stopped");
    return rc;
}
