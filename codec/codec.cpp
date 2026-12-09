#include <cstring>
#include <stdexcept>
#include <string>

#include "hap.h"

#include "codec.hpp"
#include "gdeflate_hap.hpp"
#include "parallel.hpp"
#include <algorithm>
#include <cmath>
#include "util.hpp"
#include "gpu_bc7.hpp"
#include "texture_converter.hpp"
#include "texture_hq.hpp"

int roundUpToMultipleOf4(int n)
{
    return (n + 3) & ~3;
}

const Codec4CC kHapCodecSubType{ 'H' , 'a', 'p', '1' };
const Codec4CC kHapAlphaCodecSubType{ 'H', 'a', 'p', '5' };
const Codec4CC kHapYCoCgCodecSubType{ 'H', 'a', 'p', 'Y' };
const Codec4CC kHapYCoCgACodecSubType{ 'H', 'a', 'p', 'M' };
const Codec4CC kHapAOnlyCodecSubType{ 'H', 'a', 'p', 'A' };
const Codec4CC kHapRCodecSubType{ 'H', 'a', 'p', '7' };   // Hap R (BC7 / BPTC), RGBA

const CodecDetails& CodecRegistry::details()
{
    CodecNamedSubTypes hapCodecSubtypes{
        CodecNamedSubType{kHapCodecSubType, "Hap"},
        CodecNamedSubType{kHapAlphaCodecSubType, "Hap Alpha"},
        CodecNamedSubType{kHapYCoCgCodecSubType,"Hap Q"},
        CodecNamedSubType{kHapYCoCgACodecSubType,"Hap Q Alpha"},
        CodecNamedSubType{kHapAOnlyCodecSubType, "Hap Alpha-Only"},
        CodecNamedSubType{kHapRCodecSubType, "Hap R"} };
    
    static CodecDetails details{
        "PixelPress HAP", // productName
        "PixelPress HAP Movie", // fileFormatName;
        "PixelPress HAP", // fileFormatShortName;
        "mov",  // videoFileExt
        FileFormat{'p', 'p', 'h', '\0'}, // fileFormat   (distinct from the disguise HAP plugin)
        VideoFormat{'X', 'P', 'P', 'H'}, // videoFormat
        hapCodecSubtypes, // codecSubTypes
        kHapRCodecSubType, // defaultSubType
        false,   // isHighBitDepth
        false,  // hasExplicitIncludeAlphaChannel
        true,   // hasChunkCount
        AlphaCodecDetails{
            true,
            { { kHapCodecSubType, withoutAlpha },
              { kHapAlphaCodecSubType, withAlpha },
              { kHapYCoCgCodecSubType, withoutAlpha },
              { kHapYCoCgACodecSubType, withAlpha },
              { kHapAOnlyCodecSubType, withAlpha },
              { kHapRCodecSubType, withAlpha } },
        },
        QualityCodecDetails{
            true,
            { { kHapCodecSubType, true },
              { kHapAlphaCodecSubType, true },
              { kHapYCoCgCodecSubType, true },     // 1.1: Hap Q / alpha planes have quality levels too
              { kHapYCoCgACodecSubType, true },
              { kHapAOnlyCodecSubType, true },
              { kHapRCodecSubType, true } },  // presentForSubtype
            { { kSquishEncoderFastQuality, "Fast" },
              { kSquishEncoderNormalQuality, "Normal" },
              { kSquishEncoderBestQuality, "High (slow)" } }, // descriptions
            kSquishEncoderFastQuality},  // defaultQuality (Fast: bc7e "veryfast" for Hap R)
        1,                        // premiereParamsVersion
        "PPHAPSpecificCodecGroup",// premiereGroupName
        std::string(),            // premiereIncludeAlphaChannelNmae
        "PPHAPChunkCount",        // premiereChunkCountName
        'PPHP',                   // premiereSig [for afterEffects, must differ from afterEffectsSig]
        'PPHA',                   // afterEffectsSig
        'PXMS',                   // afterEffectsCreator
        'PPH_',                   // afterEffectsType
        'PPH_'                    // afterEffectsMacType
    };

    return details;
}

