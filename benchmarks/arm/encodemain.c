#include <dlfcn.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long encoder(unsigned char *,int,int,int,int,unsigned char *,unsigned long);
static int (*counts)(uint32_t,void *,size_t);
static encoder *encode[2];
static int reverse;
static unsigned char photo[227*149*3], noise[512*512*3], result[2][4*512*512];
static int cmp(const void *a,const void *b)
{
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}

static void run(unsigned char *p,int w,int h,int q,int fast)
{
    double ratios[51];
    int pairs=0;
    for(int n=0;n<1500 && pairs<51;n++){
        unsigned long size[2];
        uint64_t cycles[2];
        int eligible=1;
        for(int j=0;j<2;j++){
            int k=(j+n+reverse)&1;
            uint64_t a[4],b[4];
            if(counts(2,a,sizeof a)) abort();
            size[k]=encode[k](p,w,h,q,fast,result[k],sizeof result[k]);
            if(counts(2,b,sizeof b)) abort();
            if(a[3]!=b[3] || a[1]==b[1]) eligible=0;
            cycles[k]=b[1]-a[1];
        }
        if(size[0]!=size[1] || memcmp(result[0],result[1],size[0])) abort();
        if(n>=4 && eligible) ratios[pairs++]=(double)cycles[0]/cycles[1];
    }
    if(pairs<5) abort();
    qsort(ratios,pairs,sizeof(double),cmp);
    printf("%s,%s,%d,%d,%.4f,%.4f,%.4f\n",p==photo?"testorig":"noise",
           fast?"fast":"accurate",q,pairs,ratios[pairs/10],ratios[pairs/2],
           ratios[9*pairs/10]);
    fflush(stdout);
}

int main(int argc,char **argv)
{
    if(argc!=4) return 1;
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);
    counts=dlsym(RTLD_DEFAULT,"thread_selfcounts");
    reverse=getenv("REVERSE_ORDER")!=NULL;
    for(int j=0;j<2;j++){
        int k=j^reverse;
        void *h=dlopen(argv[k+1],RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
        if(!h || !(encode[k]=dlsym(h,"encode"))) abort();
    }
    if(!counts || encode[0]==encode[1]) abort();
    FILE *f=fopen(argv[3],"rb");
    int w,h;
    if(!f || fscanf(f,"P6 %d %d 255",&w,&h)!=2 || w!=227 || h!=149 ||
       getc(f)!='\n' || fread(photo,1,sizeof photo,f)!=sizeof photo) abort();
    fclose(f);
    uint32_t seed=7123;
    for(size_t i=0;i<sizeof noise;i++){
        seed=1664525*seed+1013904223;
        noise[i]=seed>>24;
    }
    puts("image,dct,quality,pairs,p10,median,p90");
    for(int fast=0;fast<2;fast++){
        for(int q=75;q<=95;q+=20) run(photo,w,h,q,fast);
        for(int q=75;q<=95;q+=20) run(noise,512,512,q,fast);
    }
}
