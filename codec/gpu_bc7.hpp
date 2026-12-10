#pragma once

// GPU BC7 encoder for Hap R (1.2.0; shader rewritten after 1.3.4).
//
// A BC7 compute shader written for PixelPress (codec/shaders/bc7_encode.comp), compiled to SPIR-V
// and run through Vulkan. Vulkan is loaded at run time from the graphics driver (vulkan-1.dll on
// Windows, libvulkan.so.1 on Linux, libvulkan.1.dylib on a Mac with MoltenVK), so nothing new has
// to be installed and a machine without a usable GPU simply keeps the CPU encoder (bc7e).
//
// 16 shader invocations share each 4x4 block: they estimate partitions, fit candidate modes and
// refine the winner together. Its output is not bit-identical to the CPU's; on the test pictures it
// is more accurate than the CPU's Fast setting. PPHAP_GPU_DEVICE=<part of the name> picks a GPU.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gpubc7 {

enum class Mode {
    Off,     // never use the GPU (the default for the Adobe plugin)
    Auto,    // GPU and CPU together when a test before the first frame shows the GPU adds speed
    On,      // GPU and CPU together without that test; says so if no GPU could be used
    Force,   // also accept software Vulkan devices (llvmpipe/lavapipe): testing only
};

// set before the first encode; pphap calls this from -gpu / PPHAP_GPU
void setMode(Mode mode);
Mode mode();

// Which GPUs to use, before the first encode: comma-separated names (any part of a GPU's name, any
// case; every GPU that matches is used), "#N" (index in listGpus) or "all" (every usable GPU).
// Empty (the default) = PPHAP_GPU_DEVICE if set, else the one GPU with the most video memory.
void setDevices(const std::string& spec);

struct GpuInfo {
    int index = 0;            // as "#N" in setDevices
    std::string name, kind;   // kind: discrete / integrated / virtual / software / other
    uint64_t vramBytes = 0;
    std::string vulkan;       // "1.3"
    bool usable = false;      // fit for the encoder (problem says why not)
    bool isDefault = false;   // the one used when no GPU is named
    std::string problem;
    int rank = 3, queue = -1; // (internal)
};
// every Vulkan device on this machine (problem = why the list is empty, if it is)
std::vector<GpuInfo> listGpus(std::string* problem = nullptr);

// true if a GPU encoder is ready (initialises Vulkan on the first call; thread safe)
bool available();

// GPU name and Vulkan driver, or why the GPU is not used ("" before available() was called)
std::string description();

// Encode a whole RGBA8 frame (bytes R,G,B,A) to BC7 blocks, row-major, 16 bytes per 4x4 block.
// w and h must be multiples of 4 (callers pad by repeating the last row/column, as the CPU path
// does). Several threads may call this at once. Returns false on any GPU error; the caller then
// encodes the frame on the CPU.
bool encode(const uint8_t* rgba, int w, int h, uint8_t* blocksOut);

// Like encode(), but returns false at once when the GPU already has as many frames as it takes
// (3): the caller then encodes this frame on the CPU, so GPU and CPU work side by side (used only when the
// CPU helps: PPHAP_GPU_SPLIT=always or trial; by default frames wait for the GPU, see gpuOnly()).
bool tryEncode(const uint8_t* rgba, int w, int h, uint8_t* blocksOut);

// 1.5.0: Hap Q (scaled YCoCg-DXT5, 16 bytes per block) from padded RGBA (w, h multiples of 4), with
// the CPU accurate encoder's effort (1..3) and Y search radius. wait = false: false at once when every
// GPU is busy. False also when no GPU can do Hap Q (it needs 64-bit float support).
bool encodeHapQ(const uint8_t* rgba, int w, int h, uint8_t* blocksOut, int effort, int yRad, bool wait);

// 1.7.0: a frame as it comes, for the GPU to read directly. data = top-left pixel, stride = bytes per row;
// argb: bytes A,R,G,B (pphap's decoded frames) instead of R,G,B,A. Any size: the GPU pads to multiples of 4
// by repeating the last row / column, as the CPU encoders do. A frame that is not padded RGBA no longer
// needs a converted copy before it goes to the GPU.
struct Source { const uint8_t* data = nullptr; size_t stride = 0; int w = 0, h = 0; bool argb = false; };
bool encodeBC7(const Source& src, uint8_t* blocksOut, bool wait);
bool encodeHapQ(const Source& src, uint8_t* blocksOut, int effort, int yRad, bool wait);
// 1.7.0: Hap (BC1, 8 bytes a block) or Hap Alpha (BC3 = BC4 alpha + BC1, 16 bytes), the same bytes as the CPU
// accurate encoder (rgbcx encode_bc1 at level 5 / 10 / 18, encode_bc4_hq for alpha with alphaRad). False when
// the GPU can't (no 64-bit floats, or another level) or, with wait = false, when every GPU is busy.
bool encodeDxt(const Source& src, uint8_t* blocksOut, bool alpha, int level, int alphaRad, bool wait);

// frames the GPU has encoded so far (for the summary at the end)
long long framesEncoded();
// with several GPUs: frames per GPU, e.g. "GPU 1: 40, GPU 2: 38" (in the order of the description); else ""
std::string framesPerGpu();
// 1.7.0 (PPHAP_TIMING): average time per GPU frame and how often every slot was busy; "" if none
std::string timingReport(double wallSeconds);
// 1.7.0: the CPU / GPU split: whether frames that find every GPU slot busy go to the CPU or wait for a slot
// (pphap measures which is faster; the plugins wait; PPHAP_GPU_SPLIT=always / never fixes it)
void setCpuHelp(bool on);
// 1.7.0: Hap R GPU "easy block" limit (pphap -gpu_quality: fast = 16, best = 0; PPHAP_GPU_BC7_EASY overrides)
void setBc7EasyLimit(uint32_t limit);
bool cpuHelp();
// the time a frame took on the CPU after the GPU had no room (for the PPHAP_TIMING report)
enum class Work { BC7 = 0, HapQ = 1, Hap = 2, HapAlpha = 3 };
void noteCpuFrame(Work work, double seconds);
// PPHAP_GPU_ONLY=1 (tests): every frame the GPU can take waits for it instead of going to the CPU
bool gpuOnly();

// tests: the deepest Hap R search (8 partitions, 4 three-subset, 3 passes, 8 nudge rounds; clamped to the
// job slots the shader was set up with). Off by default; not used by pphap or the plugins.
void setThorough(bool on);

} // namespace gpubc7
