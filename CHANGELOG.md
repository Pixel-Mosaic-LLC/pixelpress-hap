# PixelPress HAP changelog

## 1.7.2 — 2026-12-16 — fix
- **After Effects output-module summary:** "GPU: on, but not used" (Hap R at Normal / High with Use GPU on)
  is now two short lines; the one long line was cut off in the Mac summary box.
- Checked on the Mac (kit 48, After Effects 2026 + Media Encoder 2026, 1.7.1): every Hap type, Fast / Normal /
  High, Use GPU on / off, noise and chunk count give the expected files; Hap R at Normal with Use GPU on is
  byte-identical to Use GPU off in both apps.

## 1.7.1 — 2026-12-15 — fixes: GPU Hap R file size, version and wording (test builds only; released as 1.7.2)
- **"Use GPU" says what it does for Hap R.** Hap R uses the GPU only at Quality Fast (Normal and High (slow)
  always encode on the CPU), but the setting just said On. Now: Premiere / Media Encoder and the Mac After
  Effects dialog show "On (Hap R: Fast quality only)" and a fuller tooltip; the Windows After Effects dialog
  has a note under the setting; the After Effects output-module summary says "GPU: on, but not used" for
  Hap R at Normal / High.
- **license.txt's heading said 1.6.0** in 1.7.0. The installer build now stops if license.txt's heading or
  pphap's version doesn't match the installer version, and the installer's major / minor / patch parts
  now come from the version (they had been left at 1.5.0).
- **Versions and names the user sees are right everywhere.** The Windows plugins' file properties said
  version 1.0.0.1, company "10BitFx" and copyright 2019 (left from the NotchLC template the plugin came
  from); the Premiere plugin had no version at all; the Mac plugins' Info.plists had empty version fields;
  the After Effects options dialog on Windows was titled "PPHAP Options"; After Effects' internal plugin
  name was "NotchLC". All now say PixelPress HAP 1.7.1 / Pixel Mosaic LLC, taken from the one version in
  installer/CodecInstaller.cmake.
- The test player (tools/player) is no longer part of this repository.
- **Hap R on the GPU: much smaller files on grainy flat areas.** In the GPU re-run benchmark the GPU's Hap R
  files of cgi_fractal were 2.3x the CPU encoder's (302 vs 134 MB/s). Most of that clip is a flat colour with
  +-1-level render grain: the GPU kept the grain exactly, so no two blocks were alike and Snappy couldn't
  shrink them, while the CPU's Fast encoder drops it. Fast on the GPU now encodes a block that is only noise
  around one colour (every channel within 1 level of the block's mean, no slope) as that colour. Measured on
  single 4K frames (CPU / GPU before / GPU now, Snappy MB and dB): cgi_fractal grain 1.65 / 4.78 / 0.84 MB at
  55.6 / 99 / 55.6 dB; cgi_fractal detail 5.01 / 5.47 / 4.63 MB at 33.4 / 35.8 / 35.8 dB; gradient_color 4.28 /
  3.96 / 3.16 MB at 60.1 / 64.3 / 59.8 dB; bbb 6.59 / 6.44 MB (GPU before / now); graphics and noise unchanged.
  Same file every run, and the same bytes from the subgroup shader. Best (pphap -gpu_quality best) is unchanged.
  Kit 46 (RTX 4000 Ada, 30-frame 4K clips, 1.7.0 GPU / 1.7.1 GPU / 1.7.1 CPU, MB): cgi_fractal grain 143.5 / 25.2 /
  49.5; cgi_fractal detail 184.7 / 130.6 / 151.5 (worst frame 24.5 / 24.5 / 22.9 dB); gradient_color 118.5 / 95.8 /
  128.7 (59.8 vs CPU 60.0 dB); graphics 20.9 / 20.9 / 21.1; bbb 199.2 / 194.3 / 197.7. GPU speed unchanged; two
  runs identical on every clip.

## 1.7.0 — 2026-12-10 — decoder: no frame copies, video decoding on the GPU, writer thread, CPU / GPU split, Hap / Hap Alpha on the GPU, timing report
- **GPU only by default (no CPU-help trial).** Kit 41 (i7-13700K + RTX 3080) and the RTX 3060 laptop: the CPU
  never made GPU encoding faster (Hap R: 535 ms a frame on the CPU, ~19 ms of GPU work), while the trial
  cost speed and made Hap R files differ from run to run. With the GPU on,
  frames now wait for it; the CPU takes only frames no GPU can take. `PPHAP_GPU_SPLIT=trial` still runs
  the measured trial (for testing on many-core workstations); `always` / `never` as before.
  Kits 41 / 42 on the RTX 3080, 4K, against 1.6.0: Hap 57 -> 97 fps, Hap Alpha 55 -> 90, Hap Q 47 -> 64,
  Hap R 40 -> 51; Hap / Hap Alpha / Hap Q files identical to the CPU encoder's, Hap R the same every run
  (48.42 dB).
- **GPU frame-size check counts the padding.** A frame goes to a GPU only if it fits in one of that GPU's
  storage buffers (some allow 128 MB, about an 8K frame); the check used the frame's own size, but the
  buffer holds it padded to whole 4x4 blocks, so a frame just under the limit could overrun it. Checked:
  8K Hap / Hap Q on the GPU = the CPU; 1x1 to 7x9 frames in every flavour; no Vulkan driver at all falls
  back to the CPU with the same files.
- **An error now ends pphap at once.** `die()` (bad input, output that can't be created, ...) used
  `exit()`, which on Windows unloads DLLs while the decoder's thread may still be in ppdecode: an error
  could hang an unattended encode instead of returning exit code 1. It now flushes its output and ends
  the process directly (`_Exit`). The frame loop also catches any exception (not only std ones), so the
  writer thread is always joined.
- **Hap R on the GPU, Fast: one endpoint-nudge round instead of two.** Kit 39 (RTX 3060 Laptop, 4K, 10
  settings): 21.3 fps instead of 19.0 (+12%) for 48.42 dB instead of 48.55 (the CPU encoder: 48.46 dB),
  worst channel error unchanged at 44 (CPU 59). Best keeps two rounds and no early exit (14.2 fps,
  48.96 dB). Turning off the 3-subset search was faster still (up to 33.7 fps) but more than doubled the
  worst error (108-113), so it stays on.
- **Hap R on the GPU gives the same file every run.** On an RTX 3060 Laptop, 1.7.0 test builds gave
  two slightly different versions of some frames from run to run (7-174 of 518,400 4K blocks, no
  measurable picture difference): the driver may compile the shader into copies that round a few sums
  differently, and blocks on a tie between two encodings then went either way. Every float operation in
  the BC7 shader is now marked NoContraction (`scripts/spirv-no-contraction.py`, the same as GLSL
  `precise`, which the Hap and Hap Q shaders already used), and length / normalize are written out.
  Confirmed on that card (kits 37, 38: 3 runs each identical as default, minimal and Best), for about
  2-3% of Hap R GPU speed.
- **Hap R subgroup shader, off by default (`PPHAP_GPU_SUBGROUPS=1` to try it).** Where the GPU runs 16
  or more lanes in step, each block's 16 lanes wait only for each other and hand partition picks and the
  refinement's best try over directly (clustered min / shuffle) instead of lane 0 scanning shared
  memory. Same choices, same tie-breaks: byte for byte the shared-memory shader's files (lavapipe at 16
  and 32 lanes; RTX 3060 Laptop). It was ~5% slower on the RTX 3060 Laptop (more registers per lane),
  so it stays a test option. Vulkan 1.1 is asked for where available; the GPU line says "Hap R in
  N-lane subgroups" when it is used.
- **Frames go from ffmpeg's colour conversion to the encoder without being copied.** ppdecode 2 asks
  ffmpeg for its frames wrapped (`-c:v wrapped_avframe`) instead of copied into packets, and hands pphap
  a reference to each picture, which goes back to ffmpeg once the encoder has copied it. Two 33 MB copies
  less per 4K frame. The output stays `-f rawvideo`, so ffmpeg's frame timing is unchanged (constant rate,
  duplicating or dropping frames as before). Files are identical to 1.5.0 / 1.6.0's.
