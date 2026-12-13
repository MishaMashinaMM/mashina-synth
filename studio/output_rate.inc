/* SPDX-License-Identifier: GPL-3.0-only
 * Fixed output boundary for the STUDIO host probe. All track synthesis,
 * mixer and buses execute at FS; output is always 44100 stereo frames/s.
 */
#if FS != 22050 && FS != 44100
#error Unsupported STUDIO sample rate
#endif
#define STUDIO_OUTPUT_RATE 44100u
#define STUDIO_OUTPUT_RATIO (STUDIO_OUTPUT_RATE / FS)
#define STUDIO_OUTPUT_FRAMES (CTL * STUDIO_OUTPUT_RATIO)
typedef struct { int32_t prev[2]; } studio_output_state;

static void studio_expand(studio_output_state *state, const int32_t *in,
                          int32_t *out, unsigned frames)
{
#if FS == 22050
    for (unsigned i=0; i<frames; ++i) {
        for (unsigned c=0; c<2; ++c) {
            const int32_t x=in[2*i+c], prev=state->prev[c];
            /* Causal interpolation, one output-sample group delay.
             * Wide sum avoids overflow; state persists across blocks. */
            out[4*i+c]=(int32_t)(((int64_t)prev+x)/2);
            out[4*i+2+c]=x;
            state->prev[c]=x;
        }
    }
#else
    (void)state;
    memcpy(out,in,2*frames*sizeof(*out));
#endif
}
static void studio_output_block(studio_output_state *state,int32_t *out)
{
    int32_t mixed[2*CTL];
    mix_block(mixed,CTL);
    studio_expand(state,mixed,out,CTL);
}
