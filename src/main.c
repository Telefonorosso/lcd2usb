#include <exec/types.h>
#include <exec/libraries.h>
#include <exec/ports.h>
#include <dos/dos.h>
#include <utility/hooks.h>
#include <utility/tagitem.h>
#include <libraries/poseidon.h>
#include <proto/exec.h>
#include <proto/poseidon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lcdcore.h"
#include "exec_capture.h"
#include "config_run.h"
/* SDKs normally declare PsdBase as struct Library*. */
__typeof__(PsdBase) PsdBase;
static const char version[] __attribute__((used)) = "$VER: LCD2USB 0.4 (24.11.2026)";
static volatile ULONG released;
static struct Hook release_hook;
static APTR binding, pipe;
static struct MsgPort *port;
static struct Task *config_owner;
static ULONG config_release_signal;
static struct config cfg;
/* Hook only sets flag and wakes CONFIG; never frees or waits. */
static ULONG release_entry(void) { released=1; if(config_owner) Signal(config_owner,config_release_signal); return 0; }
static int ctrl(void *ctx, unsigned type, unsigned req, unsigned val, unsigned idx, unsigned char *buf, unsigned len)
{
    LONG err; ULONG actual;
    (void)ctx;
    if(released || (SetSignal(0,0)&SIGBREAKF_CTRL_C)) { puts("[USB] interrupted/released"); return -1; }
    psdPipeSetup(pipe,type,req,val,idx);
    err=psdDoPipe(pipe,buf,len);
    actual=psdGetPipeActual(pipe);
    if(err || actual!=len || released) {
        printf("[USB] req=%02x error=%ld actual=%lu expected=%u released=%lu\n",req,(long)err,(unsigned long)actual,len,(unsigned long)released);
        return -1;
    }
    return 0;
}
static int open_usb(void)
{
    APTR pd; struct TagItem find[]={{DA_VendorID,L2U_VID},{DA_ProductID,L2U_PID},{TAG_DONE,0}};
    struct TagItem claim[]={{ABA_Device,0},{ABA_ReleaseHook,0},{ABA_ForceRelease,FALSE},{TAG_DONE,0}};
    struct TagItem timeout[]={{PPA_NakTimeout,TRUE},{PPA_NakTimeoutTime,1000},{TAG_DONE,0}};
    PsdBase=(__typeof__(PsdBase))OpenLibrary("poseidon.library",4);
    if(!PsdBase){puts("[USB] poseidon.library unavailable");return 1;}
    port=CreateMsgPort(); if(!port){puts("[USB] CreateMsgPort failed");return -1;}
    /* Allocate EP0 under the base read lock to pin the device reference.
       Do not hold the base lock during the hub's binding request. */
    psdLockReadPBase();
    pd=psdFindDeviceA(NULL,find);
    if(pd && !psdFindDeviceA(pd,find)) pipe=psdAllocPipe(pd,port,NULL);
    psdUnlockPBase();
    if(!pd){puts("[USB] 0403:C630 not found");return 1;}
    if(!pipe){puts("[USB] multiple devices or EP0 allocation failed");return -1;}
    memset(&release_hook,0,sizeof release_hook);
    release_hook.h_Entry=(HOOKFUNC)release_entry;
    claim[0].ti_Data=(ULONG)pd; claim[1].ti_Data=(ULONG)&release_hook;
    binding=psdClaimAppBindingA(claim);
    if(!binding || released){puts("[USB] binding failed/released (inspect Trident; no forced release)");return released?-1:1;}
    psdSetAttrsA(PGA_PIPE,pipe,timeout);
    puts("[USB] 0403:C630 EP0 binding OK");
    return 0;
}
static int close_usb(void)
{
    int ok=1;
    /* Binding handle is invalid after the release hook. POC1 requires
       hardware to remain connected and no concurrent Trident unbind. */
    if(binding && !released){psdReleaseAppBinding(binding);if(!released){puts("[USB] release not confirmed");ok=0;}}
    binding=NULL;
    if(pipe){psdFreePipe(pipe);pipe=NULL;}
    if(port){DeleteMsgPort(port);port=NULL;}
    if(PsdBase){CloseLibrary((struct Library *)PsdBase);PsdBase=NULL;}
    printf("[CLEANUP] %s\n",ok?"OK":"UNCONFIRMED");
    return ok?0:-1;
}
/* Retry only clean failures; never retry after an asynchronous release.
   Active hot-unplug lifetime handling remains outside this milestone. */
