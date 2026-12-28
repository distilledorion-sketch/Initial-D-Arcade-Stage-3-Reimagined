#pragma once
#include "native_assets.h"

namespace idas3 {
void applyTextureSkin(const std::filesystem::path& bank, std::span<NativeImage> images);
// One extra picture from the same replacement folder, at its own size. Leaves
// image alone and returns false when the file is absent, damaged or too large.
bool loadSkinPicture(const std::filesystem::path& bank, const char* filename, unsigned maxWidth,
                     unsigned maxHeight, NativeImage& image);
}
