#!/usr/bin/env python3
"""PixelPress HAP 1.6.0 (packet hook takes the AVPacket since 1.7.0): patches FFmpeg 7.1.1's fftools so ffmpeg can run inside pphap (ppdecode).
Usage: patch-fftools.py <FFmpeg source dir>. Idempotent. Every change is inside #ifdef PPDECODE, so
the same files still build the normal ffmpeg program. LGPL: these patched files ship in the source zip."""
import sys, pathlib

root = pathlib.Path(sys.argv[1]) / 'fftools'
MARK = '/* PixelPress ppdecode */'

def patch(name, pairs):
    p = root / name
    s = p.read_text(encoding='utf-8')
    if MARK in s:
        return
    for old, new in pairs:
        if s.count(old) != 1:
            sys.exit(f'{name}: expected one match for {old[:60]!r}, found {s.count(old)} (FFmpeg 7.1.1 only)')
        s = s.replace(old, new)
    p.write_text(MARK + '\n' + s, encoding='utf-8')

# ffmpeg.c: main -> ppff_main; no signal handlers; a stop call that does what Ctrl-C does
patch('ffmpeg.c', [
    ('int main(int argc, char **argv)\n{',
     '#ifdef PPDECODE\nint ppff_main(int argc, char **argv);\nint ppff_main(int argc, char **argv)\n#else\nint main(int argc, char **argv)\n#endif\n{'),
    ('void term_init(void)\n{',
     '#ifdef PPDECODE\nvoid term_init(void) {}   /* pphap keeps its own Ctrl-C handling */\n'
     'void ppff_request_stop(void);\nvoid ppff_request_stop(void)\n{\n    received_sigterm = SIGTERM;\n    received_nb_signals++;\n}\n'
     'static av_unused void term_init_ffmpeg(void)\n#else\nvoid term_init(void)\n#endif\n{'),
])

# cmdutils.c: use the arguments pphap passes (UTF-8), not the process's command line; no DLL-path change
patch('cmdutils.c', [
    ('#if HAVE_COMMANDLINETOARGVW && defined(_WIN32)',
     '#if HAVE_COMMANDLINETOARGVW && defined(_WIN32) && !defined(PPDECODE)'),
    ('#if HAVE_SETDLLDIRECTORY && defined(_WIN32)\n    /* Calling SetDllDirectory',
     '#if HAVE_SETDLLDIRECTORY && defined(_WIN32) && !defined(PPDECODE)\n    /* Calling SetDllDirectory'),
])

# ffmpeg_mux.c: each packet goes to pphap instead of the output file
patch('ffmpeg_mux.c', [
    ('    ret = av_interleaved_write_frame(s, pkt);\n    if (ret < 0) {\n        av_log(ost, AV_LOG_ERROR,\n               "Error submitting a packet to the muxer: %s\\n",',
     '#ifdef PPDECODE\n    {\n        extern int ppff_hook_packet(AVPacket *pkt);\n'
     '        ret = ppff_hook_packet(pkt) < 0 ? AVERROR_EXIT : 0;\n'
     '        av_packet_unref(pkt);\n        if (ret < 0)\n            goto fail;\n        return 0;\n    }\n#endif\n'
     '    ret = av_interleaved_write_frame(s, pkt);\n    if (ret < 0) {\n        av_log(ost, AV_LOG_ERROR,\n               "Error submitting a packet to the muxer: %s\\n",'),
])
print('fftools patched for ppdecode')
