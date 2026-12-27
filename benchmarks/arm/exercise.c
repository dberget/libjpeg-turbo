// Built separately with the private headers and static archive of each tree.
#include "simd/jsimdint.h"
#include "simd/arm/jchuff.h"

enum { STRIDE=4*4096+256 };
static JSAMPLE input[10][STRIDE], result[8][STRIDE];
static JSAMPROW rows[10], outrows[8];
static JSAMPARRAY dst=outrows, planes[3], outputs[3];
static DCTELEM work[64], divs[256];
static ISLOW_MULT_TYPE mult[64];
static JCOEF coef[64];
static UJCOEF vals[256];
static size_t bits[16];
static working_state state;
static c_derived_tbl codes;
static int used;

void init(unsigned seed)
{
    for(int i=0;i<10;i++) {
        rows[i]=input[i];
        for(int j=0;j<STRIDE;j++) {
            seed=1664525*seed+1013904223;
            rows[i][j]=seed>>24;
        }
    }
    for(int i=0;i<8;i++) outrows[i]=result[i];
    for(int i=0;i<3;i++) {
        planes[i]=rows+2*i;
        outputs[i]=outrows+i;
    }
    for(int i=0;i<64;i++) {
        coef[i]=(int)(rows[0][i] % 63)-31;
        mult[i]=1+i%8;
        divs[i]=(DCTELEM)0x8000;
        divs[i+64]=4;
        divs[i+192]=-2;
    }
    for(int i=0;i<256;i++) {
        codes.ehufco[i]=i;
        codes.ehufsi[i]=9;
    }
}

void reset(void)
{
    memset(result,0x5a,sizeof result);
    memset(work,0,sizeof work);
    memset(vals,0,sizeof vals);
    memset(bits,0,sizeof bits);
    used=0;
    state.cur.put_buffer=0;
    state.cur.free_bits=64;
}

void snapshot(unsigned char *p)
{
#define COPY(x) do { memcpy(p,&(x),sizeof(x)); p+=sizeof(x); } while(0)
    COPY(result); COPY(work); COPY(vals); COPY(bits); COPY(used);
    COPY(state.cur.free_bits); COPY(state.cur.put_buffer);
#undef COPY
}

#include "calls.h"

// Ignore unused row padding in tail cases. Only compare the logical pixels.
void logical(int id,int w,unsigned char *p)
{
    const char *name=names[id];
    if (strstr(name,"_gray_convert")) {
        memcpy(p,result[0],w);
    } else if (strstr(name,"_ycc_convert")) {
        for (int i=0;i<3;i++) memcpy(p+i*w,result[i],w);
    } else if (strstr(name,"_convert") || strstr(name,"merged_upsample")) {
        int stride=strstr(name,"565") ? 2 :
                   (strstr(name,"rgbx") || strstr(name,"bgrx") ||
                    strstr(name,"xrgb") || strstr(name,"xbgr")) ? 4 : 3;
        int n=strstr(name,"h2v2") ? 2 : 1;
        for (int i=0;i<n;i++) memcpy(p+i*w*stride,result[i],w*stride);
    } else if (strstr(name,"_downsample")) {
        memcpy(p,result[0],8*((w+15)/16));
    } else if (strstr(name,"_upsample")) {
        int n=strstr(name,"v2") ? 2 : 1;
        for(int i=0;i<n;i++) memcpy(p+i*w,result[i],w);
    }
}
