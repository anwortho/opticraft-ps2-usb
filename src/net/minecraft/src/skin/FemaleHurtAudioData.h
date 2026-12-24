#pragma once

#include <cstddef>

// Clean-room synthesized SPU2-ADPCM (APCM mono 22050 Hz) hurt SFX fallbacks so
// female damage vocalizations work natively on PS2 and PC even without rebuilding assets.pak.
namespace FemaleHurtAudioData
{
extern const unsigned char Hurt1Adp[];
extern const std::size_t Hurt1AdpSize;
extern const unsigned char Hurt2Adp[];
extern const std::size_t Hurt2AdpSize;
}
