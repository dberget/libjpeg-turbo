#include "simd/jsimdint.h"
#include "simd/arm/jchuff.h"

static JCOEF blocks[4096][64];
static JCOEF q[4096][64];
static int count;
static JSAMPLE pixels[8][512];
static JSAMPROW rows[8];
static c_derived_tbl codes;

int prepare(const char *path, int flat, int *nflat)
{
    struct jpeg_decompress_struct c;
    struct jpeg_error_mgr err;
    c.err=jpeg_std_error(&err);
    jpeg_create_decompress(&c);
    FILE *f=fopen(path,"rb");
    if(!f) abort();
    jpeg_stdio_src(&c,f);
    jpeg_read_header(&c,TRUE);
    jvirt_barray_ptr *planes=jpeg_read_coefficients(&c);
    count=*nflat=0;
    for(int i=0;i<c.num_components;i++){
        jpeg_component_info *ci=c.comp_info+i;
        for(unsigned y=0;y<ci->height_in_blocks && count<4096;y++){
            JBLOCKROW row=(*c.mem->access_virt_barray)((j_common_ptr)&c,planes[i],y,1,FALSE)[0];
            for(unsigned x=0;x<ci->width_in_blocks && count<4096;x++){
                int ac=0;
                for(int j=0;j<64;j++){
                    q[count][j]=ci->quant_table->quantval[j];
                    blocks[count][j]=flat && j?0:row[x][j];
                    if(j) ac|=blocks[count][j];
                }
                count++;
                if(!ac) (*nflat)++;
            }
        }
    }
    jpeg_finish_decompress(&c);
    jpeg_destroy_decompress(&c);
    fclose(f);
    for(int j=0;j<8;j++) rows[j]=pixels[j];
    for(int j=0;j<256;j++){codes.ehufco[j]=j;codes.ehufsi[j]=9;}
    return count;
}
void batch(int what){
    working_state state={0};
    UJCOEF vals[128];
    size_t bits[2];
    for(int i=0;i<count;i++){
        switch(what){
        case 0: state.cur.free_bits=64;state.cur.put_buffer=0;
            jsimd_huff_encode_one_block_neon(&state,rows[0],blocks[i],0,&codes,&codes); break;
        case 1: jsimd_idct_islow_neon(q[i],blocks[i],rows,0); break;
        case 2: jsimd_idct_4x4_neon(q[i],blocks[i],rows,0); break;
        case 3: jsimd_idct_ifast_neon(q[i],blocks[i],rows,0); break;
        case 4: jsimd_encode_mcu_AC_first_prepare_neon(blocks[i],jpeg_natural_order+6,58,1,vals,bits); break;
        case 5: jsimd_encode_mcu_AC_refine_prepare_neon(blocks[i],jpeg_natural_order+6,58,1,vals,bits); break;
        }
    }
}
