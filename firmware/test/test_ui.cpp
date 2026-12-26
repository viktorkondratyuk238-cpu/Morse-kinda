// Host unit tests for the framebuffer, fonts, UI screens and SSD1306 driver.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "backend/app.hpp"
#include "backend/morse_tree.hpp"
#include "backend/wrap.hpp"
#include "drivers/ssd1306.hpp"
#include "frontend/canvas.hpp"
#include "frontend/fonts.hpp"
#include "frontend/ui.hpp"

using namespace morseish;

static int gChecks = 0;
static int gFails = 0;
static const char* gTest = "";

#define CHECK(cond)                                                                 \
    do {                                                                            \
        ++gChecks;                                                                  \
        if (!(cond)) {                                                              \
            ++gFails;                                                               \
            std::printf("  FAIL %s:%d [%s] %s\n", __FILE__, __LINE__, gTest, #cond); \
        }                                                                           \
    } while (0)

#define CHECK_EQ(a, b)                                                                      \
    do {                                                                                    \
        ++gChecks;                                                                          \
        auto _va = (a);                                                                     \
        auto _vb = (b);                                                                     \
        if (!(_va == _vb)) {                                                                \
            ++gFails;                                                                       \
            std::printf("  FAIL %s:%d [%s] %s == %s\n", __FILE__, __LINE__, gTest, #a, #b); \
        }                                                                                   \
    } while (0)

struct TestCase {
    const char* name;
    void (*fn)();
};
static std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}
struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};
#define TEST(name)                             \
    static void name();                        \
    static Registrar reg_##name(#name, name);  \
    static void name()

static bool sameFrame(const Canvas& a, const Canvas& b) {
    return std::memcmp(a.buffer(), b.buffer(), Canvas::kBufferSize) == 0;
}

static int countPixels(const Canvas& c) {
    int n = 0;
    for (int y = 0; y < Canvas::kHeight; ++y)
        for (int x = 0; x < Canvas::kWidth; ++x)
            if (c.pixel(x, y)) ++n;
    return n;
}

// Render a tree screen with the cursor at `node` and optional unread marker.
static Canvas treeFrame(uint8_t node, bool unread = false) {
    ViewState v;
    static const std::string empty;
    v.mode = Mode::Typing;
    v.cursor = node;
    v.unread = unread;
    v.inText = &empty;
    Canvas c;
    renderUi(c, v);
    return c;
}

// ---------------------------------------------------------------------------
// canvas
// ---------------------------------------------------------------------------

TEST(canvas_pixel_and_page_layout) {
    Canvas c;
    CHECK(Canvas::kBufferSize == 384);
    CHECK_EQ(countPixels(c), 0);
    c.setPixel(0, 0);
    CHECK_EQ(c.buffer()[0], 0x01);
    c.setPixel(0, 7);
    CHECK_EQ(c.buffer()[0], 0x81);
    c.setPixel(63, 47);
    CHECK_EQ(c.buffer()[5 * 64 + 63], 0x80);
    CHECK(c.pixel(63, 47));
    CHECK(c.pixel(0, 0));
    CHECK(!c.pixel(1, 0));
    c.setPixel(0, 7, false);
    CHECK_EQ(c.buffer()[0], 0x01);
    // Out of bounds is ignored.
    c.setPixel(-1, 0);
    c.setPixel(64, 0);
    c.setPixel(0, 48);
    CHECK_EQ(countPixels(c), 2);
    c.clear();
    CHECK_EQ(countPixels(c), 0);
}

TEST(canvas_rect_and_invert) {
    Canvas c;
    c.fillRect(2, 3, 5, 4);
    CHECK_EQ(countPixels(c), 8);
    CHECK(c.pixel(2, 3) && c.pixel(5, 4));
    CHECK(!c.pixel(1, 3) && !c.pixel(6, 4));
    // Clamping.
    Canvas d;
    d.fillRect(-5, -5, 1, 1);
    CHECK_EQ(countPixels(d), 4);
    // Invert flips only the covered pixels.
    c.invertRect(0, 0, 2, 3);
    CHECK(c.pixel(0, 0));    // blank -> on
    CHECK(!c.pixel(2, 3));   // was on -> off
    CHECK(c.pixel(3, 3));    // outside the inverted area, stays on
    c.invertRect(0, 0, 2, 3);
    CHECK(!c.pixel(0, 0));
    CHECK(c.pixel(2, 3));
}