- **`-hwdec on`** (or `PPHAP_HWDEC=on`): H.264 / HEVC / VP9 / AV1 sources are decoded by the graphics
  card's video decoder (D3D11VA on Windows, VideoToolbox on Mac), freeing the CPU for encoding. On Windows
  it uses the GPU `-gpu` would (the named one, else the strongest), found among the display adapters by
  name - never just the first adapter. Other sources, or a card that can't, decode on the CPU as before.
  Off by default until it is shown to give identical files on real cards.
- **`PPHAP_TIMING=1`**: a report of where an encode waits (for decoded frames, for encoded frames,
  writing) and, with the GPU, the time per GPU frame and how often every GPU slot was busy - to find
  what holds 4K Hap Q with the GPU near 47 fps.
- **The file is written on its own thread.** Writing took 22-41% of the time on a laptop (on the thread
  that hands frames to the encoders, so nothing new started while a frame was written); now new frames
  keep being handed out while earlier ones are written, still in order.
- **Smarter CPU / GPU split.** With `-gpu on`, a frame that found every GPU slot busy always went to the
  CPU; on a laptop's Hap Q (CPU about 5x slower than the GPU) those slow CPU frames held up every frame
  behind them, so "CPU + GPU" ran at 22 fps against 30 with the GPU alone. pphap now measures how long a
  frame takes on each and, when a CPU frame would hold things up, waits for a GPU slot instead. Where the
  CPU keeps up (e.g. Hap R on a desktop CPU), both still work at once. `PPHAP_GPU_SPLIT=always` gives the
  old behaviour (tests). Which engine encodes a frame doesn't change Hap Q's bytes; the timing report
  shows the measured frame times and how many frames waited.
- **Hap and Hap Alpha on the GPU** (`-gpu on|auto`), side by side with the CPU like Hap Q, with the same bytes
  as the CPU: a new compute shader (`codec/shaders/bc1_encode.comp`) ports rgbcx's BC1 encoder for the three
  quality settings (levels 5 / 10 / 18) and its BC4 alpha encoder, with the CPU's float order, no fused
  multiply-adds, exact division and rgbcx's own tables and constants (exported at start-up). Checked block by
  block against the CPU on ~1.7 million blocks (synthetic and real, 4K, odd sizes) and through pphap on every
  quality. Needs a GPU with 64-bit float support (as Hap Q); `PPHAP_GPU_NO_HAP=1` keeps them on the CPU.
