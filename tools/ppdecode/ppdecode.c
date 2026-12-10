/* ppdecode - FFmpeg's own command-line program (fftools, FFmpeg 7.1.1, LGPL) built as a library, so
 * pphap can decode in its own process instead of reading frames from an ffmpeg.exe through a pipe.
 * PixelPress HAP 1.6.0 (API 2 since 1.7.0). MIT for this file; the FFmpeg code it is linked with is
 * LGPL 2.1 or later.
 *
 * pp_decode_run2() runs exactly what `ffmpeg ARGS` would run (same options, same frame selection,
 * same colour conversion), except that each packet the output would have written is handed to pphap
 * instead. pphap asks for `-c:v wrapped_avframe -pix_fmt argb -f rawvideo NUL`, so each packet holds ffmpeg's
 * own ARGB picture: the callback gets its pixels and a token (a reference to the picture, not a copy),
 * and pphap gives the token back with pp_decode_release() once its encoder has copied the picture.
 * ffmpeg's signal handlers, its Windows command-line reader and its DLL-path change are left out
 * (tools/ppdecode/patch-fftools.py). Only the pp_decode_* functions are exported; FFmpeg's own symbols
 * stay inside this library, so pphap's QuickTime writer (an older FFmpeg) can't clash with them. */
#include <stddef.h>
#include <stdint.h>
#include "libavcodec/packet.h"
#include "libavutil/ffversion.h"
#include "libavutil/frame.h"
#include "libavutil/pixfmt.h"

#if defined(_WIN32)
#define PP_EXPORT __declspec(dllexport)
#else
#define PP_EXPORT __attribute__((visibility("default")))
#endif

/* return 0 = pphap keeps the picture (and releases the token later), 1 = not kept, < 0 = stop */
typedef int (*pp_frame_cb)(void* opaque, const uint8_t* data, size_t stride, int width, int height, void* token);

int ppff_main(int argc, char** argv);   /* fftools/ffmpeg.c's main, renamed */
void ppff_request_stop(void);           /* what Ctrl-C does in ffmpeg */

static pp_frame_cb g_cb;
static void* g_opaque;

/* called from fftools/ffmpeg_mux.c in place of writing the packet; < 0 stops ffmpeg */
int ppff_hook_packet(AVPacket* pkt);
int ppff_hook_packet(AVPacket* pkt)
{
    const AVFrame* src;
    AVFrame* f;
    int r;
    if (!g_cb) return 0;
    if (!pkt->data || pkt->size != (int)sizeof(AVFrame)) return -1;   /* not a wrapped_avframe packet */
    src = (const AVFrame*)pkt->data;
    if (src->format != AV_PIX_FMT_ARGB || !src->data[0] || src->linesize[0] <= 0) return -1;
    f = av_frame_clone(src);   /* a new reference to the same picture: no copy */
    if (!f) return -1;
    r = g_cb(g_opaque, f->data[0], (size_t)f->linesize[0], f->width, f->height, f);
    if (r != 0) av_frame_free(&f);
    return r < 0 ? -1 : 0;
}

/* Runs once per process (ffmpeg keeps global state). Returns ffmpeg's exit code:
 * 0 = done, 255 = stopped by pp_decode_stop, anything else = error (messages went to stderr). */
PP_EXPORT int pp_decode_run2(int argc, char** argv, pp_frame_cb cb, void* opaque)
{
    g_cb = cb;
    g_opaque = opaque;
    return ppff_main(argc, argv);
}

PP_EXPORT void pp_decode_release(void* token)
{
    AVFrame* f = (AVFrame*)token;
    av_frame_free(&f);
}

PP_EXPORT void pp_decode_stop(void)
{
    ppff_request_stop();
}

PP_EXPORT const char* pp_decode_version(void)
{
    return "ppdecode 2, FFmpeg " FFMPEG_VERSION;
}