TEST(canvas_lines) {
    Canvas c;
    c.hLine(10, 12, 5);
    CHECK(c.pixel(10, 5) && c.pixel(11, 5) && c.pixel(12, 5));
    CHECK_EQ(countPixels(c), 3);
    c.clear();
    c.vLine(4, 40, 42);
    CHECK(c.pixel(4, 40) && c.pixel(4, 41) && c.pixel(4, 42));
    CHECK_EQ(countPixels(c), 3);
    c.clear();
    c.hLine(12, 10, 5);  // reversed arguments
    CHECK_EQ(countPixels(c), 3);
}

TEST(canvas_bitmap) {
    Canvas c;
    const uint8_t rows[2] = {0b1000001, 0b0100010};
    c.drawBitmap(10, 20, 7, 2, rows);
    CHECK(c.pixel(10, 20) && c.pixel(16, 20));
    CHECK(c.pixel(11, 21) && c.pixel(15, 21));
    CHECK_EQ(countPixels(c), 4);
}

// ---------------------------------------------------------------------------
// fonts
// ---------------------------------------------------------------------------

static uint64_t bits5x7(char ch) {
    const char* const* g = Fonts::glyph5x7(ch);
    uint64_t v = 0;
    for (int r = 0; r < 7; ++r)
        for (int col = 0; col < 5; ++col) v = (v << 1) | (g[r][col] == '#');
    return v;
}

static uint32_t bits3x5(char ch) {
    const char* const* g = Fonts::glyph3x5(ch);
    uint32_t v = 0;
    for (int r = 0; r < 5; ++r)
        for (int col = 0; col < 3; ++col) v = (v << 1) | (g[r][col] == '#');
    return v;
}

TEST(fonts_cover_a_to_z_uniquely) {
    for (char ch = 'A'; ch <= 'Z'; ++ch) {
        CHECK(Fonts::glyph5x7(ch) != nullptr);
        CHECK(Fonts::glyph3x5(ch) != nullptr);
        CHECK(bits5x7(ch) != 0);
        CHECK(bits3x5(ch) != 0);
        // Every glyph stays inside its box and uses only '#' and '.'.
        for (int r = 0; r < Fonts::kHeight5x7; ++r) {
            CHECK_EQ(std::strlen(Fonts::glyph5x7(ch)[r]), 5u);
            for (int col = 0; col < 5; ++col) {
                const char k = Fonts::glyph5x7(ch)[r][col];
                CHECK(k == '#' || k == '.');
            }
        }
        for (int r = 0; r < Fonts::kHeight3x5; ++r) {
            CHECK_EQ(std::strlen(Fonts::glyph3x5(ch)[r]), 3u);
            for (int col = 0; col < 3; ++col) {
                const char k = Fonts::glyph3x5(ch)[r][col];
                CHECK(k == '#' || k == '.');
            }
        }
    }
    // No two letters share the same glyph in either font.
    for (char a = 'A'; a <= 'Z'; ++a) {
        for (char b = a + 1; b <= 'Z'; ++b) {
            CHECK(bits5x7(a) != bits5x7(b));
            CHECK(bits3x5(a) != bits3x5(b));
        }
    }
    CHECK(Fonts::glyph5x7(' ') == nullptr);
    CHECK(Fonts::glyph5x7('0') == nullptr);
    CHECK(Fonts::glyph5x7('a') == nullptr);
    CHECK(Fonts::glyph3x5('?') == nullptr);
}

TEST(canvas_text_drawing) {
    Canvas c;
    CHECK_EQ(c.drawText5x7(0, 0, "AB"), 12);  // 2 * (5 + 1)
    Canvas d;
    d.drawGlyph5x7(0, 0, 'A');
    d.drawGlyph5x7(6, 0, 'B');
    CHECK(sameFrame(c, d));
    CHECK(countPixels(c) > 10);
    // Unknown characters still advance by the glyph pitch.
    Canvas e;
    CHECK_EQ(e.drawText5x7(0, 0, "A A"), 18);
}

// ---------------------------------------------------------------------------
// tree screen
// ---------------------------------------------------------------------------

