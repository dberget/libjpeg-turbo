// Compare the same internal NEON entry points in two isolated Mach-O images.
#include <dlfcn.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct lib {
    void (*init)(unsigned);
    void (*reset)(void);
    void (*invoke)(int,int);
    void (*snapshot)(unsigned char *);
    void (*logical)(int,int,unsigned char *);
    const char **names;
};
static struct lib lib[2];
static unsigned char buf[2][160000];
static int (*counts)(uint32_t,void *,size_t);

static void load(int i, const char *path)
{
    void *h=dlopen(path,RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
    if (!h) { fprintf(stderr,"%s\n",dlerror()); exit(1); }
#define GET(sym) if (!(lib[i].sym=dlsym(h,#sym))) abort()
    GET(init); GET(reset); GET(invoke); GET(snapshot); GET(logical); GET(names);
#undef GET
}

static void check(int id, int w)
{
    for(int i=0;i<2;i++) {
        lib[i].reset();
        lib[i].invoke(id,w);
        lib[i].snapshot(buf[i]);
    }
    if(memcmp(buf[0],buf[1],sizeof buf[0])) {
        fprintf(stderr,"Mismatch in %s at width %d\n",lib[0].names[id],w);
        exit(1);
    }
}

static void measure(int id)
{
    const char *name=lib[0].names[id];
    int batch=strstr(name,"sample")||strstr(name,"convert") ? 16 : 512;
    uint64_t best[2]={UINT64_MAX,UINT64_MAX};
    int pairs=0;
    int reverse=getenv("REVERSE_ORDER")!=NULL;
    for(int n=0;n<2000 && pairs<101;n++) {
        uint64_t delta[2];
        int valid=1;
        for(int j=0;j<2;j++) {
            int i=(j+n+reverse)&1;
            uint64_t a[4],b[4];
            if(counts(2,a,sizeof a)) abort();
            for(int k=0;k<batch;k++) lib[i].invoke(id,1920);
            if(counts(2,b,sizeof b)) abort();
            if(b[3]!=a[3] || b[1]==a[1]) valid=0;
            delta[i]=b[1]-a[1];
        }
        if(n<4 || !valid) continue;
        pairs++;
        for(int i=0;i<2;i++) if(delta[i]<best[i]) best[i]=delta[i];
    }
    if(!pairs) { fprintf(stderr,"No P-core pairs for %s\n",name); exit(1); }
    printf("%s,%d,%.2f,%.2f,%.4f\n",name,pairs,(double)best[0]/batch,
           (double)best[1]/batch,(double)best[0]/best[1]);
    fflush(stdout);
}

int main(int argc,char **argv)
{
    if(argc!=3) return 1;
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);
    counts=dlsym(RTLD_DEFAULT,"thread_selfcounts");
    if(!counts) abort();
    for(int j=0;j<2;j++) {
        int i=getenv("REVERSE_ORDER") ? 1-j : j;
        load(i,argv[1+i]);
    }
    if(lib[0].invoke==lib[1].invoke) abort();
    for(int seed=1;seed<=4;seed++) {
        for(int i=0;i<2;i++) lib[i].init(seed);
        for(int id=0;lib[0].names[id];id++) {
            if(strcmp(lib[0].names[id],lib[1].names[id])) abort();
            check(id,256); check(id,1920); check(id,4096);
        }
    }
    for(int id=0;lib[0].names[id];id++) {
        const char *name=lib[0].names[id];
        if (!strstr(name,"sample") && !strstr(name,"convert")) continue;
        for(int w=strstr(name,"fancy") ? 8 : 1;w<=260;w++) {
            for(int i=0;i<2;i++) {
                memset(buf[i],0,4096);
                lib[i].reset();
                lib[i].invoke(id,w);
                lib[i].logical(id,w,buf[i]);
            }
            if(memcmp(buf[0],buf[1],4096)) {
                fprintf(stderr,"Tail mismatch in %s width %d\n",name,w);
                return 1;
            }
        }
    }
    if(getenv("CHECK_ONLY")) return 0;
    puts("function,pairs,upstream_cycles,fork_cycles,speedup");
    for(int id=0;lib[0].names[id];id++) measure(id);
}