CodecRegistry::CodecRegistry()
{
    logName_ = "PixelPressHAP";

    createEncoder = [=](std::unique_ptr<EncoderParametersBase> parameters) -> UniqueEncoder
    {
        return UniqueEncoder(new HapEncoder(parameters),
            [](Encoder* encoder) { delete encoder; });
    };

    // createDecoder = [=](std::unique_ptr<DecoderParametersBase> parameters) -> UniqueDecoder
    // {
    //     return nullptr;
    // };
}

std::shared_ptr<CodecRegistry>& CodecRegistry::codec()
{
    static std::shared_ptr<CodecRegistry> codecRegistry = std::make_shared<CodecRegistry>();
    return codecRegistry;
}

double CodecRegistry::getPixelFormatSize(
        CodecAlpha alpha,
        Codec4CC subType,
        int quality)
{
    return 4; // !!! not correct, for bitrate estimation; should be moved to encoder
}

std::string CodecRegistry::logName_;
std::string CodecRegistry::logName()
{
    return logName_;
}

HapEncoder::HapEncoder(std::unique_ptr<EncoderParametersBase>& params)
    : Encoder(std::move(params)),
      count_(parameters().codec4CC == kHapYCoCgACodecSubType ? 2 : 1),
      chunkCounts_(chooseChunkCounts(parameters().codec4CC, parameters().chunkCounts)),
      textureFormats_(getTextureFormats(parameters().codec4CC)),
      compressors_{ HapCompressorSnappy, HapCompressorSnappy },
      noise_(std::isfinite(parameters().noise) ? std::clamp(parameters().noise, 0.f, 100.f) : 0.f)
{
    hapgd::registerCodec();
    if (hapgd::enabled())
        compressors_ = { HapCompressorGDeflate, HapCompressorGDeflate };   // 1.2.2: pphap -compressor gdeflate
    SquishEncoderQuality quality = (SquishEncoderQuality)parameters().quality;
    for (size_t i = 0; i < count_; ++i)
    {
        converters_[i] = TextureConverter::create(parameters().frameSize, textureFormats_[i], quality);
        sizes_[i] = (unsigned long)converters_[i]->size();
    }
}

HapEncoder::~HapEncoder()
{
}

std::unique_ptr<EncoderJob> HapEncoder::create()
{
    std::array<TextureConverter*, 2> converters;
    for (size_t i = 0; i < count_; ++i)
        converters[i] = converters_[i].get();   //!!! should probably move things like this back on HapEncoder

    return std::make_unique<HapEncoderJob>(
            parameters().frameSize,
            count_,
            chunkCounts_,
            textureFormats_,
            compressors_,
            converters,
            sizes_,
            noise_,
            frameCounter_
        );
}

HapChunkCounts HapEncoder::chooseChunkCounts(Codec4CC subType, HapChunkCounts requested)
{
    if (requested == HapChunkCounts{ 0, 0 })          // "Auto"
        return defaultChunkCounts(subType);
    // Hap R frames are large (8 bits/pixel before Snappy). A single chunk also changes the frame
    // layout from "complex" (0xCC) to plain Snappy (0xBC), which some Hap R players handle
    // differently from Jokyo/ffmpeg output, so treat 1 like Auto for Hap R.
    if (subType == kHapRCodecSubType && requested[0] <= 1)
        return defaultChunkCounts(subType);
    return requested;
}

HapChunkCounts HapEncoder::defaultChunkCounts(Codec4CC subType)
{
    // 8 chunks for every format: players decompress the chunks on several threads, and 8 matches
    // Jokyo / ffmpeg Hap R output. (hap.c lowers it automatically for very small frames.)
    (void)subType;
    return HapChunkCounts{ 8, 8 };
}