TEST(tree_screen_has_full_static_tree) {
    const Canvas base = treeFrame(MorseTree::ROOT);
    CHECK(countPixels(base) > 200);

    // Every letter of the tree is actually drawn at its node position.
    for (uint8_t node = 1; node <= MorseTree::MAX_INDEX; ++node) {
        const char letter = MorseTree::letterAt(node);
        if (letter == 0) continue;
        const uint8_t d = MorseTree::depth(node);
        const int spacing = Canvas::kWidth >> d;
        const int center = MorseTree::column(node) * spacing + spacing / 2;
        const int left = center - 1;
        const int top = d * 9;
        Canvas expected;
        expected.drawGlyph3x5(left, top, letter);
        // Existing glyph pixels are all lit in the base frame (cursor at root,
        // which does not overlap any other node).
        for (int r = 0; r < 5; ++r)
            for (int col = 0; col < 3; ++col)
                if (expected.pixel(left + col, top + r)) CHECK(base.pixel(left + col, top + r));
        // Highlighting this node changes the frame.
        CHECK(!sameFrame(base, treeFrame(node)));
    }

    // The four letterless leaf slots carry a 1 px marker at their centre.
    for (uint8_t node : {19u, 21u, 30u, 31u}) {
        CHECK(MorseTree::isLeaf(node));
        CHECK_EQ(MorseTree::letterAt(node), 0);
        const int spacing = 4;
        const int center = MorseTree::column(node) * spacing + spacing / 2;
        CHECK(base.pixel(center, 38));
    }
}

TEST(tree_screen_highlight_follows_cursor) {
    // Root: inverted blank cell centred at x=32, y=0..5.
    const Canvas root = treeFrame(MorseTree::ROOT);
    CHECK(root.pixel(32, 2));
    CHECK(root.pixel(30, 0));
    CHECK(root.pixel(34, 5));

    // E (node 2): centre x=16, left=15, top=9. Box = (14..18, 8..14).
    const Canvas e = treeFrame(2);
    CHECK(e.pixel(14, 8));      // box corner (blank area, now lit)
    CHECK(!e.pixel(15, 9));     // E glyph top row "###" inverted to off
    CHECK(!root.pixel(14, 8));  // not lit when the cursor is at the root
    CHECK(root.pixel(15, 9));   // E glyph on in the root frame

    // T (node 3): centre x=48, left=47, top=9. Box = (46..50, 8..14).
    const Canvas t = treeFrame(3);
    CHECK(t.pixel(46, 8));
    CHECK(!t.pixel(47, 9));     // T glyph top row "###" inverted

    // H (node 16, depth 4): col 0 -> centre 2, left 1, top 36. Box (0..4, 35..41).
    const Canvas h = treeFrame(16);
    CHECK(h.pixel(0, 35));
    CHECK(h.pixel(4, 41));

    // Deepest right leaf (node 31, col 15 -> centre 62): box clamped at x=63.
    const Canvas last = treeFrame(31);
    CHECK(last.pixel(63, 35));
    CHECK(last.pixel(60, 41));
    // The empty-leaf dot at node 31 (62, 38) is inverted to off by the highlight.
    CHECK(!last.pixel(62, 38));
    CHECK(root.pixel(62, 38));
}

TEST(tree_screen_unread_icon) {
    const Canvas plain = treeFrame(MorseTree::ROOT, false);
    const Canvas unread = treeFrame(MorseTree::ROOT, true);
    CHECK(!sameFrame(plain, unread));
    // Envelope icon lives in the bottom-right corner box (57..63, 43..47).
    int diffInside = 0, diffOutside = 0;
    for (int y = 0; y < Canvas::kHeight; ++y) {
        for (int x = 0; x < Canvas::kWidth; ++x) {
            if (plain.pixel(x, y) == unread.pixel(x, y)) continue;
            if (x >= 57 && x <= 63 && y >= 43 && y <= 47) ++diffInside;
            else ++diffOutside;
        }
    }
    CHECK_EQ(diffInside, 25);
    CHECK_EQ(diffOutside, 0);
    CHECK(unread.pixel(57, 43));
    CHECK(unread.pixel(63, 43));
    CHECK(unread.pixel(57, 47));
    CHECK(!unread.pixel(59, 44));
    CHECK(unread.pixel(57, 44));
    CHECK(unread.pixel(63, 44));
    // Icon never collides with the deepest right node's highlight.
    const Canvas leafUnread = treeFrame(31, true);
    CHECK(leafUnread.pixel(63, 44));
}

// ---------------------------------------------------------------------------
// message screen
// ---------------------------------------------------------------------------

TEST(message_screen_empty_hint) {
    ViewState v;
    static const std::string empty;
    v.mode = Mode::Viewing;
    v.inText = &empty;
    v.totalLines = 1;
    Canvas c;
    renderUi(c, v);
    Canvas expected;
    expected.drawText5x7((64 - (6 * 6 - 1)) / 2, (48 - 7) / 2, "NO MSG");
    CHECK(sameFrame(c, expected));
}