- **No RGBA copy before the GPU.** With the GPU on, pphap keeps each decoded frame until its encode is done
  and the GPU reads it directly (turning ARGB into RGBA and padding odd sizes while copying it in); the copy
  the CPU encoders need is made only for frames that end up on the CPU (`PPHAP_KEEP_FRAMES=0`: copy first).
- **GPU timing measured on the GPU** (`PPHAP_TIMING=1`): copy in, encoding and copy out per frame from Vulkan
  timestamps. Speed settings that can't change the output, for tests: `PPHAP_GPU_BATCH` (blocks per
  dispatch, 4096-131072, default 16384) and `PPHAP_GPU_GROUP` (threads per workgroup for Hap / Hap Alpha /
  Hap Q, 32 / 64 / 128, default 64). The Hap Q shader skips one exact division (1/scale) per candidate.
- **CPU help is measured, not estimated** (replaces the frame-time rule above, after kit 26: on a laptop the
  rule let the CPU take Hap Alpha frames that slowed everything else down). pphap encodes frames 0-111 on the
  GPU only and 112-223 with the CPU helping, compares the write rate over a window inside each, and keeps the
  faster for the rest (the CPU must add 5%). Clips under 260 frames stay GPU only. `PPHAP_GPU_SPLIT=always |
  never` fixes it.
- The copy of each frame into the GPU's upload buffer runs on all cores.
- Hap R: `PPHAP_GPU_BC7_BLOCKS=2|4|8` blocks per workgroup (same output; more threads in flight on GPUs that
  cap the workgroups per multiprocessor), for testing before it becomes the default.
- **After kit 27:** Hap R uses 8 blocks per workgroup by default (shader 13% faster on an RTX 3060; with 2 =
  one 32-thread workgroup per NVIDIA warp, two GPU-only runs gave different files - 4 and 8 agreed), falling
  back to 4 / 2 where shared memory is short. `-hwdec` defaults to `auto`: on when the GPU encodes Hap, Hap
  Alpha or Hap Q (10-15% faster, identical files), off for Hap R (slower: its GPU is the limit). The CPU help
  test's CPU stretch is shorter (64 frames); clips under 200 frames stay GPU only.
- **Hap R, frames without alpha:** the partition search works in 3 channels instead of 4 (a second pipeline,
  picked per frame from an alpha check done while copying the frame in; same files on the test GPU).
  `PPHAP_GPU_BC7_OPAQUE=0` turns it off.
- **GPU encoding in the Adobe plugins.** After Effects (output module options) and Premiere (Advanced video):
  "Use GPU" Off / On (default Off). With it on, Hap R (at Fast quality), Hap Q, Hap and Hap Alpha are
  encoded on the GPU with the most video memory; frames wait for the GPU rather than going to the CPU
  (`ppConfigurePluginGpu`), and a machine without a usable GPU encodes on the CPU as before. Settings and
  presets from earlier versions get the defaults.
- **Hap R on the GPU is always Fast**: the "easy block" early exit below at limit 16 and one nudge round
  (kit 39 on an RTX 3060 laptop, 4K: 21.3 fps, 48.42 dB - the CPU encoder's 48.46). A Fast / Best menu was
  tried in the app and plugins and dropped: Best was 1.5x slower for +0.5 dB nobody sees. `-gpu_quality
  best` (tests only) still gives the full search for comparisons. `PPHAP_GPU_SLOTS=1|2|3` (test): frames
  on the GPU at once.
- **Hap R "easy block" early exit** (`PPHAP_GPU_BC7_EASY=<limit>` overrides -gpu_quality): blocks a
  straight colour line fits within the limit (squared error summed over the block) skip the partition
  search. 59% of a 4K test frame's blocks are within 16; measured on software Vulkan: limit 4 -0.02 dB,
  16 -0.08 dB, 32 -0.15 dB, shader time 19-34% lower.
- ppdecode exports `pp_decode_run2` / `pp_decode_release` instead of `pp_decode_run` (pphap 1.6.0 with
  the new library, or 1.7.0 with the old one, falls back to the ffmpeg program); it is built with
  D3D11VA / DXVA2 (Windows) and VideoToolbox (Mac).

## 1.6.0 — 2026-12-06 (first published with 1.7.0) — in-process decoding
- **pphap decodes in its own process** with the new **ppdecode** library (`ppdecode.dll` /
  `libppdecode.dylib`, next to pphap; `scripts/build-ppdecode.sh`, `tools/ppdecode/`). ppdecode is
  FFmpeg 7.1.1's own command-line program built as a library: pphap gives it the same arguments it
  gave the ffmpeg process, and it hands each frame over in memory instead of through a pipe. So every
  option (`-ss`, `-to`, `-t`, `-r`, `-vf`, the colour conversion) works exactly as before and the
  files are the same bytes as 1.5.0's (checked on 8-bit H.264, 10-bit ProRes 4:2:2, odd-sized 4:4:4,
  RGB, alpha, variable frame rate, video starting after audio, 23.976 with audio, in/out points,
  frame-rate changes, scaling, text burn-in and Hap sources, with every Hap flavour).
- Why: on an i7-13700K + RTX 3080, 4K Hap, Hap Alpha and Hap Q (GPU) all stopped at ~49 fps however
  much CPU or GPU was free, while pphap alone (frames from a file) encodes at ~88 fps. Sending less
  data through the pipe (RGB instead of ARGB) and two pphaps at once both stayed at ~49 fps
  together; the cost was in the second process and the pipe, not the encoder.