std::array<unsigned int, 2> HapEncoder::getTextureFormats(Codec4CC subType)
{
    if (subType == kHapCodecSubType) {
        return { HapTextureFormat_RGB_DXT1 };
    }
    else if (subType == kHapAlphaCodecSubType) {
        return { HapTextureFormat_RGBA_DXT5 };
    }
    else if (subType == kHapYCoCgCodecSubType) {
        return { HapTextureFormat_YCoCg_DXT5 };
    }
    else if (subType == kHapYCoCgACodecSubType) {
        return { HapTextureFormat_YCoCg_DXT5, HapTextureFormat_A_RGTC1 };
    }
    else if (subType == kHapAOnlyCodecSubType) {
        return { HapTextureFormat_A_RGTC1 };
    }
    else if (subType == kHapRCodecSubType) {
        return { HapTextureFormat_RGBA_BPTC_UNORM };
    }
    else
        throw std::runtime_error("unknown codec");
}

HapEncoderJob::HapEncoderJob(
    FrameSize frameSize,
    unsigned int count,
    HapChunkCounts chunkCounts,
    std::array<unsigned int, 2> textureFormats,
    std::array<unsigned int, 2> compressors,
    std::array<TextureConverter*, 2> converters,
    std::array<unsigned long, 2> sizes,
    float noise,
    std::shared_ptr<std::atomic<uint32_t>> frameCounter)
    : frameSize_(frameSize),
      count_(count),
      chunkCounts_(chunkCounts),
      textureFormats_(textureFormats),
      compressors_(compressors),
      converters_(converters),
      sizes_(sizes),
      noise_(noise),
      frameCounter_(std::move(frameCounter))
{
}

// 1.3.2: frames are copied on the host's render thread (Premiere / After Effects / pphap wait for
// it before rendering the next frame), so the copy is split into bands of rows over the thread
// pool. Each band runs the same per-pixel conversion as before, so the result is byte-identical.
static int copyBands(int height)
{
    return std::max(1, std::min(height / 16, 4 * parallelConcurrency()));
}

// rows [y0, y1) of the host frame, in host row order; bottom-left frames land flipped in dest
template<typename F>
static void forEachBand(int height, F&& f)
{
    const int bands = copyBands(height);
    parallelFor(bands, [&](int b) {
        f(int(int64_t(height) * b / bands), int(int64_t(height) * (b + 1) / bands));
    });
}

// 1.3.2: 16-bit hosts (After Effects 16 bpc, Premiere's deep frames) send 0-32768 per channel. The
// general converter scales in double precision; these integer forms give exactly the same values
// (v * 255 / 32768 + 0.5 and v * 65535 / 32768 + 0.5 are exact in double, then floored), ~4x faster.
static inline uint8_t u16_32k_to_u8(uint16_t v)
{
    const uint32_t x = (uint32_t(v) * 510u + 32768u) >> 16;
    return uint8_t(x > 255u ? 255u : x);
}
static inline uint16_t u16_32k_to_u16(uint16_t v)
{
    const uint32_t x = uint32_t((uint64_t(v) * 131070u + 32768u) >> 16);
    return uint16_t(x > 65535u ? 65535u : x);
}

// one band of a 16-bit (0-32768) ARGB top-left or BGRA bottom-left frame -> RGBA top-left
template<typename DST, DST (*CONV)(uint16_t)>
static void copy16Band(const uint8_t* data, size_t stride, int w, int h, int y0, int y1, bool bgraBL, DST* dest)
{
    // source channel for dest R, G, B, A
    const int c0 = bgraBL ? 2 : 1, c1 = bgraBL ? 1 : 2, c2 = bgraBL ? 0 : 3, c3 = bgraBL ? 3 : 0;
    for (int y = y0; y < y1; ++y) {
        const uint16_t* s = reinterpret_cast<const uint16_t*>(data + size_t(y) * stride);
        DST* d = dest + size_t(bgraBL ? h - 1 - y : y) * w * 4;
        for (int x = 0; x < w; ++x, s += 4, d += 4) {
            d[0] = CONV(s[c0]); d[1] = CONV(s[c1]); d[2] = CONV(s[c2]); d[3] = CONV(s[c3]);
        }
    }
}