TEST(message_screen_wraps_and_places_lines) {
    static const std::string text = "HELLO THERE";
    ViewState v;
    v.mode = Mode::Viewing;
    v.inText = &text;
    auto lines = wrapText(text, 10);
    CHECK_EQ(lines.size(), 2u);
    v.totalLines = static_cast<uint16_t>(lines.size());
    v.maxScroll = 0;
    v.scrollLine = 0;
    Canvas c;
    renderUi(c, v);
    Canvas expected;
    expected.drawText5x7(0, 0, "HELLO");
    expected.drawText5x7(0, 8, "THERE");
    CHECK(sameFrame(c, expected));
}

TEST(message_screen_scrolls_and_shows_scrollbar) {
    static const std::string text = "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJ";
    const auto lines = wrapText(text, 10);
    CHECK_EQ(lines.size(), 7u);

    ViewState v;
    v.mode = Mode::Viewing;
    v.inText = &text;
    v.totalLines = 7;
    v.maxScroll = 1;
    v.scrollLine = 0;
    Canvas top;
    renderUi(top, v);
    // Rows 0..5 show lines 0..5; scrollbar lives in columns 61..63.
    Canvas expTop;
    for (int r = 0; r < 6; ++r) expTop.drawText5x7(0, r * 8, lines[r].c_str());
    for (int y = 0; y < 48; ++y)
        for (int x = 0; x < 60; ++x) CHECK(top.pixel(x, y) == expTop.pixel(x, y));
    CHECK(top.pixel(62, 0));  // thumb at the top for scrollLine 0
    CHECK(top.pixel(61, 0));
    CHECK(top.pixel(63, 0));

    // Scrolled by one line: shows lines 1..6 and the thumb moves down.
    v.scrollLine = 1;
    Canvas scrolled;
    renderUi(scrolled, v);
    Canvas expScrolled;
    for (int r = 0; r < 6; ++r) expScrolled.drawText5x7(0, r * 8, lines[1 + r].c_str());
    for (int y = 0; y < 48; ++y)
        for (int x = 0; x < 60; ++x) CHECK(scrolled.pixel(x, y) == expScrolled.pixel(x, y));
    CHECK(!sameFrame(top, scrolled));
    CHECK(scrolled.pixel(62, 1));   // dotted track visible at the top
    CHECK(scrolled.pixel(62, 47));  // solid thumb reaches the bottom
    CHECK(scrolled.pixel(61, 47));

    // A short message (<= 6 lines) has no scrollbar at all.
    static const std::string shortText = "HELLO";
    ViewState sv;
    sv.mode = Mode::Viewing;
    sv.inText = &shortText;
    sv.totalLines = 1;
    Canvas shortFrame;
    renderUi(shortFrame, sv);
    for (int y = 0; y < 48; ++y) CHECK(!shortFrame.pixel(62, y));
}

TEST(view_hash_changes_with_state) {
    static const std::string a = "HI";
    static const std::string b = "HIT";
    ViewState v;
    v.inText = &a;
    const uint32_t h0 = viewHash(v);
    CHECK_EQ(viewHash(v), h0);
    v.cursor = 5;
    CHECK(viewHash(v) != h0);
    v.cursor = 1;
    v.unread = true;
    CHECK(viewHash(v) != h0);
    v.unread = false;
    v.mode = Mode::Viewing;
    CHECK(viewHash(v) != h0);
    v.mode = Mode::Typing;
    v.inText = &b;
    CHECK(viewHash(v) != h0);
    v.inText = &a;
    v.scrollLine = 2;
    CHECK(viewHash(v) != h0);
    v.scrollLine = 0;
    v.inComplete = true;
    CHECK(viewHash(v) != h0);
    v.inComplete = false;
    CHECK_EQ(viewHash(v), h0);
}

// ---------------------------------------------------------------------------
// SSD1306 driver with a mock I2C bus
// ---------------------------------------------------------------------------

struct MockI2c : public I2cMaster {
    struct Tx {
        uint8_t addr;
        std::vector<uint8_t> bytes;
    };
    std::vector<Tx> txs;
    uint8_t nackAddr = 0xFF;
    bool write(uint8_t addr7, const uint8_t* data, size_t len) override {
        if (addr7 == nackAddr) return false;
        txs.push_back({addr7, std::vector<uint8_t>(data, data + len)});
        return true;
    }
    std::vector<uint8_t> commandStream() const {
        std::vector<uint8_t> out;
        for (const auto& t : txs) {
            if (!t.bytes.empty() && t.bytes[0] == 0x00) {
                out.insert(out.end(), t.bytes.begin() + 1, t.bytes.end());
            }
        }
        return out;
    }
    std::vector<uint8_t> dataStream() const {
        std::vector<uint8_t> out;
        for (const auto& t : txs) {
            if (!t.bytes.empty() && t.bytes[0] == 0x40) {
                out.insert(out.end(), t.bytes.begin() + 1, t.bytes.end());
            }
        }
        return out;
    }
};

