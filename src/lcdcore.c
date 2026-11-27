/* Independent implementation of the published LCD2USB wire protocol. */
#include "lcdcore.h"
#include <string.h>
int l2u_get(struct l2u *d, unsigned req, unsigned value, unsigned *out)
{
    unsigned char b[2] = {0,0};
    if (d->transfer(d->ctx,0xc0,req,value,0,b,2)) return -1;
    *out = (unsigned)b[0] | ((unsigned)b[1]<<8);
    return 0;
}
int l2u_set(struct l2u *d, unsigned req, unsigned value)
{
    if ((req!=L2U_CONTRAST && req!=L2U_BRIGHTNESS) || value>255) return -1;
    return d->transfer(d->ctx,0x40,req,value,0,0,0);
}
int l2u_bytes(struct l2u *d, unsigned mask, int data, const unsigned char *p, size_t len)
{
    if (!mask || mask>3) return -1;
    while (len) {
        unsigned b[4]={0,0,0,0}, i, n=len>4?4:(unsigned)len;
        for(i=0;i<n;i++) b[i]=p[i];
        if(d->transfer(d->ctx,0x40,(data?0x40:0x20)|(mask<<3)|(n-1),
             b[0]|(b[1]<<8),b[2]|(b[3]<<8),0,0)) return -1;
        p+=n; len-=n;
    }
    return 0;
}
int l2u_clear(struct l2u *d, unsigned mask)
{
    const unsigned char cmds[]={0x01,0x06,0x0c};
    return l2u_bytes(d,mask,0,cmds,sizeof cmds);
}
int l2u_geometry(const char *s, unsigned *w, unsigned *h)
{
    static const struct {const char *s; unsigned w,h;} g[]={{"16x2",16,2},{"20x2",20,2},{"40x2",40,2},{"16x4",16,4},{"20x4",20,4},{"40x4",40,4}};
    unsigned i;
    for(i=0;i<sizeof g/sizeof g[0];i++) if(!strcmp(s,g[i].s)){*w=g[i].w;*h=g[i].h;return 0;}
    return -1;
}
int l2u_write(struct l2u *d, unsigned mask, unsigned w, unsigned h, unsigned row, unsigned col, const char *s)
{
    unsigned ctrl=1, addr; unsigned char cmd; size_t len=strlen(s);
    if(!row || row>h || !col || col>w || len>w-col+1) return -1;
    if(h==4 && w==40) {ctrl=row>2?2:1;addr=(row%2)?0:0x40;}
    else {addr=(row%2)?0:0x40;if(row>2)addr+=w;}
    if(!(mask&ctrl)) return -1;
    cmd=(unsigned char)(0x80|(addr+col-1));
    if(l2u_bytes(d,ctrl,0,&cmd,1))return -1;
    return l2u_bytes(d,ctrl,1,(const unsigned char *)s,len);
}
