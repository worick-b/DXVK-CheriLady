#pragma once

#include <cstddef>
#include <cstdint>

namespace WorickB {

class ScreenshotSaver {
public:
    static bool SavePngFrame(const uint8_t* rawPixels, int width, int height,
                             size_t rowPitchBytes, bool swapRedBlue);
};

} // namespace WorickB