static int connect_attempt(void)
{
    int a=open_usb();
    if(!a) return 0;
    if(close_usb() || released) return -1;
    return a;
}
static int number(const char *s,unsigned max,unsigned *v)
{
    unsigned n=0;
    if(!*s)return -1;
    while(*s){unsigned digit;if(*s<'0'||*s>'9')return -1;digit=(unsigned)(*s++-'0');if(digit>max || n>(max-digit)/10)return -1;n=n*10+digit;}
    *v=n;return 0;
}
static void usage(void)
{
    puts("LCD2USB POC4 AUTOCONNECT - native Poseidon\n"
    "LCD2USB INFO | ECHO | KEYS | CLEAR\n"
    "LCD2USB DEMO [16x2|20x2|40x2|16x4|20x4|40x4]\n"
    "LCD2USB WRITE geometry row column \"text\"\n"
    "LCD2USB EXEC geometry row column \"command [args]\"\n"
    "LCD2USB CONFIG file | CHECK file\n"
    "LCD2USB BRIGHTNESS 0..255 | CONTRAST 0..255\n"
    "Rows/columns start at 1. Keep USB connected after CONFIG binds.");
}
int main(int argc,char **argv)
{
    struct l2u dev={ctrl,NULL}; unsigned cmd=0,w=16,h=2,row=0,col=0,val=0,mask=0,ver,keys,i,got; int rc=10;
    char captured[41];
    LONG release_bit=-1;
    const char *s=argc>1?argv[1]:"INFO";
    if(!strcmp(s,"INFO")&&argc<=2)cmd=1;
    else if(!strcmp(s,"ECHO")&&argc==2)cmd=2;
    else if(!strcmp(s,"KEYS")&&argc==2)cmd=3;
    else if(!strcmp(s,"CLEAR")&&argc==2)cmd=4;
    else if(!strcmp(s,"DEMO")&&(argc==2||(argc==3&&!l2u_geometry(argv[2],&w,&h))))cmd=5;
    else if(!strcmp(s,"WRITE")&&argc==6&&!l2u_geometry(argv[2],&w,&h)&&!number(argv[3],h,&row)&&row&&!number(argv[4],w,&col)&&col&&strlen(argv[5])<=w-col+1)cmd=6;
    else if(!strcmp(s,"EXEC")&&argc==6&&!l2u_geometry(argv[2],&w,&h)&&!number(argv[3],h,&row)&&row&&!number(argv[4],w,&col)&&col&&argv[5][0])cmd=9;
    else if(argc==3&&(!strcmp(s,"CONFIG")||!strcmp(s,"CHECK")))cmd=10;
    else if(argc==3&&!number(argv[2],255,&val)){if(!strcmp(s,"BRIGHTNESS"))cmd=7;else if(!strcmp(s,"CONTRAST"))cmd=8;}
    if(!cmd){usage();return (!strcmp(s,"HELP")||!strcmp(s,"?"))?0:10;}
    if(cmd==10) {
        FILE *in=fopen(argv[2],"r"); char err[160];
        if(!in){puts("[CONFIG] cannot open configuration");return 10;}
        i=config_read(in,&cfg,err,sizeof err)!=0; fclose(in);
        if(i){printf("[CONFIG] %s\n",err);return 10;}
        printf("[CONFIG] valid: %ux%u, %u fields, GIVEUP=%u s\n",cfg.w,cfg.h,cfg.count,cfg.giveup);
        if(!strcmp(s,"CHECK"))return 0;
        w=cfg.w;h=cfg.h;
        release_bit=AllocSignal(-1); if(release_bit<0){puts("[CONFIG] no free signal");return 10;}
        config_release_signal=1UL<<release_bit; config_owner=FindTask(NULL);
    }
    /* Run external command before acquiring any USB resources. */
    if(cmd==9 && exec_capture(argv[5],captured,w-col+1))return 10;
    if(cmd==10) {
        int status=config_wait_usb(cfg.giveup,connect_attempt);
        if(status){rc=status==1?0:10;goto done;}
        if(SetSignal(0,0)&SIGBREAKF_CTRL_C){rc=0;goto done;}
    } else if(open_usb())goto done;
    if(cmd==2 || cmd==5){
        for(i=0;i<100;i++){unsigned expect=(0xa15bu+i*257u)&0xffffu;if(l2u_get(&dev,L2U_ECHO,expect,&got)||got!=expect){printf("[ECHO] FAIL at %u\n",i);goto done;}}
        puts("[ECHO] 100/100 PASS");
        if(cmd==2){rc=0;goto done;}
    }
    if(cmd==1 || cmd==5){
        if(l2u_get(&dev,L2U_VERSION,0,&ver)||l2u_get(&dev,L2U_CONTROLLERS,0,&mask)||l2u_get(&dev,L2U_KEYS,0,&keys))goto done;
        printf("[INFO] Firmware %u.%02u controllers=0x%04x keys=0x%04x\n",ver&255,ver>>8,mask,keys);
        if(cmd==1){rc=0;goto done;}
    }
    if(cmd==3){if(l2u_get(&dev,L2U_KEYS,0,&keys))goto done;printf("[KEYS] mask=0x%04x\n",keys);rc=0;goto done;}
    if(cmd==7 || cmd==8){if(l2u_set(&dev,cmd==7?L2U_BRIGHTNESS:L2U_CONTRAST,val))goto done;rc=0;goto done;}
    if(cmd!=5 && l2u_get(&dev,L2U_CONTROLLERS,0,&mask))goto done;
    if(!mask || mask>3){puts("[LCD] unsupported or absent controller");goto done;}
    if(cmd==5 || cmd==6 || cmd==9 || cmd==10){unsigned required=(h==4&&w==40)?3:1;if((mask&required)!=required){puts("[LCD] controller mask incompatible with geometry");goto done;}}
    if(cmd==10){rc=config_run(&cfg,&dev,mask,&released,config_release_signal);goto done;}
    if(cmd==4){if(l2u_clear(&dev,mask))goto done;}
    if(cmd==5){if(l2u_clear(&dev,mask)||l2u_write(&dev,mask,w,h,1,1,"AmigaOS 3.1")||l2u_write(&dev,mask,w,h,2,1,"Poseidon USB OK!"))goto done;
        if(h==4 && (l2u_write(&dev,mask,w,h,3,1,"LCD2USB POC1")||l2u_write(&dev,mask,w,h,4,1,"Native 68k")))goto done;}
    if(cmd==6 && l2u_write(&dev,mask,w,h,row,col,argv[5]))goto done;
    if(cmd==9 && l2u_write(&dev,mask,w,h,row,col,captured))goto done;
    puts("[LCD] transfer PASS (verify display visually)");rc=0;
done:
    if(close_usb())rc=10;
    if(release_bit>=0){config_owner=NULL;config_release_signal=0;FreeSignal(release_bit);}
    return rc;
}
