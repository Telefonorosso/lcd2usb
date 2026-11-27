#include "config.h"
#include "lcdcore.h"
#include <string.h>
#include <ctype.h>

static char *space(char *s) { while(*s==' '||*s=='\t') ++s; return s; }
static char *word(char **p) {
    char *s=space(*p), *e=s;
    while(*e && *e!=' ' && *e!='\t') ++e;
    if(*e) *e++=0;
    *p=e; return s;
}
static int num(char **p,unsigned max,unsigned *out) {
    char *s=word(p); unsigned v=0,d;
    if(!*s) return -1;
    for(;*s;++s) { if(*s<'0'||*s>'9') return -1; d=(unsigned)(*s-'0'); if(d>max||v>(max-d)/10) return -1; v=v*10+d; }
    *out=v; return 0;
}
static int fail(char *err,size_t cap,unsigned line,const char *msg) {
    snprintf(err,cap,"line %u: %s",line,msg); return -1;
}
int config_read(FILE *in,struct config *c,char *err,size_t cap) {
    char buf[1024],*p,*op,*end; unsigned line=0,i,j,v,seen_giveup=0; struct cfg_field *f;
    memset(c,0,sizeof *c); c->brightness=c->contrast=-1; c->giveup=CFG_GIVEUP_DEFAULT;
    while(fgets(buf,sizeof buf,in)) {
        ++line; end=buf+strlen(buf);
        if(end==buf+sizeof(buf)-1 && end[-1]!='\n') return fail(err,cap,line,"line too long");
        while(end>buf && (end[-1]=='\n'||end[-1]=='\r'||end[-1]==' '||end[-1]=='\t')) *--end=0;
        p=space(buf); if(!*p||*p=='#'||*p==';') continue;
        op=word(&p);
        if(!strcmp(op,"SIZE")) {
            if(c->w||l2u_geometry(word(&p),&c->w,&c->h)||*space(p)) return fail(err,cap,line,"invalid or duplicate SIZE");
        } else if(!strcmp(op,"GIVEUP")) {
            if(seen_giveup||num(&p,CFG_GIVEUP_MAX,&v)||*space(p)) return fail(err,cap,line,"GIVEUP must be 0..86400 seconds, once only");
            c->giveup=v; seen_giveup=1;
        } else if(!strcmp(op,"BRIGHTNESS")||!strcmp(op,"CONTRAST")) {
            int *setting=!strcmp(op,"BRIGHTNESS")?&c->brightness:&c->contrast;
            if(*setting>=0||num(&p,255,&v)||*space(p)) return fail(err,cap,line,"invalid or duplicate LCD setting");
            *setting=(int)v;
        } else if(!strcmp(op,"TEXT")||!strcmp(op,"EXEC")) {
            if(!c->w) return fail(err,cap,line,"SIZE must precede fields");
            if(c->count==CFG_MAX_FIELDS) return fail(err,cap,line,"too many fields (max 32)");
            f=&c->fields[c->count];
            if(num(&p,c->h,&f->row)||!f->row||num(&p,c->w,&f->col)||!f->col) return fail(err,cap,line,"invalid coordinates");
            if(!strcmp(op,"EXEC")&&(num(&p,CFG_MAX_MS,&f->period)||f->period<CFG_MIN_MS)) return fail(err,cap,line,"EXEC interval must be 100..86400000 ms");
            p=space(p); end=p+strlen(p);
            if(end-p<2||*p!='"'||end[-1]!='"') return fail(err,cap,line,"expected final double-quoted value");
            ++p; *--end=0;
            if(strlen(p)>CFG_MAX_VALUE||(f->period&&!*p)) return fail(err,cap,line,"invalid or empty value");
            strcpy(f->value,p); ++c->count;
        } else return fail(err,cap,line,"unknown directive");
    }
    if(ferror(in)) return fail(err,cap,line,"read error");
    if(!c->w||!c->count) return fail(err,cap,line,"SIZE and at least one field required");
    for(i=0;i<c->count;++i) {
        f=&c->fields[i]; f->width=c->w-f->col+1;
        for(j=0;j<c->count;++j) if(i!=j&&f->row==c->fields[j].row) {
            unsigned col=c->fields[j].col;
            if(col==f->col) return fail(err,cap,line,"duplicate field coordinates");
            if(col>f->col&&col-f->col<f->width) f->width=col-f->col;
        }
        if(!f->period&&strlen(f->value)>f->width) return fail(err,cap,line,"TEXT overlaps next field or exceeds row");
        if(!f->period) { const unsigned char *s=(const unsigned char *)f->value; for(;*s;++s) if(*s<32||*s==127) return fail(err,cap,line,"TEXT contains control character"); }
        memset(f->cache,' ',f->width); f->cache[f->width]=0;
    }
    return 0;
}
/* Preserve original phase; missed intervals are skipped, never replayed. */
uint64_t config_next(uint64_t due,unsigned period,uint64_t now) {
    if(!period||now<due) return due;
    return now+(period-(now-due)%period);
}
int config_diff(const char *old,const char *newtext,unsigned width,unsigned *start,unsigned *length) {
    unsigned a=0,b=width;
    while(a<width && old[a]==newtext[a]) ++a;
    if(a==width) { *start=*length=0; return 0; }
    while(b>a && old[b-1]==newtext[b-1]) --b;
    *start=a; *length=b-a; return 1;
}

unsigned config_retry_delay(uint64_t start,uint64_t now,unsigned giveup) {
    uint64_t elapsed=now-start, limit=(uint64_t)giveup*1000u;
    if(!giveup) return CFG_RETRY_MS;
    if(elapsed>=limit) return 0;
    return limit-elapsed<CFG_RETRY_MS?(unsigned)(limit-elapsed):CFG_RETRY_MS;
}
