#include "exec_text.h"
int exec_text(const unsigned char *data, size_t len, char *out, size_t width, int *truncated)
{
    size_t i, n=0;
    int visible=0;
    *truncated=0;
    if(!width) return -1;
    for(i=0;i<len;i++) {
        unsigned char c=data[i];
        if(c=='\n'||c=='\r') break;
        if(n==width) { *truncated=1; break; }
        if(c<32 || c==127) c=' ';
        if(c!=' ') visible=1;
        out[n++]=(char)c;
    }
    if(!visible) { out[0]=0; return -1; }
    while(n<width) out[n++]=' ';
    out[n]=0;
    return 0;
}
