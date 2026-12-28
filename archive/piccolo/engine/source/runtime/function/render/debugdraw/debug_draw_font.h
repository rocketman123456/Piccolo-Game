#pragma once

#include "runtime/function/render/interface/rhi.h"
#include <filesystem>

namespace Piccolo
{
    
    class DebugDrawFont
    {
    public:
        DebugDrawFont() = default;
        DebugDrawFont(const DebugDrawFont&) = delete;
        DebugDrawFont& operator=(const DebugDrawFont&) = delete;
        ~DebugDrawFont();

        void initialize(RHI& rhi, const std::filesystem::path& path);
        void getCharacterTextureRect(unsigned char character, float& x1, float& y1, float& x2, float& y2) const;
        RHIImageView* getImageView() const;
        
    private:
        const unsigned char m_range_l = 32, m_range_r = 126;
        const int m_singleCharacterWidth = 32;
        const int m_singleCharacterHeight = 64;
        const int m_numOfCharacterInOneLine = 16;
        const int m_numOfCharacter = (m_range_r - m_range_l + 1);
        const int m_bitmap_w = m_singleCharacterWidth * m_numOfCharacterInOneLine;
        const int m_bitmap_h = m_singleCharacterHeight * ((m_numOfCharacter + m_numOfCharacterInOneLine - 1) / m_numOfCharacterInOneLine);

        RHIImage*        m_font_image = nullptr;
        RHIImageView*    m_font_imageView = nullptr;
        VmaAllocation m_allocation {};
        RHI* m_rhi = nullptr;

    };
}