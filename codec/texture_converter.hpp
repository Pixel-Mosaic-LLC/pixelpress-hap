#pragma once

// base class for different kinds of Hap encoders

#include <array>
#include <memory>
#include <vector>

#include "codec_registration.hpp"

namespace gpubc7 { struct Source; }

// 1.7.0: pphap keeps each decoded frame until its encode is done, so an encoder job may hand it straight
// to the GPU instead of first copying it to RGBA (the copy is made only for frames that end up on the CPU).
// Off by default: the Adobe plugins' frames are only valid during copyExternalToLocal.
void setKeepExternalFrames(bool on);
bool keepExternalFrames();
// true while convert() runs right after convertOnGpu() said no for this frame: the GPU isn't asked twice
bool gpuTriedThisFrame();
struct GpuTriedScope { explicit GpuTriedScope(bool on); ~GpuTriedScope(); bool prev; };

// 1.2.1: the bc7e (Hap R CPU encoder) build in use: "auto" (ISPC dispatch), "avx2" or "avx512"
const char* bc7eSimdName();

enum SquishEncoderQuality {
    kSquishEncoderFastQuality = 0,
    kSquishEncoderNormalQuality = 1,
    kSquishEncoderBestQuality = 2
};

// texture conversion from adobe-preferred to hap_encode required
// these converters all use squish as the final stage
class TextureConverter
{
public:
	TextureConverter(const FrameSize& frameSize)
		: frameSize_(frameSize)
	{}
	virtual ~TextureConverter();

	static std::unique_ptr<TextureConverter> create(const FrameSize& frameSize, unsigned int destFormat, SquishEncoderQuality quality);

	const FrameSize& frameSize() const { return frameSize_; }
	unsigned int textureFormat() const { return format_; }

    virtual size_t size() const;   // storage required

	void convert(const uint8_t* in_rgba,
		std::vector<uint8_t> &intermediate_ycocg,
		std::vector<uint8_t> &outputBuffer);

	// 1.7.0: encode on the GPU straight from the caller's frame (any layout gpubc7::Source describes). False:
	// not on the GPU this time (no GPU path for this texture, GPU off or busy); the caller then makes the
	// RGBA copy and calls convert().
	bool convertOnGpu(const gpubc7::Source& src, std::vector<uint8_t>& outputBuffer)
	{
		return doConvertOnGpu(src, outputBuffer);
	}

private:
	virtual bool doConvertOnGpu(const gpubc7::Source&, std::vector<uint8_t>&) { return false; }

	virtual void doConvert(
		const uint8_t* in_rgba,
		std::vector<uint8_t> &intermediate_ycocg,
		std::vector<uint8_t> &outputBuffer)=0;

	FrameSize frameSize_;
	unsigned int format_ = 0;   // Hap texture format, set by create()
};
