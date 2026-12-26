#pragma once
#include <cstddef>
#include <cstdint>

namespace morseish {

// 64x48 1-bit framebuffer in SSD1306 page format:
//   buf[page * 64 + x], page = y / 8, bit (y % 8) = pixel (LSB = top row of page).
// Hardware-agnostic so the UI can be unit-tested and previewed on the host.
class Canvas {
public:
    static constexpr int kWidth = 64;
    static constexpr int kHeight = 48;
    static constexpr int kPages = kHeight / 8;
    static constexpr size_t kBufferSize = static_cast<size_t>(kPages) * kWidth;

    Canvas() { clear(); }

    void clear();
    void setPixel(int x, int y, bool on = true);
    bool pixel(int x, int y) const;

    // Inclusive rectangle coordinates, clamped to the canvas.
    void fillRect(int x0, int y0, int x1, int y1, bool on = true);
    void invertRect(int x0, int y0, int x1, int y1);
    void hLine(int x0, int x1, int y);
    void vLine(int x, int y0, int y1);

    // Row-major bitmap, w x h, MSB of each row byte = leftmost pixel.
    void drawBitmap(int x, int y, int w, int h, const uint8_t* rows, bool on = true);

    // Glyph drawing; returns the horizontal advance (glyph width + 1 px) or 0
    // if the character has no glyph.
    int drawGlyph5x7(int x, int y, char c, bool on = true);
    int drawGlyph3x5(int x, int y, char c, bool on = true);
    int drawText5x7(int x, int y, const char* text, bool on = true);

    const uint8_t* buffer() const { return buf_; }
    uint8_t* buffer() { return buf_; }

private:
    uint8_t buf_[kBufferSize];
};

}  // namespace morseish
