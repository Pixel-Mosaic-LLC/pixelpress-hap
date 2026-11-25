#pragma once

#include "codec_registration.hpp"

// noise: PixelPress 1.3.1 anti-banding noise in percent, a dropdown 0-5 (0 = off, default 1)
bool ui_OutDialog(Codec4CC& subType, int &quality, int& chunkCount, float& noise, void *platformSpecific);

constexpr float kUiNoiseMax = 5.f;
constexpr float kUiNoiseDefault = 1.f;