// 8-bit ARGB top-left -> rgbaTopLeftOrigin_ (whole 32-bit pixels: bytes A R G B -> R G B A)
void HapEncoderJob::copyArgbTopLeft(const uint8_t* data, size_t stride)
{
    const int w = frameSize_.width, h = frameSize_.height;
    rgbaTopLeftOrigin_.resize(size_t(w) * h * 4);
    forEachBand(h, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y) {
            const uint32_t* src = reinterpret_cast<const uint32_t*>(data + size_t(y) * stride);
            uint32_t* dst = reinterpret_cast<uint32_t*>(&rgbaTopLeftOrigin_[size_t(y) * w * 4]);
            for (int x = 0; x < w; ++x) {
                uint32_t v;
                memcpy(&v, src + x, 4);
                v = (v >> 8) | (v << 24);
                memcpy(dst + x, &v, 4);
            }
        }
    });
}

void HapEncoderJob::doCopyExternalToLocal(
    const uint8_t *data, size_t stride, FrameFormat format)
{
    const int w = frameSize_.width, h = frameSize_.height;
    rgbaTopLeftOrigin_.resize(size_t(w) * h * 4);
    have16_ = false;
    ext_ = nullptr;
    // 1.7.0: pphap's 8-bit ARGB frames stay where they are until doEncode, which hands them straight to
    // the GPU (no noise and no quality report: those work on the RGBA copy)
    if (keepExternalFrames() && noise_ <= 0.f && !qualityReportEnabled() && gpubc7::mode() != gpubc7::Mode::Off &&
        format == FrameFormat(ChannelFormat_U8 | ChannelLayout_ARGB | FrameOrigin_TopLeft)) {
        ext_ = data;
        extStride_ = stride;
        return;
    }
    const bool bottomLeft = (format & FrameOriginMask) == FrameOrigin_BottomLeft;
    if (noise_ > 0.f) {
        frameNumber_ = frameCounter_ ? frameCounter_->fetch_add(1) : 0;   // frames arrive in order here
        if ((format & ChannelFormatMask) != ChannelFormat_U8) {   // deeper than 8 bits: keep 16 bits until addNoise()
            rgba16_.resize(size_t(w) * h * 4);
            if (format == FrameFormat(ChannelFormat_U16_32k | ChannelLayout_ARGB | FrameOrigin_TopLeft) ||
                format == FrameFormat(ChannelFormat_U16_32k | ChannelLayout_BGRA | FrameOrigin_BottomLeft)) {
                forEachBand(h, [&](int y0, int y1) {
                    copy16Band<uint16_t, u16_32k_to_u16>(data, stride, w, h, y0, y1, bottomLeft, rgba16_.data());
                });
                have16_ = true;
                return;
            }
            forEachBand(h, [&](int y0, int y1) {
                const int dy = bottomLeft ? h - y1 : y0;
                convertHostFrameTo_RGBA_Top_Left_U16(data + size_t(y0) * stride, stride,
                    FrameDef(FrameSize{ w, y1 - y0 }, format),
                    rgba16_.data() + size_t(dy) * w * 4, size_t(w) * 8);
            });
            have16_ = true;
            return;
        }
    }

    // 1.2.1: 8-bit ARGB top-left (After Effects, pphap) by whole 32-bit pixels: the same bytes as
    // the general converter below, which works channel by channel in double precision.
    // 1.3.2: likewise 8-bit BGRA bottom-left, what Premiere Pro / Media Encoder send.
    const bool argbTL = format == FrameFormat(ChannelFormat_U8 | ChannelLayout_ARGB | FrameOrigin_TopLeft);
    const bool bgraBL = format == FrameFormat(ChannelFormat_U8 | ChannelLayout_BGRA | FrameOrigin_BottomLeft);
    if (argbTL) {
        copyArgbTopLeft(data, stride);
        return;
    }
    if (bgraBL) {
        forEachBand(h, [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y) {
                const uint32_t* src = reinterpret_cast<const uint32_t*>(data + size_t(y) * stride);
                uint32_t* dst = reinterpret_cast<uint32_t*>(&rgbaTopLeftOrigin_[size_t(bgraBL ? h - 1 - y : y) * w * 4]);
                for (int x = 0; x < w; ++x) {
                    uint32_t v;
                    memcpy(&v, src + x, 4);
                    if (argbTL)   // bytes A R G B -> R G B A: rotate the little-endian word right by 8
                        v = (v >> 8) | (v << 24);
                    else          // bytes B G R A -> R G B A: swap bytes 0 and 2
                        v = (v & 0xFF00FF00U) | ((v >> 16) & 0xFFU) | ((v & 0xFFU) << 16);
                    memcpy(dst + x, &v, 4);
                }
            }
        });
        return;
    }

    if (format == FrameFormat(ChannelFormat_U16_32k | ChannelLayout_ARGB | FrameOrigin_TopLeft) ||
        format == FrameFormat(ChannelFormat_U16_32k | ChannelLayout_BGRA | FrameOrigin_BottomLeft)) {
        forEachBand(h, [&](int y0, int y1) {
            copy16Band<uint8_t, u16_32k_to_u8>(data, stride, w, h, y0, y1, bottomLeft, rgbaTopLeftOrigin_.data());
        });
        return;
    }

    // anything else (32-bit float): the general converter, band by band
    forEachBand(h, [&](int y0, int y1) {
        const int dy = bottomLeft ? h - y1 : y0;
        convertHostFrameTo_RGBA_Top_Left_U8(data + size_t(y0) * stride, stride,
            FrameDef(FrameSize{ w, y1 - y0 }, format),
            &rgbaTopLeftOrigin_[size_t(dy) * w * 4], size_t(w) * 4);
    });
}

