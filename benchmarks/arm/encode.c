/* In-memory, baseline JPEG compression using each library's own dispatch. */
#include <stdio.h>
#include <stdlib.h>
#include <jpeglib.h>

unsigned long encode(unsigned char *pixels, int w, int h, int quality, int fast,
                     unsigned char *dst, unsigned long capacity)
{
    struct jpeg_compress_struct c;
    struct jpeg_error_mgr err;
    c.err = jpeg_std_error(&err);
    jpeg_create_compress(&c);
    unsigned char *out = dst;
    jpeg_mem_dest(&c, &out, &capacity);
    c.image_width = w;
    c.image_height = h;
    c.input_components = 3;
    c.in_color_space = JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, quality, TRUE);
    c.dct_method = fast ? JDCT_IFAST : JDCT_ISLOW;
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < c.image_height) {
        JSAMPROW row = pixels + 3 * w * c.next_scanline;
        jpeg_write_scanlines(&c, &row, 1);
    }
    jpeg_finish_compress(&c);
    jpeg_destroy_compress(&c);
    if (out != dst) abort();
    return capacity;
}
