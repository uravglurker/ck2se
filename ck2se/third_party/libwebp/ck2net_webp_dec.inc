// libwebp decoder sources compiled as one translation unit by the ck2net plugin.
#ifndef HAVE_CONFIG_H
#define HAVE_CONFIG_H 1
#endif

extern "C" {
#include "src/dec/alpha_dec.c"
#include "src/dec/buffer_dec.c"
#include "src/dec/frame_dec.c"
#include "src/dec/idec_dec.c"
#include "src/dec/io_dec.c"
#include "src/dec/quant_dec.c"
#include "src/dec/tree_dec.c"
#include "src/dec/vp8_dec.c"
#include "src/dec/vp8l_dec.c"
#include "src/dec/webp_dec.c"
}
