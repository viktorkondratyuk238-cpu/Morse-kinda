#include "ui.hpp"

#include "backend/morse_tree.hpp"
#include "backend/wrap.hpp"
#include "fonts.hpp"

namespace morseish {
namespace {

// Vertical layout of the tree: depth d sits at y = d * 9 (0, 9, 18, 27, 36).
// A 3x5 glyph occupies rows top..top+4, leaving 4 rows (top+5..top+8) for the
// branch lines down to the next level.
constexpr int kLevelPitch = 9;

struct NodePos {
    int centerX;
    int leftX;  // left edge of a 3 px wide glyph
    int topY;
};

NodePos nodePos(uint8_t node) {
    const uint8_t d = MorseTree::depth(node);
    const int spacing = Canvas::kWidth >> d;
    const int col = MorseTree::column(node);
    const int center = col * spacing + spacing / 2;
    return {center, center - 1, static_cast<int>(d) * kLevelPitch};
}

// 7x5 envelope icon shown in the bottom-right corner while a received message
// is unread.
constexpr uint8_t kEnvelope[5] = {
    0b1111111,
    0b1100011,
    0b1010101,
    0b1001001,
    0b1111111,
};

}  // namespace

void renderUi(Canvas& canvas, const ViewState& view, TextLayout layout) {
    if (view.mode == Mode::Viewing) {
        renderMessageScreen(canvas, view, layout);
    } else {
        renderTreeScreen(canvas, view);
    }
}

void renderTreeScreen(Canvas& canvas, const ViewState& view) {
    canvas.clear();

    // Branch lines first so glyph pixels sit on top of nothing.
    for (uint8_t node = 2; node <= MorseTree::MAX_INDEX; ++node) {
        const NodePos p = nodePos(MorseTree::parent(node));
        const NodePos c = nodePos(node);
        const int row = p.topY + Fonts::kHeight3x5;  // first free row below parent
        canvas.vLine(p.centerX, row, row);
        canvas.hLine(p.centerX, c.centerX, row + 1);
        canvas.vLine(c.centerX, row + 2, c.topY - 1);
    }

    // Node letters (3x5). The four letterless leaf slots get a 1 px dot so
    // the slot is still visible when the cursor lands on it.
    for (uint8_t node = MorseTree::ROOT; node <= MorseTree::MAX_INDEX; ++node) {
        const NodePos p = nodePos(node);
        const char letter = MorseTree::letterAt(node);
        if (letter != 0) {
            canvas.drawGlyph3x5(p.leftX, p.topY, letter);
        } else if (MorseTree::isLeaf(node)) {
            canvas.setPixel(p.centerX, p.topY + 2, true);
        }
    }

    // Highlight the current position (inverted box around the node cell).
    const NodePos cur = nodePos(view.cursor);
    canvas.invertRect(cur.leftX - 1, cur.topY - 1, cur.leftX + 3, cur.topY + 5);

    // Unread marker.
    if (view.unread) {
        canvas.drawBitmap(Canvas::kWidth - 1 - 6, Canvas::kHeight - 1 - 4, 7, 5, kEnvelope);
    }
}

void renderMessageScreen(Canvas& canvas, const ViewState& view, TextLayout layout) {
    canvas.clear();

    static const std::string kEmpty;
    const std::string& text = view.inText ? *view.inText : kEmpty;

    if (text.empty()) {
        constexpr int kMsgWidth = 6 * (Fonts::kWidth5x7 + 1) - 1;  // "NO MSG"
        canvas.drawText5x7((Canvas::kWidth - kMsgWidth) / 2,
                           (Canvas::kHeight - Fonts::kHeight5x7) / 2, "NO MSG");
        return;
    }

    const std::vector<std::string> lines = wrapText(text, layout.cols);
    for (int row = 0; row < layout.rows; ++row) {
        const size_t idx = static_cast<size_t>(view.scrollLine) + static_cast<size_t>(row);
        if (idx < lines.size()) {
            canvas.drawText5x7(0, row * 8, lines[idx].c_str());
        }
    }

    // Scrollbar on the right edge when the message does not fit on screen.
    if (view.totalLines > layout.rows) {
        const int trackH = Canvas::kHeight;
        int thumbH = (trackH * layout.rows) / view.totalLines;
        if (thumbH < 6) thumbH = 6;
        const int maxScroll = view.maxScroll > 0 ? view.maxScroll : 1;
        int thumbTop = ((trackH - thumbH) * view.scrollLine) / maxScroll;
        if (thumbTop < 0) thumbTop = 0;
        if (thumbTop > trackH - thumbH) thumbTop = trackH - thumbH;

        for (int y = 1; y < trackH; y += 2) canvas.setPixel(62, y, true);  // dotted track
        canvas.fillRect(61, thumbTop, 63, thumbTop + thumbH - 1, true);    // solid thumb
    }
}

uint32_t viewHash(const ViewState& v) {
    uint32_t h = 2166136261u;  // FNV-1a
    auto mix = [&h](uint32_t x) {
        h ^= x;
        h *= 16777619u;
    };
    mix(static_cast<uint32_t>(v.mode));
    mix(v.cursor);
    mix(v.unread ? 1u : 0u);
    mix(v.inComplete ? 1u : 0u);
    mix(v.scrollLine);
    mix(v.totalLines);
    if (v.inText) {
        for (const char c : *v.inText) mix(static_cast<uint8_t>(c) | 0x100u);
    }
    mix(0xFFFFFFFFu);
    return h;
}

}  // namespace morseish
