#include "debug_draw_font.h"
#include "runtime/function/render/render_asset_image.h"

#include <fstream>
#include <stdexcept>
#include <vector>


#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace Piccolo
{
    void DebugDrawFont::initialize(RHI& rhi, const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const std::streamsize size = file.tellg();
        if (size < 12)
            throw std::runtime_error("Cannot read debug font: " + path.string());
        std::vector<unsigned char> fontBuffer(size);
        file.seekg(0);
        stbtt_fontinfo fontInfo {};
        if (!file.read(reinterpret_cast<char*>(fontBuffer.data()), size) || !stbtt_InitFont(&fontInfo, fontBuffer.data(), 0))
            throw std::runtime_error("Invalid debug font: " + path.string());

        std::vector<unsigned char> bitmap(m_bitmap_w * m_bitmap_h);
        float pixels = m_singleCharacterHeight - 2;
        float scale = stbtt_ScaleForPixelHeight(&fontInfo, pixels);

        int ascent;
        stbtt_GetFontVMetrics(&fontInfo, &ascent, nullptr, nullptr);
        ascent = roundf(ascent * scale);
        for (unsigned char character = m_range_l; character <= m_range_r; character++)
        {
            int leftSideBearing;
            stbtt_GetCodepointHMetrics(&fontInfo, character, nullptr, &leftSideBearing);

            int c_x1, c_y1, c_x2, c_y2;
            stbtt_GetCodepointBitmapBox(&fontInfo, character, scale, scale, &c_x1, &c_y1, &c_x2, &c_y2);
            
            int y = ascent + c_y1 - 2;
            int byteOffset = roundf(leftSideBearing * scale) + (character - m_range_l) % m_numOfCharacterInOneLine * m_singleCharacterWidth + ((character - m_range_l)/ m_numOfCharacterInOneLine * m_singleCharacterHeight + y) * m_bitmap_w;
            
            const int width = c_x2 - c_x1;
            const int height = c_y2 - c_y1;
            if (width <= 0 || height <= 0)
                continue;
            if (byteOffset < 0 || byteOffset + (height - 1) * m_bitmap_w + width > m_bitmap_w * m_bitmap_h)
                throw std::runtime_error("Glyph exceeds debug font atlas: " + path.string());
            stbtt_MakeCodepointBitmap(&fontInfo, bitmap.data() + byteOffset, width, height, m_bitmap_w, scale, scale, character);
        }
        std::vector<float> imageData(bitmap.size());
        for (size_t i = 0; i < bitmap.size(); ++i)
            imageData[i] = bitmap[i] / 255.0f;

        rhi.createGlobalImage(m_font_image, m_font_imageView, m_allocation, m_bitmap_w, m_bitmap_h,
                              imageData.data(), RHIFormat::RHI_FORMAT_R32_SFLOAT);
        m_rhi = &rhi;
    }

    void DebugDrawFont::getCharacterTextureRect(unsigned char character, float& x1, float& y1, float& x2, float& y2) const
    {
        if (character >= m_range_l && character <= m_range_r)
        {
            x1 = (character - m_range_l) % m_numOfCharacterInOneLine * m_singleCharacterWidth * 1.0f / m_bitmap_w;
            x2 = ((character - m_range_l) % m_numOfCharacterInOneLine * m_singleCharacterWidth + m_singleCharacterWidth)* 1.0f / m_bitmap_w;
            y1 = (character - m_range_l) / m_numOfCharacterInOneLine * m_singleCharacterHeight * 1.0f / m_bitmap_h;
            y2 = ((character - m_range_l) / m_numOfCharacterInOneLine * m_singleCharacterHeight + m_singleCharacterHeight)* 1.0f / m_bitmap_h;
            
        }
        else
        {
            x1 = x2 = y1 = y2 = 0;
        }
    }

    DebugDrawFont::~DebugDrawFont()
    {
        if (!m_rhi)
            return;
        destroyAssetImage(static_cast<VulkanRHI&>(*m_rhi), m_font_image, m_font_imageView, m_allocation);
    }

    RHIImageView* DebugDrawFont::getImageView() const
    {
        return m_font_imageView;
    }
}