- Without ppdecode, or with `PPHAP_DECODER=process`, pphap starts ffmpeg as before; if ppdecode
  can't start a job (e.g. a filter it doesn't have), pphap says so and uses the ffmpeg program.
  `PPHAP_DECODER=library` makes that an error instead (tests).
- The Windows installer puts `ppdecode.dll` next to pphap.exe in `C:\Program Files\PixelPress`;
  the Mac installer puts `libppdecode.dylib` in `/usr/local/lib`. Its sources are in the
  ffmpeg-source zip; its licences (FFmpeg LGPL, FreeType, HarfBuzz) are in license.txt.

## 1.5.0 — 2026-12-05 — Hap Q on the GPU
- **Hap Q and Hap Q Alpha on the GPU** with `-gpu on` (still off by default): the accurate Hap Q
  encoder (BC4 brightness + least-squares CoCg) ported to a compute shader
  (`codec/shaders/hapq_encode.comp`), one block per thread, CPU and GPU together as for Hap R.
  The output is **the same bytes as the CPU encoder**: the shader keeps the CPU's arithmetic order,
  adds up errors in double precision, and corrects the GPU's approximate division and square root
  to the exact IEEE result (checked on 40 million values; files byte-identical on 25 test images and
  clips at every quality, on an RTX 3080 and a software GPU). 4K Hap Q on an i7-13700K + RTX 3080:
  Fast 27.2 -> 45.5 fps, High 6.9 -> 44.4 fps (byte-identical to 1.4.1 at both). Needs a GPU with 64-bit float support (NVIDIA, AMD,
  most Intel); otherwise Hap Q stays on the CPU.
- A frame larger than a GPU's storage-buffer limit (some GPUs: 128 MB, less than an 8K frame) now
  goes to the CPU instead of that GPU.
- Release checks on the RTX 3080 (1.4.1): 8K Hap R 1.9 -> 3.8 fps, 4K ProRes 4444 alpha 5.5 -> 13.2
  fps, odd sizes, `-gpu auto`, and an 18,240-frame encode at 179 fps (720p).

