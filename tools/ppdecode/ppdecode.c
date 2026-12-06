/* ppdecode - FFmpeg's own command-line program (fftools, FFmpeg 7.1.1, LGPL) built as a library, so
 * pphap can decode in its own process instead of reading frames from an ffmpeg.exe through a pipe.
 * PixelPress HAP 1.6.0. MIT for this file; the FFmpeg code it is linked with is LGPL 2.1 or later.
 *
 * pp_decode_run() runs exactly what `ffmpeg ARGS` would run (same options, same frame selection,
 * same colour conversion), except that each packet the output would have written - with
 * `-f rawvideo`, one whole frame - is handed to the callback instead. ffmpeg's signal handlers,
 * its Windows command-line reader and its DLL-path change are left out (tools/ppdecode/patch-fftools.py).
 * Only the pp_decode_* functions are exported; FFmpeg's own symbols stay inside this library, so
 * pphap's QuickTime writer (an older FFmpeg) can't clash with them. */
#include <stddef.h>
#include <stdint.h>
#include "libavutil/ffversion.h"

#if defined(_WIN32)
#define PP_EXPORT __declspec(dllexport)
#else
#define PP_EXPORT __attribute__((visibility("default")))
#endif

typedef int (*pp_frame_cb)(void* opaque, const uint8_t* data, size_t size);

int ppff_main(int argc, char** argv);   /* fftools/ffmpeg.c's main, renamed */
void ppff_request_stop(void);           /* what Ctrl-C does in ffmpeg */

static pp_frame_cb g_cb;
static void* g_opaque;

/* called from fftools/ffmpeg_mux.c in place of writing the packet; < 0 stops ffmpeg */
int ppff_hook_packet(const uint8_t* data, size_t size);
int ppff_hook_packet(const uint8_t* data, size_t size)
{
    return g_cb ? g_cb(g_opaque, data, size) : 0;
}

/* Runs once per process (ffmpeg keeps global state). Returns ffmpeg's exit code:
 * 0 = done, 255 = stopped by pp_decode_stop, anything else = error (messages went to stderr). */
PP_EXPORT int pp_decode_run(int argc, char** argv, pp_frame_cb cb, void* opaque)
{
    g_cb = cb;
    g_opaque = opaque;
    return ppff_main(argc, argv);
}

PP_EXPORT void pp_decode_stop(void)
{
    ppff_request_stop();
}

PP_EXPORT const char* pp_decode_version(void)
{
    return "ppdecode 1, FFmpeg " FFMPEG_VERSION;
}
