#include <dlfcn.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
 if(argc!=4)return 1;
 pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);
 int (*counts)(uint32_t,void *,size_t)=dlsym(RTLD_DEFAULT,"thread_selfcounts");
 void (*batch[2])(int);
 int (*prepare[2])(const char*,int,int*);
 int rev=getenv("REVERSE_ORDER")!=NULL;
 for(int k=0;k<2;k++){
    int j=k^rev;
    void *h=dlopen(argv[1+j],RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
    if(!h){puts(dlerror());abort();}
    batch[j]=dlsym(h,"batch");prepare[j]=dlsym(h,"prepare");
 }
 if(!counts||batch[0]==batch[1])abort();
 const char *names[]={"huff","islow","4x4","ifast","first58","refine58"};
 puts("function,blocks,flat,pairs,upstream,fork,speedup");
 for(int flat=0;flat<2;flat++){
    int n[2],nf[2];
    for(int j=0;j<2;j++) n[j]=prepare[j](argv[3],flat,&nf[j]);
    if(!n[0]||n[0]!=n[1]||nf[0]!=nf[1])abort();
    for(int i=0;i<(flat?4:6);i++){
        int pairs=0;
        uint64_t best[2]={UINT64_MAX,UINT64_MAX};
        for(int r=0;r<5000 && pairs<101;r++){
            int ok=1;
            uint64_t times[2];
            for(int k=0;k<2;k++){
                int j=(r+k+rev)&1;
                uint64_t a[4],b[4];
                if(counts(2,a,sizeof a))abort();
                batch[j](i);
                if(counts(2,b,sizeof b))abort();
                if(a[3]!=b[3]||a[1]==b[1])ok=0;
                times[j]=b[1]-a[1];
            }
            if(!ok||r<4)continue;
            pairs++;
            for(int j=0;j<2;j++)if(times[j]<best[j])best[j]=times[j];
        }
        if(!pairs)abort();
        printf("%s,%d,%d,%d,%.2f,%.2f,%.4f\n",names[i],n[0],nf[0],pairs,(double)best[0]/n[0],(double)best[1]/n[0],(double)best[0]/best[1]);
    }
 }
}
