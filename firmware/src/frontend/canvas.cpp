#include "canvas.hpp"

#include <algorithm>
#include <cstring>

#include "fonts.hpp"

namespace morseish {

void Canvas::clear() { std::memset(buf_, 0, sizeof(buf_)); }

void Canvas::setPixel(int x, int y, bool on) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
    const int index = (y >> 3) * kWidth + x;
    const uint8_t mask = static_cast<uint8_t>(1u << (y & 7));
    if (on) {
        buf_[index] |= mask;
    } else {
        buf_[index] &= static_cast<uint8_t>(~mask);
    }
}

bool Canvas::pixel(int x, int y) const {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return false;
    return (buf_[(y >> 3) * kWidth + x] >> (y & 7)) & 1u;
}

void Canvas::fillRect(int x0, int y0, int x1, int y1, bool on) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, kWidth - 1);
    y1 = std::min(y1, kHeight - 1);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) setPixel(x, y, on);
    }
}

void Canvas::invertRect(int x0, int y0, int x1, int y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, kWidth - 1);
    y1 = std::min(y1, kHeight - 1);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) setPixel(x, y, !pixel(x, y));
    }
}

void Canvas::hLine(int x0, int x1, int y) {
    if (x0 > x1) std::swap(x0, x1);
    for (int x = x0; x <= x1; ++x) setPixel(x, y, true);
}

void Canvas::vLine(int x, int y0, int y1) {
    if (y0 > y1) std::swap(y0, y1);
    for (int y = y0; y <= y1; ++y) setPixel(x, y, true);
}

void Canvas::drawBitmap(int x, int y, int w, int h, const uint8_t* rows, bool on) {
    for (int r = 0; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            if ((rows[r] >> (w - 1 - c)) & 1u) setPixel(x + c, y + r, on);
        }
    }
}

int Canvas::drawGlyph5x7(int x, int y, char c, bool on) {
    const char* const* glyph = Fonts::glyph5x7(c);
    if (glyph == nullptr) return 0;
    for (int r = 0; r < Fonts::kHeight5x7; ++r) {
        for (int col = 0; col < Fonts::kWidth5x7; ++col) {
            if (glyph[r][col] == '#') setPixel(x + col, y + r, on);
        }
    }
    return Fonts::kWidth5x7 + 1;
}

int Canvas::drawGlyph3x5(int x, int y, char c, bool on) {
    const char* const* glyph = Fonts::glyph3x5(c);
    if (glyph == nullptr) return 0;
    for (int r = 0; r < Fonts::kHeight3x5; ++r) {
        for (int col = 0; col < Fonts::kWidth3x5; ++col) {
            if (glyph[r][col] == '#') setPixel(x + col, y + r, on);
        }
    }
    return Fonts::kWidth3x5 + 1;
}

int Canvas::drawText5x7(int x, int y, const char* text, bool on) {
    int cursor = x;
    for (const char* p = text; p && *p; ++p) {
        const int adv = drawGlyph5x7(cursor, y, *p, on);
        cursor += (adv > 0) ? adv : (Fonts::kWidth5x7 + 1);
    }
    return cursor - x;
}

}  // namespace morseish