// 1.3.0: +-noise_% uniform noise on R, G and B (alpha untouched), new every frame. Like After
// Effects' Noise effect with colour noise on and clipping on. Deterministic: the same frame of the
// same export always gets the same grain.
static inline uint32_t noiseHash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

void HapEncoderJob::addNoise()
{
    // 1.3.1: matched to After Effects' Noise effect (colour noise on, clipping on), measured from AE
    // 16-bit renders of 1-5% over pure green and 2% over grey (16-bit and 8-bit output): each of R, G,
    // B gets its own uniform random value spanning noise% of full range peak to peak (+-noise/2 %),
    // new for every pixel and frame, no grain size, added to the picture and rounded once at the end
    // (an 8-bit render of 2% over grey: 80% of values move, by up to 3 steps). Deeper frames (16 /
    // 32 bit) keep their fraction until that one rounding, which also dithers the step to 8 bits.
    const int w = frameSize_.width, h = frameSize_.height;
    const float amp = noise_ / 100.f * 255.f * 0.5f;           // half the peak-to-peak span, 8-bit steps
    const float scale = amp * (2.f / 16777216.f);             // 24 random bits -> [-amp, amp)
    const uint32_t seed = noiseHash(frameNumber_ * 0x9E3779B9U + 0x632BE5ABU);
    const int bands = std::max(1, std::min(h, 64));
    parallelFor(bands, [&](int b) {
        const int y0 = int(int64_t(h) * b / bands), y1 = int(int64_t(h) * (b + 1) / bands);
        for (int y = y0; y < y1; ++y) {
            uint8_t* d = &rgbaTopLeftOrigin_[size_t(y) * w * 4];
            const uint16_t* s16 = have16_ ? &rgba16_[size_t(y) * w * 4] : nullptr;
            uint32_t rowKey = noiseHash(seed ^ (uint32_t(y) * 0x85EBCA6BU));
            for (int x = 0; x < w; ++x) {
                const uint32_t k = noiseHash(rowKey + uint32_t(x) * 0xC2B2AE35U);
                // three channels from one 32-bit hash plus a second one (24 bits each)
                const uint32_t k2 = noiseHash(k ^ 0x27D4EB2FU);
                const uint32_t r[3] = { k & 0xFFFFFF, (k >> 8 ^ k2) & 0xFFFFFF, k2 >> 8 };
                for (int c = 0; c < 3; ++c) {
                    const float n = (float(r[c]) - 8388608.f) * scale;
                    const float base = s16 ? float(s16[x * 4 + c]) * (255.f / 65535.f) : float(d[x * 4 + c]);
                    const float v = base + n + 0.5f;                                   // round once
                    d[x * 4 + c] = (uint8_t)std::clamp(v, 0.f, 255.f);
                }
                if (s16) d[x * 4 + 3] = (uint8_t)std::clamp(float(s16[x * 4 + 3]) * (255.f / 65535.f) + 0.5f, 0.f, 255.f);
            }
        }
    });
}

