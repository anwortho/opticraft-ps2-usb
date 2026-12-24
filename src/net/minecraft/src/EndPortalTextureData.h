#pragma once

#include <cstddef>

// 26.3 end_portal starfield, downscaled to 128x128 and embedded so the ELF
// does not depend on a rebuilt assets.pak.
namespace EndPortalTextureData
{
extern const unsigned char Png[5543];
extern const std::size_t PngSize;
}
