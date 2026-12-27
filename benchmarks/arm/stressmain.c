#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>
static unsigned char data[2][4096] __attribute__((aligned(16)));
int main(int argc, char **argv){
 if(argc!=3) return 1;
 void *lib[2];
 for(int j=0;j<2;j++){
   lib[j]=dlopen(argv[1+j],RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
   if(!lib[j]){puts(dlerror());return 1;}
 }
 for(int mode=0;mode<2;mode++){
   const char *name=mode?"check565":"check_block";
   void (*f[2])(unsigned,void *);
   for(int j=0;j<2;j++) if(!(f[j]=dlsym(lib[j],name))) abort();
   if(f[0]==f[1])abort();
   for(unsigned i=0;i<(mode?65536:131072);i++){
     for(int j=0;j<2;j++) f[j](i,data[j]);
     if(memcmp(data[0],data[1],4096)){
       for(int k=0;k<4096;k++) if(data[0][k]!=data[1][k]){
         printf("%s mismatch case %u offset %d %u %u\n",name,i,k,data[0][k],data[1][k]);return 1;
       }
     }
   }
   printf("%s passed\n",name);
 }
}