void HapEncoderJob::doEncode(EncodeOutput& out)
{
    if (noise_ > 0.f)
        addNoise();

    // 1.7.0: textures the GPU takes straight from pphap's frame; the RGBA copy only if any is left for the CPU
    std::array<bool, 2> done = { false, false };
    bool triedGpu = false;
    if (ext_) {
        gpubc7::Source s;
        s.data = ext_; s.stride = extStride_; s.w = frameSize_.width; s.h = frameSize_.height; s.argb = true;
        bool all = true;
        for (unsigned int i = 0; i < count_; ++i) {
            done[i] = converters_[i]->convertOnGpu(s, buffers_[i]);
            all = all && done[i];
        }
        if (!all) copyArgbTopLeft(ext_, extStride_);
        ext_ = nullptr;
        triedGpu = true;
    }

    // convert input texture from rgba to <subcodec defined> dxt [+ dxt]
    for (unsigned int i = 0; i < count_; ++i)
    {
        if (done[i]) continue;
        GpuTriedScope tried(triedGpu);   // (the GPU just said no for this frame: don't ask it again)
        converters_[i]->convert(
            &rgbaTopLeftOrigin_[0],
            ycocg_,
            buffers_[i]);
    }

    // encode textures for output stream
    std::array<void*, 2> bufferPtrs;              // for hap_encode
    std::array<unsigned long, 2> buffersBytes;    // for hap_encode
    out.buffer.resize(getMaxEncodedSize());
    unsigned long outputBufferBytesUsed;
    for (unsigned int i = 0; i < count_; ++i)
    {
        bufferPtrs[i] = const_cast<uint8_t *>(&(buffers_[i][0]));
        buffersBytes[i] = (unsigned long)buffers_[i].size();
    }

    auto result = HapEncode(
        count_,
        const_cast<const void **>(&bufferPtrs[0]), const_cast<unsigned long *>(&buffersBytes[0]),
        const_cast<unsigned int *>(&textureFormats_[0]),
        const_cast<unsigned int *>(&compressors_[0]),
        const_cast<unsigned int *>(&chunkCounts_[0]),
        &out.buffer[0], (unsigned long)out.buffer.size(),
        &outputBufferBytesUsed);

    if (HapResult_No_Error != result)
    {
        throw std::runtime_error("failed to encode frame");
    }

    out.buffer.resize(outputBufferBytesUsed);
}

size_t HapEncoderJob::getMaxEncodedSize() const
{
    return HapMaxEncodedLength(count_, const_cast<unsigned long*>(&sizes_[0]), const_cast<unsigned int*>(&textureFormats_[0]), const_cast<unsigned int*>(&chunkCounts_[0]));
}

// PixelPress 1.7.0: the plugins' "Use GPU" setting (see codec_registration.hpp). Hap R on the GPU is Fast
// (the early exit, one nudge round: the CPU encoder's quality, kit 39). A frame waits for a GPU slot instead
// of going to the CPU (on a laptop the CPU slowed the GPU down: kits 26-28); the default GPU is the one with
// the most video memory.
void ppConfigurePluginGpu(bool on)
{
    gpubc7::setMode(on ? gpubc7::Mode::On : gpubc7::Mode::Off);
    gpubc7::setBc7EasyLimit(16u);
    gpubc7::setCpuHelp(false);
}
