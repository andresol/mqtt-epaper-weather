#pragma once
#include <string>
#include "fonts.h"

namespace gfx_epd {
inline constexpr int WIDTH = 400, HEIGHT = 300;
enum Color : uint8_t { White, Black, Red };

inline uint32_t nextCodepoint(const std::string& text, size_t& pos) {
    auto c = static_cast<uint8_t>(text[pos++]);
    if (c < 128) return c;
    int n = (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : 0;
    if (!n) return '?';
    uint32_t cp = c & ((1 << (6-n))-1);
    for (int i=0; i<n; ++i) {
        if (pos == text.size() || (static_cast<uint8_t>(text[pos]) & 0xc0) != 0x80) return '?';
        cp = (cp << 6) | (static_cast<uint8_t>(text[pos++]) & 0x3f);
    }
    return cp;
}
inline const Glyph& glyph(const Font& font, uint32_t cp) {
    for (int i=0; i<font.count; ++i) if (font.glyphs[i].cp == cp) return font.glyphs[i];
    return font.glyphs['?'-32];
}
inline int textWidth(const Font& font, const std::string& text) {
    int width=0;
    for (size_t p=0; p<text.size();) width += glyph(font,nextCodepoint(text,p)).advance;
    return width;
}
inline std::string fit(const Font& font, const std::string& input, int width) {
    if (textWidth(font,input) <= width) return input;
    std::string result;
    const int suffix=textWidth(font,"...");
    for (size_t p=0; p<input.size();) {
        const auto start=p; nextCodepoint(input,p);
        auto next=result+input.substr(start,p-start);
        if (textWidth(font,next)+suffix > width) break;
        result=next;
    }
    return result+"...";
}
template<class Canvas> void text(Canvas& canvas, int x, int y, const Font& font,
                                const std::string& input, Color color, int maxWidth) {
    const auto value=fit(font,input,maxWidth);
    const int right = x + maxWidth;
    for (size_t pos=0; pos<value.size();) {
        const auto& g=glyph(font,nextCodepoint(value,pos));
        for (int yy=0; yy<g.height; ++yy) for (int xx=0; xx<g.width; ++xx) {
            int bit=yy*g.width+xx;
            if (font.bits[g.offset+bit/8] & (0x80 >> (bit%8))) {
                if (x+xx>=0 && x+xx<WIDTH && x+xx<right && y+yy>=0 && y+yy<HEIGHT)
                    canvas.pixel(x+xx,y+yy,color);
            }
        }
        x+=g.advance;
    }
}
} // namespace gfx_epd
