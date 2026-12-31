// libwebp dsp sources compiled as one translation unit by the ck2net plugin.
#ifndef HAVE_CONFIG_H
#define HAVE_CONFIG_H 1
#endif

extern "C" {
#include "src/dsp/alpha_processing.c"
#include "src/dsp/cpu.c"
#include "src/dsp/dec.c"
#include "src/dsp/dec_clip_tables.c"
#include "src/dsp/filters.c"
#include "src/dsp/lossless.c"
#include "src/dsp/rescaler.c"
#include "src/dsp/upsampling.c"
#include "src/dsp/yuv.c"
}
