// Renders every UI screen state to PPM files (scaled 6x) so the layout and
// fonts can be inspected on a PC:  ./test/run_preview.sh
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "backend/app.hpp"
#include "backend/wrap.hpp"
#include "frontend/canvas.hpp"
#include "frontend/ui.hpp"

using namespace morseish;

static const int kScale = 6;

static void writePpm(const char* name, const Canvas& c) {
    char path[256];
    std::snprintf(path, sizeof(path), "build/preview/%s.ppm", name);
    FILE* f = std::fopen(path, "wb");
    if (!f) {
        std::perror(path);
        return;
    }
    const int W = Canvas::kWidth * kScale, H = Canvas::kHeight * kScale;
    std::fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int sy = 0; sy < H; ++sy) {
        for (int sx = 0; sx < W; ++sx) {
            const bool on = c.pixel(sx / kScale, sy / kScale);
            // Soft cyan-white pixel on dark background, like the OLED.
            const unsigned char px[3] = {on ? (unsigned char)210 : (unsigned char)8,
                                         on ? (unsigned char)240 : (unsigned char)10,
                                         on ? (unsigned char)255 : (unsigned char)16};
            std::fwrite(px, 1, 3, f);
        }
    }
    std::fclose(f);
}

static void renderTree(const char* name, uint8_t node, bool unread) {
    ViewState v;
    static const std::string empty;
    v.mode = Mode::Typing;
    v.cursor = node;
    v.unread = unread;
    v.inText = &empty;
    Canvas c;
    renderUi(c, v);
    writePpm(name, c);
}

static void renderMessage(const char* name, const std::string& text, uint16_t scrollLine) {
    ViewState v;
    v.mode = Mode::Viewing;
    v.inText = &text;
    const auto lines = wrapText(text, kUiLayout.cols);
    v.totalLines = static_cast<uint16_t>(lines.size());
    v.maxScroll = v.totalLines > kUiLayout.rows ? static_cast<uint16_t>(v.totalLines - kUiLayout.rows) : 0;
    v.scrollLine = scrollLine;
    Canvas c;
    renderUi(c, v);
    writePpm(name, c);
}

int main() {
    renderTree("tree_root", 1, false);
    renderTree("tree_A", 5, false);
    renderTree("tree_H", 16, false);
    renderTree("tree_O_unread", 15, true);
    renderTree("tree_leaf31", 31, false);

    renderMessage("msg_empty", "", 0);
    renderMessage("msg_hi", "HI THERE", 0);
    renderMessage("msg_wrapped",
                  "HELLO THERE HOW ARE YOU DOING TODAY I HOPE ALL IS WELL WITH YOU", 0);
    renderMessage("msg_scrolled",
                  "HELLO THERE HOW ARE YOU DOING TODAY I HOPE ALL IS WELL WITH YOU", 2);

    // Font sheets.
    Canvas f5;
    const char* rows[] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ"};
    for (int r = 0; r < 3; ++r) f5.drawText5x7(0, r * 10, rows[r]);
    writePpm("font5x7", f5);

    Canvas f3;
    for (int i = 0; i < 16; ++i) f3.drawGlyph3x5(i * 4, 2, static_cast<char>('A' + i));
    for (int i = 0; i < 10; ++i) f3.drawGlyph3x5(i * 4, 12, static_cast<char>('Q' + i));
    writePpm("font3x5", f3);
    return 0;
}
