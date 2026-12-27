#include <dlfcn.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef void convert(unsigned char **,unsigned,short *);
static unsigned char samples[8][1920],*rows[8];
static short out[2][64];
static int cmp(const void *a,const void *b) {
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}
int main(int argc,char **argv) {
    if(argc!=3) return 1;
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);
    int (*counts)(uint32_t,void *,size_t)=dlsym(RTLD_DEFAULT,"thread_selfcounts");
    int reverse=getenv("REVERSE_ORDER")!=NULL;
    convert *fn[2];
    for(int i=0;i<2;i++) {
        int k=i^reverse;
        void *h=dlopen(argv[k+1],RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
        if(!h) abort();
        convert *(*get)(void)=dlsym(h,"get_converter");
        if(!get || !(fn[k]=get())) abort();
    }
    if(!counts || fn[0]==fn[1]) abort();
    unsigned seed=7123;
    for(int j=0;j<8;j++){
        rows[j]=samples[j];
        for(int x=0;x<1920;x++){
            seed=seed*1664525+1013904223;
            rows[j][x]=seed>>24;
        }
    }
    for(int x=0;x<1920;x+=8){
        for(int k=0;k<2;k++) fn[k](rows,x,out[k]);
        if(memcmp(out[0],out[1],sizeof out[0])) abort();
    }
    puts("step,pairs,upstream_cycles,fork_cycles,best_ratio,p10,median,p90");
    for(int step=0;step<=8;step+=8) {
        double ratios[501];
        uint64_t best[2]={UINT64_MAX,UINT64_MAX};
        int pairs=0;
        for(int n=0;n<200000 && pairs<501;n++) {
            uint64_t dt[2];
            int valid=1;
            for(int j=0;j<2;j++) {
                int k=(j+n+reverse)&1;
                uint64_t a[4],b[4];
                if(counts(2,a,sizeof a)) abort();
                for(int x=0;x<240;x++) fn[k](rows,x*step,out[0]);
                if(counts(2,b,sizeof b)) abort();
                if(a[3]!=b[3] || a[1]==b[1]) valid=0;
                dt[k]=b[1]-a[1];
            }
            if(n<4 || !valid) continue;
            for(int i=0;i<2;i++) if(dt[i]<best[i]) best[i]=dt[i];
            ratios[pairs++]=(double)dt[0]/dt[1];
        }
        if(pairs!=501) { fprintf(stderr,"Insufficient performance-core samples\n"); return 1; }
        qsort(ratios,pairs,sizeof(double),cmp);
        printf("%d,%d,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f\n",step,pairs,
               best[0]/240.,best[1]/240.,(double)best[0]/best[1],
               ratios[50],ratios[250],ratios[450]);
    }
}
