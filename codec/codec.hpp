#pragma once

// base class for different kinds of Hap encoders

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "codec_registration.hpp"

#include "texture_converter.hpp"

// Placeholders for inputs, processing and outputs for encode process

class HapEncoderJob : public EncoderJob
{
public:
    HapEncoderJob(
        FrameSize frameSize,
        unsigned int count,
        HapChunkCounts chunkCounts,
        std::array<unsigned int, 2> textureFormats,
        std::array<unsigned int, 2> compressors,
        std::array<TextureConverter*, 2> converters,
        std::array<unsigned long, 2> sizes,
        float noise = 0.f,
        std::shared_ptr<std::atomic<uint32_t>> frameCounter = nullptr
        );
    ~HapEncoderJob() {}

private:
    virtual void doCopyExternalToLocal(
        const uint8_t* data,
        size_t stride,
        FrameFormat format) override;
    virtual void doEncode(EncodeOutput& out) override;

    size_t getMaxEncodedSize() const;

    FrameSize frameSize_;
    unsigned int count_;
    HapChunkCounts chunkCounts_;
    std::array<unsigned int, 2> textureFormats_;
    std::array<unsigned int, 2> compressors_;
    std::array<TextureConverter*, 2> converters_;
    std::array<unsigned long, 2> sizes_;

    std::vector<uint8_t> rgbaTopLeftOrigin_;       // for squish

    // 1.7.0: pphap's frame, kept until doEncode (keepExternalFrames()): the GPU reads it directly and the
    // RGBA copy above is made only when a texture of this frame is encoded on the CPU
    const uint8_t* ext_ = nullptr;
    size_t extStride_ = 0;
    void copyArgbTopLeft(const uint8_t* data, size_t stride);

    // 1.3.0: anti-banding noise (percent of full range, 0 = off). Frames deeper than 8 bits are kept
    // at 16 bits until the noise is added, so the noise also dithers the step down to 8 bits.
    void addNoise();
    float noise_ = 0.f;
    std::shared_ptr<std::atomic<uint32_t>> frameCounter_;
    uint32_t frameNumber_ = 0;
    bool have16_ = false;
    std::vector<uint16_t> rgba16_;

    // not all of these are used by all codecs
    std::vector<uint8_t> ycocg_;                   // for ycog -> ycog_dxt
    std::array<std::vector<uint8_t>, 2> buffers_;  // for hap_encode
};

// Instantiate once per input frame definition
//

class HapEncoder : public Encoder
{
public:
    HapEncoder(std::unique_ptr<EncoderParametersBase>& params);
	~HapEncoder();

    virtual std::unique_ptr<EncoderJob> create() override;

private:
    static std::array<unsigned int, 2> getTextureFormats(Codec4CC subType);
    static HapChunkCounts defaultChunkCounts(Codec4CC subType);
    static HapChunkCounts chooseChunkCounts(Codec4CC subType, HapChunkCounts requested);

	unsigned int count_;
	HapChunkCounts chunkCounts_;
	std::array<unsigned int, 2> textureFormats_;
	std::array<unsigned int, 2> compressors_;
	std::array<std::unique_ptr<TextureConverter>, 2> converters_;
    std::array<unsigned long, 2> sizes_;
    float noise_ = 0.f;
    std::shared_ptr<std::atomic<uint32_t>> frameCounter_ = std::make_shared<std::atomic<uint32_t>>(0);
};
