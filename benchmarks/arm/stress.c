/* Compile twice against the two private sets of headers and archives. */
#include "simd/jsimdint.h"
#include "simd/arm/jchuff.h"

#ifdef HAS_FUSED
extern void jsimd_convsamp_ifast_neon(JSAMPARRAY, JDIMENSION, DCTELEM *);
#endif

typedef struct {
    unsigned char pixels[4][8][16], stream[1024];
    UJCOEF values[2][128];
    JCOEF q[64];
    size_t flags[3], put;
    int eob, used, free_bits;
    DCTELEM fast[64], accurate[64], separate[64], centered[64];
} Record;

void check_block(unsigned n, Record *r)
{
    JCOEF x[64];
    ISLOW_MULT_TYPE mul[64];
    DCTELEM divs[256], work[64];
    JSAMPROW rows[8];
    unsigned seed=n;
    working_state state={0};
    c_derived_tbl codes={0};
    memset(r,0,sizeof(*r));
    for (int i=0;i<64;i++) {
        seed=1664525*seed+1013904223;
        x[i]=0;
        mul[i]=n<65536?1:1+(seed%255);
        work[i]=seed>>16;
        divs[i]=seed;
        divs[64+i]=seed>>8;
        divs[128+i]=0;
        divs[192+i]=(seed>>24)%16;
    }
    x[0]=n;
    if (n>=65536) {
        int k=n%64;
        for (int i=1;i<=k;i++)
            x[1+((i*17+n)%63)]=work[i];
    }
    for(int i=0;i<4;i++) {
        for(int j=0;j<8;j++) rows[j]=r->pixels[i][j];
        if(i==0) jsimd_idct_ifast_neon(mul,x,rows,3);
        if(i==1) jsimd_idct_islow_neon(mul,x,rows,3);
        if(i==2) jsimd_idct_4x4_neon(mul,x,rows,3);
        if(i==3) jsimd_idct_2x2_neon(mul,x,rows,3);
    }
    JSAMPLE samples[8][16];
    unsigned col=n%9;
    for(int j=0;j<8;j++) {
        rows[j]=samples[j];
        for(int k=0;k<8;k++) {
            int i=8*j+k;
            rows[j][col+k]=n<256?n:n<512?((n>>k)&1)*255:work[i]>>8;
        }
    }
    jsimd_convsamp_neon(rows,col,r->centered);
    memcpy(r->accurate,r->centered,sizeof r->accurate);
    memcpy(r->separate,r->centered,sizeof r->separate);
    jsimd_fdct_ifast_neon(r->separate);
#ifdef HAS_FUSED
    jsimd_convsamp_ifast_neon(rows,col,r->fast);
#else
    memcpy(r->fast,r->accurate,sizeof r->fast);
    jsimd_fdct_ifast_neon(r->fast);
#endif
    jsimd_fdct_islow_neon(r->accurate);
    jsimd_quantize_neon(r->q,divs,work);
    int len=n%3==0?63:n%3==1?58:1+n%63;
    int start=64-len;
    jsimd_encode_mcu_AC_first_prepare_neon(work,jpeg_natural_order+start,len,n%14,r->values[0],r->flags);
    r->eob=jsimd_encode_mcu_AC_refine_prepare_neon(work,jpeg_natural_order+start,len,n%14,r->values[1],r->flags+1);
    for(int i=0;i<256;i++) {
        seed=1664525*seed+1013904223;
        unsigned len=1+(seed>>28);
        codes.ehufco[i]=(seed>>4)&((1u<<len)-1);
        codes.ehufsi[i]=len;
    }
    for(int i=0;i<64;i++) x[i]%=1024;
    state.cur.free_bits=n%65;
    state.cur.put_buffer=0x33;
    r->used=jsimd_huff_encode_one_block_neon(&state,r->stream,x,(int)(n%2048)-1024,&codes,&codes)-r->stream;
    r->put=state.cur.put_buffer;
    r->free_bits=state.cur.free_bits;
}

void check565(unsigned n,unsigned char *out)
{
    JSAMPLE a[256], b[256], c[256];
    JSAMPROW y=a, cb=b, cr=c;
    JSAMPARRAY planes[]={&y,&cb,&cr};
    for(int i=0;i<256;i++) { a[i]=i; b[i]=n; c[i]=n>>8; }
    jsimd_ycc_rgb565_convert_neon(256,planes,0,&out,1);
}