## 1.4.1 — 2026-12-04 — GPU Hap R encoding (CPU + GPU together), still off by default
(1.4.0 was a test build, not released: its 64 MB frame pipe made Hap Q ~9% slower than 1.3.4.)
- **New BC7 compute shader** (`codec/shaders/bc7_encode.comp`). The 1.2.0 shader ran one block per
  GPU thread and compiled to ~1 MB of GPU code using 252 of 256 registers plus slow scratch memory
  (AMD's offline compiler, RDNA3), which is why it was ~10x slower than the CPU. Now 16 threads
  share each block (partition estimates, candidate fits, the final +-1 refinement): ~86 KB of
  code, ~110 registers, no scratch memory. Division-free index search, float pixel cache, p-bits
  by estimate, and the refinement stops early once a round finds nothing better (same output).
- **Better partition choice**: the estimate also counts rounding to the mode's index levels, so
  blocks of greys get the 2-subset modes they need; **flat colours** that the endpoint codes can't
  hold exactly are reached through an interpolated palette entry.
- **CPU and GPU together**: with `-gpu on` (or `auto`), frames go to the GPU whenever it has a free
  slot and to the CPU threads otherwise, so both are busy. Measured on a Threadripper Pro 7965WX +
  RTX A4000 (4K Hap R Fast, steady rate): CPU only ~26.5 fps, GPU only ~27.5 fps, both ~46 fps.
  Quality: GPU frames are slightly better than the CPU's Fast setting (49.97 vs 49.45 dB PSNR).
- **Choice of GPU, and several GPUs**: by default the one GPU with the most video memory (an RTX
  A4000 rather than a T400 next to it; decided from the driver's information only). `-gpu_device`
  takes parts of names, `#N` or `all`; every GPU that matches is used and frames are spread over
  them. `-list_gpus` prints the GPUs (tab-separated: index, name, MB, kind, usable, default, note)
  for the PixelPress app. `PPHAP_GPU_DEVICE` still works. A GPU that fails is set aside and the
  others (and the CPU) carry on.
- **Windows: faster frame reading** from ffmpeg (8 MB pipe, 4 MB read buffer); output is byte-identical.
  i7-13700K, 4K: Hap and Hap Alpha 25.6 -> 48.7 fps, Hap Q 26.7 -> 27.2 fps. On the 48-thread test
  PC, CPU-only Hap R went from ~15 to ~24 fps (it was held back by the old pipe).
- `PPHAP_CPU_REPORT=1` prints decode vs encode CPU time, start-up time and steady fps;
  `PPHAP_MEM_BUDGET_MB` sets the memory for frames in flight (capped at a quarter of free RAM).
- The GPU stays **off by default** (`-gpu off`); the Adobe plugins don't use it. Off = byte-identical
  to 1.3.4.

## 1.3.4 — 2026-12-03
- **Every chunk is stored as Snappy.** When Snappy can't shrink part of a frame (heavy grain,
  noise), Hap allows storing it uncompressed, and 1.3.3 and earlier did; some players (Smart
  Preso's current decoder) read only Snappy chunks. Such chunks now stay Snappy: a few hundred
  bytes more per 4K frame at most, and every Hap player reads them. Frames that compress are
  unchanged (byte-identical). Applies to the plugin and pphap (external/hap/hap.c).
- **Hap and Hap Alpha encode faster on Windows/x64**: the BC1 colour block search scores all 16
  pixels at once with SSE2 (rgbcx). Same textures as 1.3.3 (checked on 2.6 million blocks at every
  rgbcx level and on whole 4K frames): Normal ~1.2-1.8x, High ~2x faster on detailed footage.

## 1.3.3 — 2026-12-03
- **Hap Q encodes faster** (and Hap Alpha / Alpha-Only on detailed alpha): the luma (Y) block
  search scores all 16 pixels at once on the SIMD units (SSE2 / NEON) instead of one by one.
  Output is byte-identical to 1.3.2 (checked on 3.6 million blocks, x64 and ARM, and on whole
  4K frames at every quality). 4K Hap Q with heavy grain: ~30% faster; it was the slowest flavour.

## 1.3.2 — 2026-12-03
- **Anti-banding noise is off (0%) by default** in Premiere / Media Encoder and the After Effects
  output module, so encodes are the same as 1.2.3 unless you turn it on (noise makes files close
  to the uncompressed texture size). Presets and settings that already store a noise amount keep
  it; older ones without one now open at 0%.
- Faster frame hand-off in After Effects / Premiere / Media Encoder: the copy of each rendered
  frame (done while the host waits) is spread over all CPU cores, and Premiere's 8-bit frames and
  16-bit frames from either host use exact integer fast paths (4K, 2 cores: Premiere 8-bit
  37 -> 7 ms, 16-bit 250 -> 17 ms). The output is byte-identical to 1.3.1.
- license.txt: notices for the MinGW-w64 runtime (winpthreads, mingw-w64-crt) linked into the
  Windows build.

## 1.3.1 — 2026-11-18
- **Anti-banding noise now matches After Effects' Noise effect** (colour noise, clipping on),
  measured from AE renders (1-5% over pure green, 2% over grey, 16-bit and 8-bit output): each of
  R, G, B gets its own uniform random value spanning the amount peak to peak (1% = +-0.5% of full
  range, i.e. +-1.3 steps), new every pixel and frame, no grain size, rounded once at the end.
  1.3.0's grain was twice as strong.
- The noise setting is a dropdown, 0% (off) to 5%, **default 1%**, in Premiere / Media Encoder
  ("Anti-banding noise" under Advanced video) and the After Effects output module (Windows and
  Mac). After Effects output-module settings saved by older versions open with the default (1%).
  pphap's `-noise` stays a free number and defaults to 0 (off) on the command line.

## 1.3.0 — 2026-11-12
- **Anti-banding noise at encode time.** Adds fine grain (like After Effects' Noise effect, colour
  noise, clipped) so gradient ramps don't band, without a separate noise pass and re-export.
  - pphap: `-noise PCT` (e.g. `-noise 1.5`; `1.5%` also accepted). 0 = off (default).
  - Premiere Pro / Media Encoder: "Anti-banding noise (%)" number field under Advanced video
    (0-20). Presets saved by older versions get it, set to 0.
  - After Effects output module: "Noise" field in the format options (0-20), Windows and Mac.
  - The amount is ± that percent of full range on R, G and B, new grain every frame (the same frame
    of the same export always gets the same grain); alpha is never touched. 1-2 is typical; above
    about 5 the grain itself shows.
  - With noise on, Premiere/AME render 16-bit frames and 16/32-bit After Effects comps are kept
    at full depth until the grain is added, so it also dithers the step down to 8 bits (a float
    test ramp with quarter-step detail: 0.88 -> 0.26 steps average error). pphap's input is 8-bit,
    so there it masks bands rather than recovering in-between shades.
  - Noise can't be compressed: expect files close to the uncompressed texture size (4K Hap about
    4 MB a frame, Hap Q / Hap R about 8 MB), as with noise added in After Effects.
- With noise at 0 (the default) nothing changes: the encode path is the same as 1.2.3.

## 1.2.3 — 2026-10-30
- `pphap -h` crashed (1.2.2 only): the new help text's "%" signs were read as format codes.
  Nothing else changed; encoding and decoding are as in 1.2.2.

## 1.2.2 — 2026-10-30 (in PixelPress app 1.5.18 only)
- **GDeflate compression option** (`pphap -compressor gdeflate`, `-gdeflate_level 1-12`, default 6).
  GDeflate is Microsoft/NVIDIA's DEFLATE layout that DirectStorage unpacks on the GPU
  (external/gdeflate: the DirectStorage reference code, Apache-2.0, on NVIDIA's libdeflate, MIT).
  Same Hap frame layout and the same BC7/DXT textures (decoded pictures are bit-identical to
  Snappy files); only the chunk compression differs, marked 0xD in the chunk compressor table.
  4K Hap R test clip: 401 MB instead of 477 MB (-16%), encoding ~5% slower. **Not standard Hap**:
  disguise, Resolume, VLC etc. can't play these files; pphap can read them, and the PixelPress
  player will. Snappy stays the default.
- Hap R files with AAC (or other compressed) audio can be read again: pphap stopped with "no frames
  were read" on them (e.g. Hap R from ffmpeg-based encoders). The audio track is now ignored by the
  Hap R reader; pphap still carries the audio over through ffmpeg as before.

## 1.2.1 — 2026-10-29
Efficiency. Output is byte-identical to 1.2.0 on the same CPU (except AMD, below).
- GPU encoder off by default: measured on an RTX 3080 / i7-13700K it was ~10x slower than the CPU
  and slightly less accurate on real footage (52.1 vs 52.5 dB), and `auto` had to start Vulkan for
  every job to find that out. `-gpu auto` / `-gpu on` still turn it on.
- Read-ahead capped by memory: pphap kept 2 frames per CPU thread in flight. On a 48-thread
  Threadripper that is ~96 frames - about 12 GB at 8K, and the first finished frame only after
  ~100 frames had been decoded (minutes at 8K, shown as a long stall at frame 0). Now at most
  ~3 GB of frames: 4K ~40, 8K ~10, 1080p and smaller unchanged. Each frame is still split across
  all cores. A frame's input copy is also freed as soon as the encoder has its own.
- Frames are read on their own thread (a few frames ahead), so ffmpeg keeps decoding while pphap
  hands frames to the encoder and writes the results.
- AMD CPUs use the AVX2 build of the BC7 encoder. On a Threadripper PRO 7965WX (Zen 4) the AVX-512
  build that ISPC picks by itself was ~10% slower (4K: 11.1 vs 12.4 frames/s); Intel keeps AVX-512.
  `PPHAP_SIMD=avx2|avx512|auto` overrides; pphap's info line shows which one runs ("bc7e avx2").
  Same quality; Hap R bytes differ between the builds, as before.
- Faster pixel copies: the 8-bit ARGB -> RGBA copy before encoding (~10% of the CPU time of a 4K
  Hap R encode) and the raw `-pix_fmt rgba|bgra` input conversion work on whole pixels.
- Docs: the 1.2.0 GPU quality claim is corrected (see above).
- Build: `scripts/build-win-cross.sh` builds the Windows pphap.exe on Linux/Mac (MinGW-w64, with
  Intel's Windows ISPC run under Wine) - no Windows PC or Visual Studio needed. Its Hap / Hap Q /
  Hap R output is byte-identical to the MSVC build, and it is one static exe (no VC++ DLLs).
  The Adobe plugin installers are still built on Windows with `scripts/build-win.ps1`.

## 1.2.0 — 2026-10-28
Faster encoding (pphap, and so the PixelPress app and Smart Preso). Hap R output changes: see below.
- **GPU Hap R encoder.** pphap can encode Hap R on the graphics card (Vulkan; NVIDIA, AMD and
  Intel drivers on Windows include it, nothing to install). New BC7 compute shader written for
  PixelPress (`codec/shaders/bc7_encode.comp`): every block tries modes 6, 5 (4 rotations), 1 and 3
  on the best-estimated partitions, and 0 (opaque) or 7 (alpha), then refines the two best. It is
  **more accurate than the CPU's Fast setting** on every test picture (RGB PSNR, 2K):
  test chart +0.4 dB, its photo/text quarter +0.5 dB, camera video +0.6 dB, gradients + alpha
  +4 dB (alpha equal or better); opaque pixels stay exactly 255 alpha. Two independent BC7 decoders
  (bc7decomp, bcdec) agree on every block.
  `-gpu auto` (default) times the GPU against the CPU on a built-in test picture before the first
  frame and uses whichever is faster on that machine (the choice is printed); `-gpu on` always
  uses the GPU, `-gpu off` never; also `PPHAP_GPU=auto|on|off`. Used for Hap R at -quality fast
  (the default) only: Normal / High stay on the CPU (the GPU is not more accurate than those).
  A frame the GPU fails on is encoded on the CPU; no GPU or no Vulkan driver = CPU, as before.
  The Adobe plugins are unchanged (CPU).
- **AVX-512 CPU encoder.** The BC7 encoder is also built for AVX-512 (Intel Skylake-X and later,
  AMD Zen 4 / Threadripper 7000 and later) and picked at run time: 25-33% faster on Intel in our
  tests (Zen 4 gains less). Same quality (PSNR identical to 0.001 dB); a few blocks differ in the
  last bit from AVX2, so files from AVX-512 PCs are not byte-identical to 1.1.9.
- **Source conversion on all cores.** The colour conversion of video sources (YUV to RGB in ffmpeg)
  ran on one thread and capped pphap at about 60 frames/s at 2K regardless of the CPU. It is now
  split across all cores (ffmpeg 5.0 or later; bit-identical output).
- Linux test builds of pphap link again (settings path for Linux).

## 1.1.9 — 2026-10-19
Windows fixes. No change to encoder or decoder output (byte-identical to 1.1.8).
- pphap.exe: file names with characters outside the PC's ANSI code page (e.g. Japanese, Chinese, or
  "—") failed ("input not found"), and Hap R input failed for any non-ASCII path (é, ü ...). pphap
  now reads its arguments as Unicode and uses the Unicode Windows APIs for files and for starting
  ffmpeg / ffprobe, so any path works.
- After Effects plugin (Windows): rendering to a path with non-ASCII characters could fail to create
  the file (the UTF-8 path was opened with the ANSI API). Fixed in the shared file writer.
- pphap prints its messages immediately when they go to a pipe (Windows held them until pphap
  exited, so a program reading pphap's info line, such as the PixelPress app, had to wait).
- Settings file is read through the Unicode API (user folders with non-ASCII names).

## 1.1.8 — 2026-10-16
Fixes. No encoder or decoder output changes: files are byte-identical to 1.1.7.
- Windows: pphap.exe now runs on a PC without the Visual C++ runtime. It needs vcruntime140 /
  msvcp140, which Windows only has if something else installed them (Adobe apps do, so it worked on
  edit machines); the installer now puts those DLLs next to pphap.exe in C:\Program Files\PixelPress.
- Windows: the registry value PluginDir now names the real plugin folder (...\MediaCore\PPHAP).
- Windows: the damaged-frame warning gives the reason instead of "Unknown exception".
- Installer and download names carry the version: PixelPressHAP-1.1.8-macOS-AppleSilicon.pkg,
  PixelPressHAP-1.1.8-Windows-x64.exe, and the same in the GitHub artifact names.
- Local builds (no GitHub): build-win.ps1 loads the Visual Studio environment itself (works from a
  plain PowerShell, finds CMake / CPack), stops early if dist\ffmpeg-win is missing (an installer
  without ffmpeg.exe could otherwise be built), and both build scripts work with CMake 4. README has
  the one-time setup for each platform. 1.1.8 was built this way on Windows and checked: decoder
  checks, install over 1.1.7, registry values, uninstall.

## 1.1.7 — 2026-10-15
Decoding, plus robustness fixes found by testing it. No encoder changes: output is byte-identical
to 1.1.5. (1.1.6 was an internal build only; it lacks the fixes below and must not be distributed.)
- Hap decoder (Vidvox hap.c) hardened: a damaged frame could make it read outside the frame
  (chunk offsets / sizes were trusted; a section-size check could wrap at 32 bits; a signed shift
  overflowed). Every chunk is now checked against the frame. Fuzzed with 2 million damaged frames
  under AddressSanitizer / UndefinedBehaviorSanitizer: no crash, no memory error.
- A damaged Hap R frame no longer stops the job: like ffmpeg, pphap warns and repeats the previous
  frame, so timing and frame count stay right.
- Audio: pphap now writes the source's audio, as ffmpeg does by default (earlier versions were video
  only). First audio track, uncompressed PCM (pcm_s16le, or `-c:a pcm_s32le`), cut to start on the
  first output frame and to last exactly as long as the video (in / out points stay in sync to the
  sample). `-an` leaves it out.
- Windows installer: pphap.exe, plus LGPL ffmpeg.exe / ffprobe.exe (FFmpeg 7.1.1 with snappy + zlib,
  scripts/build-ffmpeg-win-exe.sh), are also installed in C:\Program Files\PixelPress, a fixed place
  other programs find through the registry: HKLM\SOFTWARE\Pixel Mosaic\PixelPress HAP (64-bit view)
  values PphapPath, InstallDir, Version, PluginDir. Nothing else needs installing for pphap.exe.
  Uninstalling removes both. The plugin itself stays in Adobe's MediaCore folder.
- pphap reads Hap R files. ffmpeg has no Hap R decoder, so a Hap R `-i` is now opened with the
  plugin's own QuickTime reader and decoded by pphap (Hap container / snappy -> BC7 -> RGBA),
  multithreaded (~120 fps at 1080p on 2 cores). Hap / Hap Alpha / Hap Q inputs are still decoded by
  ffmpeg. Hap R can therefore be re-encoded: to another Hap variant, trimmed (`-ss` / `-to` / `-t`,
  frame-accurate) or resized (`-vf`, filtered by ffmpeg after pphap decodes).
- pphap can write decoded frames: `-f rawvideo [-pix_fmt rgba|bgra|argb|rgb24]` after `-i`, or `-`
  as the output (stdout). For converting Hap R to ProRes / H.264 / PNG (pipe into ffmpeg) and for
  programs that want frames (e.g. one frame: `pphap -ss T -i in.mov -frames:v 1 -f rawvideo -`).
  `-progress` works as for encoding (to `pipe:2` or a file when frames go to stdout). A reader that
  closes the pipe early ends the job quietly (exit code 0).
- Decoded Hap R matches the encoder's own reference decode exactly (same PSNR per channel).
- In / out points: Hap R sources cut on exactly the frames ffmpeg picks for any other source
  (ffmpeg's rule, measured: a frame is kept if its time is >= IN and its time after IN, rounded to
  the nearest frame, is < the length), so a Hap R file and its ProRes master trim identically.
  `total_frames` in `-progress` is now the exact count for trimmed ffmpeg-decoded sources too.
- pphap 1.1.5 command lines behave as before, including raw piped input with its options after `-i`.
- Note (measured on the 1.1.7 builds): Hap R output differs slightly between Apple Silicon (Mac)
  and Intel / AMD (Windows) builds, because bc7e is compiled separately for each processor
  (NEON vs SSE / AVX). Quality is identical (same PSNR to 3 decimals, opaque alpha 255 on both;
  Mac vs Windows differ at ~85 dB). Within a platform the plugin and pphap are byte-identical.
  Hap / Hap Alpha / Hap Q encoding and all decoding are bit-identical on every platform.
- Known issues, fixed in 1.1.8: the Windows registry value PluginDir names
  ...\MediaCore\PixelPressHAP (the real folder is ...\MediaCore\PPHAP); on Windows the damaged-frame
  warning says "Unknown exception" instead of the reason; pphap.exe needs the Visual C++ runtime,
  which a PC without Adobe apps may not have.

## 1.1.5 — 2026-10-15
For Smart Preso integration, plus two fixes.
- pphap: IN / OUT points: `-ss`, `-to`, `-t` (seconds or `[HH:]MM:SS[.ms]`). Frame-accurate: the
  first frame is the first at or after `-ss`, the last the last before `-to`; `total_frames` /
  `percent` in `-progress` cover just that range.
- pphap: understands options inside the `-vf` string as Smart Preso's CLI sends them, e.g.
  `-vf "-s 1920:1080 -ss 117.284 -to 121.822,format=rgba"` (`-s` becomes a scale filter, RGB
  `format=` filters are dropped because pphap does its own accurate colour conversion).
- Hap R fix (Normal / High): opaque pixels could come out with alpha below 255 (seen: 239) in a
  few blocks. bc7e's mode 4/5 "rotation" moved alpha into the colour endpoints for opaque blocks;
  a rotated result is now only used if alpha still decodes to exactly 255. Measured on the 4K test
  frame: alpha min 255 at every quality, PSNR unchanged (Normal 42.16 dB, High 42.19 dB).
  Fast output is byte-identical to 1.1.4.
- pphap no longer writes `PPHAP-log.txt` into the current folder (an empty log path now really
  means "no log").
- pphap: a source frame rate above 240 fps (a container clock such as 1000/1) is replaced by the
  measured average rate; the frame count no longer includes frames a source's edit list hides,
  so `percent` reaches 100.
- pphap on Windows: Ctrl+Break (`CTRL_BREAK_EVENT`) now stops cleanly like Ctrl+C (file finalised,
  exit code 255) instead of killing the process.

## 1.1.4 — 2026-10-07
Licensing / public-release housekeeping. No encoder changes: output is byte-identical to 1.1.3.
- license.txt: new header explaining where the source code is (LGPL), plus missing notices for
  rgbcx (MIT), nlohmann/json (MIT), StackWalker (BSD-2, Windows) and the full Apache 2.0 text
  for bc7e. Old FFmpeg 4.0 wording corrected.
- Installers now also install the licences as PixelPressHAP-Licenses.txt (Mac:
  /Library/Application Support/PixelPressHAP, Windows: install folder).
- FFmpeg pinned to tag n4.4.8 (was the moving release/4.4 branch) so the published source
  matches the binaries exactly.
- scripts/make-source-release.sh: builds the public source zips (no Adobe SDKs) that ship
  next to each installer.

## 1.1.3 — 2026-09-29
Hap Q colour-accuracy fix.
- Hap Q / Hap Q Alpha: the RGB -> YCoCg conversion now rounds instead of truncating. The old
  conversion (inherited from the original plugin, also in 1.0) left decoded colours shifted on
  average (blue ~+0.45, green ~-0.53 levels). Shift now ~0.1 level or less; RGB PSNR +0.4 dB,
  luma +1.3 dB, mean ΔE2000 -19 to -23% (1080p test set, all quality settings). No speed cost.
- Hap, Hap Alpha, Alpha-Only and Hap R output is byte-identical to 1.1.2; `-legacy` /
  PPHAP_ENGINE=legacy is still byte-identical to 1.0.0.

## 1.1.2 — 2026-09-29
Hap Q encodes faster with byte-identical output (verified against 1.1.1 on test clips and the
stress-test worst cases, at Fast / Normal / High).
- Hap Q colour search: explicit SIMD (NEON on Apple Silicon, SSE2 on Windows), a per-block cache
  of scored endpoints, candidates abandoned as soon as they can't win, exact exits on zero error.
  Encoding work: Fast -45%, Normal -40%, High -30%.
- Mac and Windows builds now produce bit-identical files (the compiler may no longer fuse the
  Hap Q error maths into FMA instructions on Apple Silicon; 1.1.1 on Mac differed from Windows in
  ~0.03% of blocks).

## 1.1.1 — 2026-09-29
- Fix: the build failed on Mac and Windows (pphap could not find codec/texture_hq.hpp). No other changes from 1.1.0, which never produced installers.

## 1.1.0 — 2026-09-29
Colour accuracy release. 1.0.0 output stays available (`pphap -legacy`, `PPHAP_ENGINE=legacy`).
- pphap: YUV→RGB conversion uses the source's matrix / range tags, full-precision rounding and
  chroma (was ffmpeg's default fast path). New `-colorspace`, `-color_range`, `-colorconv`.
- Hap / Hap Alpha: rgbcx BC1 / BC3 encoder (was squish). Fast +2.2 dB at the same speed.
- Hap Q: high-quality Y (BC4) and least-squares Co/Cg encoder (was the real-time encoder).
- Alpha planes: high-quality BC4.
- Fast / Normal / High for every format.
- `pphap -psnr`: decodes every encoded frame and reports PSNR and CIEDE2000.
- `pphap -engine legacy`, `-legacy`: the 1.0.0 encoders, byte-identical output.
- Encoder stress test now covers every texture format, not just Hap R.
- CI picks the newest versioned project zip (PixelPressHAP-x.y.z.zip).

## 1.0.0 — 2026-09-24
First release: Hap R for Adobe CC on Apple Silicon and Windows, pphap command-line encoder.
