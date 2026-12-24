#include "EndPortalTexture.h"

#include "EndPortalTextureData.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "java/BufferedImage.h"
#include "platform/RenderAPI.h"
#include "stb_image.h"

#include <cstring>
#include <memory>

namespace
{
int s_endPortalTexture = -1;

int createEndPortalTexture()
{
    Minecraft *mc = Minecraft::getMinecraft();
    if (mc == nullptr || mc->renderEngine == nullptr || EndPortalTextureData::PngSize == 0)
        return -1;

    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *raw = stbi_load_from_memory(EndPortalTextureData::Png,
                                               static_cast<int>(EndPortalTextureData::PngSize),
                                               &width, &height, &channels, 4);
    if (raw == nullptr || width <= 0 || height <= 0)
    {
        if (raw != nullptr)
            stbi_image_free(raw);
        return -1;
    }

    try
    {
        const std::size_t byteCount = BufferedImage::checkedRgbaByteCount(width, height);
        std::unique_ptr<unsigned char[]> pixels(new unsigned char[byteCount]);
        std::memcpy(pixels.get(), raw, byteCount);
        stbi_image_free(raw);
        raw = nullptr;

        BufferedImage image(width, height, std::move(pixels));
        const int texture = mc->renderEngine->allocateAndSetupTexture(&image);
        return texture > 0 ? texture : -1;
    }
    catch (...)
    {
        if (raw != nullptr)
            stbi_image_free(raw);
        return -1;
    }
}
}

namespace EndPortalTexture
{
int get()
{
    if (s_endPortalTexture >= 0 && renderTextureIsValid(s_endPortalTexture))
        return s_endPortalTexture;

    s_endPortalTexture = createEndPortalTexture();
    return s_endPortalTexture;
}
}
