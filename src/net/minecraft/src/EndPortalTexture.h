#pragma once

// Shared 26.3 end portal starfield texture. Returns a RenderEngine texture id,
// or -1 if the engine is not ready; callers fall back to the legacy path.
namespace EndPortalTexture
{
int get();
}