static bool containsSeq(const std::vector<uint8_t>& hay, std::initializer_list<uint8_t> needle) {
    if (hay.size() < needle.size()) return false;
    for (size_t i = 0; i + needle.size() <= hay.size(); ++i) {
        bool ok = true;
        size_t j = 0;
        for (uint8_t b : needle) {
            if (hay[i + j] != b) {
                ok = false;
                break;
            }
            ++j;
        }
        if (ok) return true;
    }
    return false;
}

TEST(ssd1306_init_sequence_64x48) {
    MockI2c bus;
    Ssd1306 oled(bus);
    CHECK(oled.begin());
    CHECK(oled.ready());
    CHECK_EQ(oled.address(), 0x3C);
    const auto cmds = bus.commandStream();
    CHECK(containsSeq(cmds, {0xAE}));
    CHECK(containsSeq(cmds, {0xA8, 0x2F}));        // 48-row multiplex
    CHECK(containsSeq(cmds, {0xDA, 0x12}));        // COM pins for 64x48
    CHECK(containsSeq(cmds, {0x8D, 0x14}));        // charge pump on
    CHECK(containsSeq(cmds, {0x20, 0x00}));        // horizontal addressing
    CHECK(containsSeq(cmds, {0xA1}));
    CHECK(containsSeq(cmds, {0xC8}));
    CHECK(containsSeq(cmds, {0x21, 0x20, 0x5F}));  // column window 32..95
    CHECK(containsSeq(cmds, {0x22, 0x00, 0x05}));  // page window 0..5
    CHECK(containsSeq(cmds, {0xAF}));              // display on
    // Display RAM cleared with 384 zero bytes.
    const auto data = bus.dataStream();
    CHECK_EQ(data.size(), 384u);
    for (uint8_t b : data) CHECK_EQ(b, 0u);
    // Every transaction carries the control byte and fits the chunk size.
    for (const auto& t : bus.txs) {
        CHECK_EQ(t.addr, 0x3C);
        CHECK(t.bytes.size() >= 2 && t.bytes.size() <= 64);
        CHECK(t.bytes[0] == 0x00 || t.bytes[0] == 0x40);
    }
}

TEST(ssd1306_falls_back_to_alternate_address) {
    MockI2c bus;
    bus.nackAddr = 0x3C;
    Ssd1306 oled(bus);
    CHECK(oled.begin());
    CHECK_EQ(oled.address(), 0x3D);
    for (const auto& t : bus.txs) CHECK_EQ(t.addr, 0x3D);
}

TEST(ssd1306_begin_fails_without_panel) {
    struct DeadBus : I2cMaster {
        bool write(uint8_t, const uint8_t*, size_t) override { return false; }
    } dead;
    Ssd1306 oled(dead);
    CHECK(!oled.begin());
    CHECK(!oled.ready());
    // flush is a no-op until begin succeeded.
    Canvas c;
    c.setPixel(0, 0);
    CHECK(!oled.flush(c));
}

TEST(ssd1306_flush_streams_full_framebuffer) {
    MockI2c bus;
    Ssd1306 oled(bus);
    CHECK(oled.begin());
    bus.txs.clear();

    Canvas c;
    c.setPixel(0, 0);
    c.setPixel(63, 47);
    c.fillRect(10, 10, 12, 12);
    CHECK(oled.flush(c));

    const auto cmds = bus.commandStream();
    CHECK(containsSeq(cmds, {0x21, 0x20, 0x5F}));
    CHECK(containsSeq(cmds, {0x22, 0x00, 0x05}));
    const auto data = bus.dataStream();
    CHECK_EQ(data.size(), Canvas::kBufferSize);
    CHECK(std::memcmp(data.data(), c.buffer(), Canvas::kBufferSize) == 0);
    // Data is sent in chunks of at most 32 bytes + control byte.
    for (const auto& t : bus.txs) CHECK(t.bytes.size() <= 33);
    CHECK_EQ(bus.txs.size(), 1u + 12u);  // 1 window command + 12 data chunks
}

int main() {
    for (const auto& t : registry()) {
        gTest = t.name;
        const int before = gFails;
        t.fn();
        std::printf("%s %s\n", gFails == before ? "PASS" : "FAIL", t.name);
    }
    std::printf("\n%d checks, %d failures, %zu tests\n", gChecks, gFails, registry().size());
    return gFails == 0 ? 0 : 1;
}
