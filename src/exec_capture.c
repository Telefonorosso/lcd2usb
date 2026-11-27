#include <exec/types.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <utility/tagitem.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>
#include "exec_capture.h"
#include "exec_text.h"

static int capture(const char *command, char *out, unsigned width,int verbose)
{
    char dir[64], path[80];
    unsigned char data[41];
    BPTR lock=0, input=0, output=0, reader=0;
    struct TagItem tags[]={{SYS_Input,0},{SYS_Output,0},{SYS_Asynch,FALSE},
        {SYS_UserShell,TRUE},{TAG_DONE,0}};
    LONG result, count;
    unsigned attempt, used=0;
    int owned=0, file_created=0, rc=-1, truncated=0;
    if(!command || !*command || !width || width>40) return -1;
    /* CreateDir reserves a private name without overwriting an existing file. */
    for(attempt=0;attempt<16;attempt++) {
        sprintf(dir,"RAM:LCD2USB-exec-%08lx-%u",(unsigned long)FindTask(NULL),attempt);
        lock=CreateDir((STRPTR)dir);
        if(lock) { owned=1; UnLock(lock); break; }
        if(IoErr()!=ERROR_OBJECT_EXISTS) break;
    }
    if(!owned) { printf("[EXEC] CreateDir failed: %ld\n",(long)IoErr()); return -1; }
    sprintf(path,"%s/output",dir);
    input=Open((STRPTR)"NIL:",MODE_OLDFILE);
    if(!input) { puts("[EXEC] cannot open NIL: input"); goto done; }
    output=Open((STRPTR)path,MODE_NEWFILE);
    if(!output) { puts("[EXEC] cannot open capture file"); goto done; }
    file_created=1;
    tags[0].ti_Data=(ULONG)input; tags[1].ti_Data=(ULONG)output;
    result=SystemTagList((STRPTR)command,tags);
    /* Synchronous SystemTagList leaves explicitly supplied handles to caller. */
    if(!Close(output)) { output=0; puts("[EXEC] capture close failed"); goto done; }
    output=0;
    Close(input); input=0;
    if(verbose||result) printf("[EXEC] command return=%ld\n",(long)result);
    if(result!=0 || (SetSignal(0,0)&SIGBREAKF_CTRL_C)) goto done;
    reader=Open((STRPTR)path,MODE_OLDFILE);
    if(!reader) { puts("[EXEC] cannot reopen capture"); goto done; }
    /* Only width+1 bytes are needed to detect truncation of the first line. */
    while(used<width+1) {
        count=Read(reader,data+used,(LONG)(width+1-used));
        if(count<0) { puts("[EXEC] capture read failed"); goto done; }
        if(!count) break;
        used+=(unsigned)count;
    }
    if(exec_text(data,used,out,width,&truncated)) {
        puts("[EXEC] empty first output line; display unchanged"); goto done;
    }
    if(verbose&&truncated) puts("[EXEC] first line truncated to display width");
    if(verbose) printf("[EXEC] text: [%s]\n",out);
    rc=0;
done:
    if(reader) Close(reader);
    if(output) Close(output);
    if(input) Close(input);
    if(file_created && !DeleteFile((STRPTR)path)) {
        printf("[EXEC] cannot delete %s\n",path); rc=-1;
    }
    if(!DeleteFile((STRPTR)dir)) {
        printf("[EXEC] cannot delete %s\n",dir); rc=-1;
    }
    return rc;
}

int exec_capture(const char *command,char *out,unsigned width) { return capture(command,out,width,1); }
int exec_capture_quiet(const char *command,char *out,unsigned width) { return capture(command,out,width,0); }
