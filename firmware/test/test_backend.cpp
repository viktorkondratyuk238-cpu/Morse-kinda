// Host unit tests for the hardware-agnostic backend.
// Build & run: ./test/run_tests.sh  (or see firmware/README.md)
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "backend/app.hpp"
#include "backend/link.hpp"
#include "backend/morse_tree.hpp"
#include "backend/protocol.hpp"
#include "backend/wrap.hpp"

using namespace morseish;

static int gChecks = 0;
static int gFails = 0;
static const char* gTest = "";

#define CHECK(cond)                                                               \
    do {                                                                          \
        ++gChecks;                                                                \
        if (!(cond)) {                                                            \
            ++gFails;                                                             \
            std::printf("  FAIL %s:%d [%s] %s\n", __FILE__, __LINE__, gTest, #cond); \
        }                                                                         \
    } while (0)

#define CHECK_EQ(a, b)                                                            \
    do {                                                                          \
        ++gChecks;                                                                \
        auto _va = (a);                                                           \
        auto _vb = (b);                                                           \
        if (!(_va == _vb)) {                                                      \
            ++gFails;                                                             \
            std::printf("  FAIL %s:%d [%s] %s == %s\n", __FILE__, __LINE__, gTest, #a, #b); \
        }                                                                         \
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

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static Frame makeFrame(FrameType t, uint8_t msgId, uint8_t seq, char payload = 0) {
    Frame f;
    f.type = t;
    f.msgId = msgId;
    f.seq = seq;
    f.payload = payload;
    return f;
}

static void feedRaw(Link& link, const Frame& f, uint32_t now) {
    uint8_t raw[kFrameSize];
    CHECK(encodeFrame(f, raw));
    link.onRx(raw, static_cast<uint8_t>(kFrameSize), now);
}

static void feedFrame(App& app, const Frame& f, uint32_t now) {
    app.onFrame(f, now);
}

// ===========================================================================
// morse_tree
// ===========================================================================

TEST(morse_tree_covers_all_26_letters) {
    int count = 0;
    bool seen[26] = {};
    for (uint8_t i = MorseTree::ROOT; i <= MorseTree::MAX_INDEX; ++i) {
        const char c = MorseTree::letterAt(i);
        if (c == 0) continue;
        CHECK(c >= 'A' && c <= 'Z');
        CHECK(!seen[c - 'A']);
        seen[c - 'A'] = true;
        ++count;
    }
    CHECK_EQ(count, 26);
    for (int i = 0; i < 26; ++i) CHECK(seen[i]);
}

TEST(morse_tree_known_codes) {
    struct {
        const char* code;  // '.' dot, '-' dash
        char letter;
    } table[] = {
        {".", 'E'},    {"-", 'T'},    {"..", 'I'},   {".-", 'A'},   {"-.", 'N'},
        {"--", 'M'},   {"...", 'S'},  {"..-", 'U'},  {".-.", 'R'},  {".--", 'W'},
        {"-..", 'D'},  {"-.-", 'K'},  {"--.", 'G'},  {"---", 'O'},  {"....", 'H'},
        {"...-", 'V'}, {"..-.", 'F'}, {".-..", 'L'}, {".--.", 'P'}, {".---", 'J'},
        {"-...", 'B'}, {"-..-", 'X'}, {"-.-.", 'C'}, {"-.--", 'Y'}, {"--..", 'Z'},
        {"--.-", 'Q'},
    };
    for (const auto& e : table) {
        uint8_t node = MorseTree::ROOT;
        for (const char* p = e.code; *p; ++p) {
            node = MorseTree::child(node, *p == '-');
            CHECK(node != 0);
        }
        CHECK_EQ(MorseTree::letterAt(node), e.letter);
    }
    // Empty leaf slots of the depth-4 tree.
    uint8_t node = MorseTree::ROOT;
    for (int i = 0; i < 4; ++i) node = MorseTree::child(node, true);  // ----
    CHECK_EQ(node, 31);
    CHECK_EQ(MorseTree::letterAt(node), 0);
    CHECK_EQ(MorseTree::letterAt(19), 0);
    CHECK_EQ(MorseTree::letterAt(21), 0);
    CHECK_EQ(MorseTree::letterAt(30), 0);
}

TEST(morse_tree_structure) {
    CHECK_EQ(MorseTree::letterAt(MorseTree::ROOT), 0);
    CHECK_EQ(MorseTree::child(MorseTree::ROOT, false), 2);  // E
    CHECK_EQ(MorseTree::child(MorseTree::ROOT, true), 3);   // T
    // Leaves have no children.
    for (uint8_t i = MorseTree::LEAF_FIRST; i <= MorseTree::MAX_INDEX; ++i) {
        CHECK(MorseTree::isLeaf(i));
        CHECK_EQ(MorseTree::child(i, false), 0);
        CHECK_EQ(MorseTree::child(i, true), 0);
        CHECK_EQ(MorseTree::depth(i), 4);
    }
    // Parent/child consistency.
    for (uint8_t i = 2; i <= MorseTree::MAX_INDEX; ++i) {
        const uint8_t p = MorseTree::parent(i);
        CHECK(p >= 1 && p < i);
        const uint8_t d = MorseTree::depth(i);
        CHECK_EQ(d, static_cast<uint8_t>(MorseTree::depth(p) + 1));
        const uint8_t col = MorseTree::column(i);
        CHECK(col < MorseTree::levelWidth(d));
        CHECK_EQ(MorseTree::levelFirst(d) + col, i);
    }
    CHECK_EQ(MorseTree::parent(MorseTree::ROOT), 0);
    // Invalid nodes.
    CHECK_EQ(MorseTree::letterAt(0), 0);
    CHECK_EQ(MorseTree::letterAt(32), 0);
    CHECK_EQ(MorseTree::child(0, false), 0);
}

// ===========================================================================
// protocol
// ===========================================================================

TEST(crc8_standard_check_value) {
    const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK_EQ(crc8(data, sizeof(data)), 0xF4);
}

TEST(protocol_roundtrip_all_types) {
    Frame frames[] = {
        makeFrame(FrameType::Letter, 3, 7, 'Q'),
        makeFrame(FrameType::Space, 3, 8),
        makeFrame(FrameType::End, 3, 9),
        makeFrame(FrameType::Ack, 3, 7),
    };
    for (const Frame& f : frames) {
        uint8_t raw[kFrameSize];
        CHECK(encodeFrame(f, raw));
        CHECK_EQ(raw[0], kFrameMagic);
        Frame out;
        CHECK(decodeFrame(raw, kFrameSize, out));
        CHECK(out == f);
    }
}

TEST(protocol_rejects_bad_frames) {
    Frame ok = makeFrame(FrameType::Letter, 1, 2, 'A');
    uint8_t raw[kFrameSize];
    CHECK(encodeFrame(ok, raw));

    Frame out;
    // Corrupt CRC.
    for (size_t i = 0; i < kFrameSize; ++i) {
        uint8_t bad[kFrameSize];
        std::memcpy(bad, raw, kFrameSize);
        bad[i] ^= 0x01;
        CHECK(!decodeFrame(bad, kFrameSize, out));
    }
    // Wrong length.
    CHECK(!decodeFrame(raw, kFrameSize - 1, out));
    CHECK(!decodeFrame(raw, kFrameSize + 1, out));
    // Wrong magic.
    {
        uint8_t bad[kFrameSize];
        CHECK(encodeFrame(ok, bad));
        bad[0] = 0x00;
        CHECK(!decodeFrame(bad, kFrameSize, out));
    }
    // Wrong version (recompute CRC so only version is wrong).
    {
        uint8_t bad[kFrameSize];
        CHECK(encodeFrame(ok, bad));
        bad[1] = static_cast<uint8_t>((2u << 5) | static_cast<uint8_t>(FrameType::Letter));
        bad[5] = crc8(bad, 5);
        CHECK(!decodeFrame(bad, kFrameSize, out));
    }
    // Invalid payload for Letter (lowercase / digit / zero) and for Space.
    CHECK(!encodeFrame(makeFrame(FrameType::Letter, 0, 0, 'a'), raw));
    CHECK(!encodeFrame(makeFrame(FrameType::Letter, 0, 0, '7'), raw));
    CHECK(!encodeFrame(makeFrame(FrameType::Space, 0, 0, 'A'), raw));
    CHECK(!encodeFrame(makeFrame(FrameType::Ack, 0, 0, 'A'), raw));
    // Crafted raw frame with Letter + bad payload but valid CRC.
    {
        uint8_t bad[kFrameSize] = {kFrameMagic,
                                   static_cast<uint8_t>((kProtocolVersion << 5) | static_cast<uint8_t>(FrameType::Letter)),
                                   0, 0, '!'};
        bad[5] = crc8(bad, 5);
        CHECK(!decodeFrame(bad, kFrameSize, out));
    }
}

// ===========================================================================
// wrap
// ===========================================================================

TEST(wrap_basic) {
    auto l = wrapText("HELLO THERE", 10);
    CHECK_EQ(l.size(), 2u);
    CHECK_EQ(l[0], "HELLO");
    CHECK_EQ(l[1], "THERE");

    // Fits exactly: stays on one line.
    l = wrapText("HI THERE", 10);
    CHECK_EQ(l.size(), 1u);
    CHECK_EQ(l[0], "HI THERE");
}

TEST(wrap_exact_and_long_words) {
    auto l = wrapText("ABCDEFGHIJ", 10);
    CHECK_EQ(l.size(), 1u);
    CHECK_EQ(l[0], "ABCDEFGHIJ");

    l = wrapText("ABCDEFGHIJK", 10);
    CHECK_EQ(l.size(), 2u);
    CHECK_EQ(l[0], "ABCDEFGHIJ");
    CHECK_EQ(l[1], "K");

    l = wrapText("HI ABCDEFGHIJKLMNO", 10);
    CHECK_EQ(l.size(), 3u);
    CHECK_EQ(l[0], "HI");
    CHECK_EQ(l[1], "ABCDEFGHIJ");
    CHECK_EQ(l[2], "KLMNO");
}

TEST(wrap_empty_and_spaces) {
    auto l = wrapText("", 10);
    CHECK_EQ(l.size(), 1u);
    CHECK_EQ(l[0], "");

    l = wrapText("   ", 10);
    CHECK_EQ(l.size(), 1u);
    CHECK_EQ(l[0], "");

    l = wrapText("  HELLO   WORLD  ", 10);
    CHECK_EQ(l.size(), 2u);
    CHECK_EQ(l[0], "HELLO");
    CHECK_EQ(l[1], "WORLD");

    // Greedy fill up to exactly cols.
    l = wrapText("AA BB CC DD", 8);
    CHECK_EQ(l.size(), 2u);
    CHECK_EQ(l[0], "AA BB CC");
    CHECK_EQ(l[1], "DD");

    // Every line respects the column limit.
    std::string text = "THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG 0123456789 ABCDEFGHIJKLMNOP";
    for (int cols = 1; cols <= 12; ++cols) {
        auto lines = wrapText(text, cols);
        for (const auto& line : lines) CHECK(line.size() <= static_cast<size_t>(cols));
    }
}

// ===========================================================================
// link
// ===========================================================================

TEST(link_tx_waits_for_ack) {
    Link link;
    CHECK(link.txIdle());
    Frame f = makeFrame(FrameType::Letter, 1, 0, 'A');
    CHECK(link.send(f));

    Frame out;
    uint32_t now = 1000;
    CHECK(link.pollTx(out, now));
    CHECK(out == f);
    CHECK_EQ(link.attempts(), 1);
    // Radio busy: nothing else polled until onTxDone.
    CHECK(!link.pollTx(out, now));
    link.onTxDone(now);

    // Before the retry timeout: no retry.
    now += 349;
    link.tick(now);
    CHECK(!link.pollTx(out, now));

    // After the timeout: retried.
    now += 1;
    link.tick(now);
    CHECK(link.pollTx(out, now));
    CHECK(out == f);
    CHECK_EQ(link.attempts(), 2);
    link.onTxDone(now);

    // ACK clears it.
    feedRaw(link, makeFrame(FrameType::Ack, 1, 0), now);
    CHECK(link.txIdle());
    CHECK(!link.pollTx(out, now));
}

TEST(link_gives_up_after_max_attempts_and_moves_on) {
    Link::Config cfg;
    cfg.maxAttempts = 3;
    cfg.retryMs = 100;
    Link link(cfg);

    Frame a = makeFrame(FrameType::Letter, 0, 0, 'H');
    Frame b = makeFrame(FrameType::Letter, 0, 1, 'I');
    link.send(a);
    link.send(b);

    Frame out;
    uint32_t now = 0;
    for (int attempt = 1; attempt <= 3; ++attempt) {
        link.tick(now);
        CHECK(link.pollTx(out, now));
        CHECK(out == a);
        CHECK_EQ(link.attempts(), attempt);
        link.onTxDone(now);
        now += 100;
    }
    // 3rd attempt timed out: dropped, next frame goes out.
    link.tick(now);
    CHECK(link.pollTx(out, now));
    CHECK(out == b);
    CHECK_EQ(link.attempts(), 1);
}

TEST(link_wrong_ack_is_ignored) {
    Link link;
    Frame f = makeFrame(FrameType::Letter, 5, 1, 'Z');
    link.send(f);
    Frame out;
    CHECK(link.pollTx(out, 0));
    link.onTxDone(0);
    feedRaw(link, makeFrame(FrameType::Ack, 5, 0), 0);   // wrong seq
    feedRaw(link, makeFrame(FrameType::Ack, 4, 1), 0);   // wrong msgId
    CHECK(!link.txIdle());
    feedRaw(link, makeFrame(FrameType::Ack, 5, 1), 0);
    CHECK(link.txIdle());
}

TEST(link_rx_delivers_once_and_acks_every_copy) {
    Link link;
    std::vector<Frame> got;
    link.setDeliver([&](const Frame& f) { got.push_back(f); });

    Frame f = makeFrame(FrameType::Letter, 2, 0, 'E');
    feedRaw(link, f, 0);
    CHECK_EQ(got.size(), 1u);
    CHECK(got[0] == f);

    Frame out;
    CHECK(link.pollTx(out, 0));
    CHECK(out == makeFrame(FrameType::Ack, 2, 0));
    link.onTxDone(0);

    // Duplicate: not delivered again, but ACKed again.
    feedRaw(link, f, 10);
    CHECK_EQ(got.size(), 1u);
    CHECK(link.pollTx(out, 10));
    CHECK(out == makeFrame(FrameType::Ack, 2, 0));
    link.onTxDone(10);
    CHECK(link.txIdle());
}

TEST(link_rx_new_message_and_stale_message) {
    Link link;
    std::vector<Frame> got;
    link.setDeliver([&](const Frame& f) { got.push_back(f); });

    feedRaw(link, makeFrame(FrameType::Letter, 10, 0, 'A'), 0);
    feedRaw(link, makeFrame(FrameType::Letter, 10, 1, 'B'), 0);
    CHECK_EQ(got.size(), 2u);

    // New message id: accepted even with seq 0.
    feedRaw(link, makeFrame(FrameType::Letter, 11, 0, 'C'), 0);
    CHECK_EQ(got.size(), 3u);

    // Stale message (older msgId): acked but not delivered.
    feedRaw(link, makeFrame(FrameType::Letter, 10, 5, 'D'), 0);
    CHECK_EQ(got.size(), 3u);

    // Same message, older seq: not delivered.
    feedRaw(link, makeFrame(FrameType::Letter, 11, 0, 'E'), 0);
    CHECK_EQ(got.size(), 3u);
}

TEST(link_rx_seq_and_msgid_wrap) {
    Link link;
    std::vector<Frame> got;
    link.setDeliver([&](const Frame& f) { got.push_back(f); });

    feedRaw(link, makeFrame(FrameType::Letter, 255, 254, 'A'), 0);
    feedRaw(link, makeFrame(FrameType::Letter, 255, 255, 'B'), 0);
    feedRaw(link, makeFrame(FrameType::Letter, 255, 0, 'C'), 0);   // seq wrap: newer
    CHECK_EQ(got.size(), 3u);
    CHECK_EQ(got[2].payload, 'C');

    feedRaw(link, makeFrame(FrameType::End, 255, 1), 0);
    feedRaw(link, makeFrame(FrameType::Letter, 0, 0, 'D'), 0);     // msgId wrap: newer
    CHECK_EQ(got.size(), 5u);
    CHECK_EQ(got[4].msgId, 0);
}

TEST(link_rx_ignores_garbage_and_acks_before_new_data) {
    Link link;
    std::vector<Frame> got;
    link.setDeliver([&](const Frame& f) { got.push_back(f); });

    uint8_t garbage[kFrameSize] = {1, 2, 3, 4, 5, 6};
    link.onRx(garbage, kFrameSize, 0);
    link.onRx(garbage, 2, 0);
    CHECK_EQ(got.size(), 0u);
    CHECK(link.txIdle());

    // Outgoing data already in flight/waiting; an incoming frame's ACK jumps
    // ahead of new data frames.
    Frame mine = makeFrame(FrameType::Letter, 0, 0, 'Q');
    link.send(mine);
    Frame out;
    CHECK(link.pollTx(out, 0));
    CHECK(out == mine);
    link.onTxDone(0);

    feedRaw(link, makeFrame(FrameType::Letter, 9, 4, 'X'), 1);
    CHECK(link.pollTx(out, 1));
    CHECK(out == makeFrame(FrameType::Ack, 9, 4));
    link.onTxDone(1);
    link.tick(400);
    CHECK(link.pollTx(out, 400));
    CHECK(out == mine);  // retry of our own frame still happens
}

// ===========================================================================
// app: typing, letter/space/end timing
// ===========================================================================

struct AppHarness {
    App app;
    std::vector<Frame> sent;
    explicit AppHarness(Timing t = {}, TextLayout l = {}) : app(t, l) {
        app.setSender([this](const Frame& f) { sent.push_back(f); });
    }
    void tap(uint32_t downAt, uint32_t durMs) {
        app.onButtonDown(downAt);
        app.onButtonUp(downAt + durMs);
    }
    void dot(uint32_t downAt) { tap(downAt, 100); }
    void dash(uint32_t downAt) { tap(downAt, 450); }
};

TEST(app_dot_dash_move_cursor_in_tree) {
    AppHarness h;
    h.dot(0);  // E
    CHECK_EQ(h.app.view().cursor, 2);
    CHECK_EQ(h.app.view().pendingLetter, 'E');
    h.dash(200);  // A
    CHECK_EQ(h.app.view().cursor, 5);
    CHECK_EQ(h.app.view().pendingLetter, 'A');
    CHECK_EQ(h.sent.size(), 0u);
}

TEST(app_boundary_durations) {
    AppHarness h;
    h.tap(0, 299);   // dot
    CHECK_EQ(h.app.view().cursor, 2);
    h.tap(1000, 300);  // exactly dotMaxMs -> dash from E -> A
    CHECK_EQ(h.app.view().cursor, 5);
    CHECK_EQ(h.app.view().pendingLetter, 'A');
}

TEST(app_letter_commit_after_pause) {
    AppHarness h;
    h.dot(0);    // release at 100
    h.dash(200); // release at 650
    CHECK_EQ(h.app.view().cursor, 5);  // A

    h.app.tick(1349);  // idle 699
    CHECK_EQ(h.sent.size(), 0u);
    h.app.tick(1350);  // idle 700
    CHECK_EQ(h.sent.size(), 1u);
    CHECK(h.sent[0] == makeFrame(FrameType::Letter, 0, 0, 'A'));
    CHECK_EQ(h.app.view().cursor, MorseTree::ROOT);
}

TEST(app_held_button_does_not_time_out) {
    AppHarness h;
    h.dot(0);                 // release 100 -> E
    h.app.onButtonDown(200);  // start dash, hold
    h.app.tick(5000);
    CHECK_EQ(h.sent.size(), 0u);  // no commit while held
    CHECK_EQ(h.app.view().cursor, 2);
    h.app.onButtonUp(700);    // dur 500 -> dash -> A, release at 700
    CHECK_EQ(h.app.view().cursor, 5);
    h.app.tick(1399);
    CHECK_EQ(h.sent.size(), 0u);
    h.app.tick(1400);
    CHECK_EQ(h.sent.size(), 1u);
    CHECK(h.sent[0] == makeFrame(FrameType::Letter, 0, 0, 'A'));
}

TEST(app_word_space_once_then_end) {
    AppHarness h;
    h.dot(0);    // release 100
    h.dash(200); // release 650
    h.app.tick(1350);  // letter A (msg 0, seq 0)
    CHECK_EQ(h.sent.size(), 1u);

    h.app.tick(2649);  // idle 1999: no space yet
    CHECK_EQ(h.sent.size(), 1u);
    h.app.tick(2650);  // idle 2000: space
    CHECK_EQ(h.sent.size(), 2u);
    CHECK(h.sent[1] == makeFrame(FrameType::Space, 0, 1));

    h.app.tick(5000);  // still paused: no second space
    CHECK_EQ(h.sent.size(), 2u);

    h.app.tick(10649);  // idle 9999: no end yet
    CHECK_EQ(h.sent.size(), 2u);
    h.app.tick(10650);  // idle 10000: end
    CHECK_EQ(h.sent.size(), 3u);
    CHECK(h.sent[2] == makeFrame(FrameType::End, 0, 2));

    // Next message starts fresh: msgId 1, seq 0.
    h.dash(11000);  // release 11450 -> T
    h.app.tick(12150);  // letter T
    CHECK_EQ(h.sent.size(), 4u);
    CHECK(h.sent[3] == makeFrame(FrameType::Letter, 1, 0, 'T'));
}

TEST(app_no_word_space_after_message_end_or_at_start) {
    AppHarness h;
    // Pause without typing anything: nothing is sent.
    h.app.tick(2000);
    h.app.tick(20000);
    CHECK_EQ(h.sent.size(), 0u);

    // Leading pause before the first letter (no symbols yet): no space.
    h.app.tick(5000);
    CHECK_EQ(h.sent.size(), 0u);
}

TEST(app_catch_up_in_single_tick) {
    AppHarness h;
    h.dot(0);  // release 100 -> E
    // One late tick 12 s after the symbol: letter, space, end in order.
    h.app.tick(12100);
    CHECK_EQ(h.sent.size(), 3u);
    CHECK(h.sent[0] == makeFrame(FrameType::Letter, 0, 0, 'E'));
    CHECK(h.sent[1] == makeFrame(FrameType::Space, 0, 1));
    CHECK(h.sent[2] == makeFrame(FrameType::End, 0, 2));
}

TEST(app_invalid_leaf_sequence_is_discarded) {
    AppHarness h;
    h.dot(0);   // release 100
    h.dot(200); // release 300
    h.dash(400);// release 850
    h.dash(900);// release 1350 -> node 19 (..--) no letter
    CHECK_EQ(h.app.view().cursor, 19);
    CHECK_EQ(h.app.view().pendingLetter, 0);
    h.app.tick(2050);  // commit attempt
    CHECK_EQ(h.sent.size(), 0u);
    CHECK_EQ(h.app.view().cursor, MorseTree::ROOT);
    // No stray space/end afterwards.
    h.app.tick(20000);
    CHECK_EQ(h.sent.size(), 0u);
}

TEST(app_press_beyond_leaf_is_ignored) {
    AppHarness h;
    for (uint32_t i = 0; i < 4; ++i) h.dot(i * 200);  // H at node 16, release at 700
    CHECK_EQ(h.app.view().cursor, 16);
    h.dot(800);  // leaf: ignored
    CHECK_EQ(h.app.view().cursor, 16);
    h.app.tick(1400);  // 700 ms after last *valid* symbol release (700)
    CHECK_EQ(h.sent.size(), 1u);
    CHECK(h.sent[0] == makeFrame(FrameType::Letter, 0, 0, 'H'));
}

// ===========================================================================
// app: view mode
// ===========================================================================

TEST(app_ultra_long_press_enters_view_and_commits_pending_letter) {
    AppHarness h;
    h.dot(0);  // release 100 -> E
    h.app.onButtonDown(200);
    h.app.onButtonUp(1500);  // dur 1300 >= viewMinMs
    CHECK(h.app.view().mode == Mode::Viewing);
    CHECK_EQ(h.sent.size(), 1u);
    CHECK(h.sent[0] == makeFrame(FrameType::Letter, 0, 0, 'E'));
    CHECK_EQ(h.app.view().cursor, MorseTree::ROOT);
    // 1300 ms after symbol release (100) no space yet.
    CHECK_EQ(h.sent.size(), 1u);
}

TEST(app_view_scroll_and_exit) {
    TextLayout layout;
    layout.cols = 10;
    layout.rows = 2;
    AppHarness h({}, layout);

    // 25 letters -> 3 wrapped lines of 10, 10, 5.
    std::string msg;
    for (int i = 0; i < 25; ++i) {
        msg.push_back(static_cast<char>('A' + (i % 26)));
        feedFrame(h.app, makeFrame(FrameType::Letter, 0, static_cast<uint8_t>(i), msg.back()), 0);
    }
    CHECK(h.app.view().unread);
    CHECK_EQ(*h.app.view().inText, msg);
    CHECK_EQ(h.app.view().totalLines, 3);
    CHECK_EQ(h.app.view().maxScroll, 1);

    // Open view.
    h.tap(20000, 1500);
    CHECK(h.app.view().mode == Mode::Viewing);
    CHECK(!h.app.view().unread);
    CHECK_EQ(h.app.view().scrollLine, 0);

    // Short press scrolls one line, clamps at max.
    h.tap(22000, 100);
    CHECK_EQ(h.app.view().scrollLine, 1);
    h.tap(22200, 100);
    CHECK_EQ(h.app.view().scrollLine, 1);

    // Long press (>= dotMax) exits; re-entering resets scroll.
    h.tap(22400, 500);
    CHECK(h.app.view().mode == Mode::Typing);
    CHECK_EQ(h.app.view().scrollLine, 0);

    // Double-dot typing still works after exiting.
    h.tap(23000, 1500);  // back into view
    CHECK(h.app.view().mode == Mode::Viewing);
    h.tap(25000, 400);   // exit
    CHECK(h.app.view().mode == Mode::Typing);
    h.dot(26000);
    CHECK_EQ(h.app.view().cursor, 2);
}

TEST(app_view_short_press_on_short_message_does_nothing) {
    AppHarness h;
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 0, 'A'), 0);
    h.tap(1000, 1500);  // open view
    CHECK(h.app.view().mode == Mode::Viewing);
    h.tap(3000, 100);   // scroll: clamped to 0
    CHECK_EQ(h.app.view().scrollLine, 0);
    CHECK(h.app.view().maxScroll == 0);
}

TEST(app_incoming_message_handling) {
    AppHarness h;
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 0, 'H'), 0);
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 1, 'I'), 0);
    feedFrame(h.app, makeFrame(FrameType::Space, 0, 2), 0);
    feedFrame(h.app, makeFrame(FrameType::Space, 0, 3), 0);  // duplicate space: ignored
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 4, 'A'), 0);
    CHECK_EQ(*h.app.view().inText, "HI A");
    CHECK(!h.app.view().inComplete);
    CHECK(h.app.view().unread);

    feedFrame(h.app, makeFrame(FrameType::End, 0, 5), 0);
    CHECK(h.app.view().inComplete);
    CHECK_EQ(*h.app.view().inText, "HI A");

    // Viewing clears unread; text arriving while viewing keeps it clear.
    h.tap(1000, 1500);
    CHECK(h.app.view().mode == Mode::Viewing);
    CHECK(!h.app.view().unread);
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 6, 'B'), 0);
    CHECK_EQ(*h.app.view().inText, "HI AB");
    CHECK(!h.app.view().unread);
    h.tap(3000, 400);  // exit
    CHECK(h.app.view().mode == Mode::Typing);

    // New message id replaces the text and marks unread again.
    feedFrame(h.app, makeFrame(FrameType::Letter, 1, 0, 'Y'), 0);
    CHECK_EQ(*h.app.view().inText, "Y");
    CHECK(!h.app.view().inComplete);
    CHECK(h.app.view().unread);
    // End for an old message id is ignored.
    feedFrame(h.app, makeFrame(FrameType::End, 0, 7), 0);
    CHECK(!h.app.view().inComplete);
    CHECK(h.app.view().unread);
}

TEST(app_end_trims_trailing_space) {
    AppHarness h;
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 0, 'O'), 0);
    feedFrame(h.app, makeFrame(FrameType::Letter, 0, 1, 'K'), 0);
    feedFrame(h.app, makeFrame(FrameType::Space, 0, 2), 0);
    CHECK_EQ(*h.app.view().inText, "OK ");
    feedFrame(h.app, makeFrame(FrameType::End, 0, 3), 0);
    CHECK_EQ(*h.app.view().inText, "OK");
    CHECK(h.app.view().inComplete);
}

TEST(app_incoming_space_edges_and_cap) {
    AppHarness h;
    feedFrame(h.app, makeFrame(FrameType::Space, 0, 0), 0);
    CHECK_EQ(*h.app.view().inText, "");  // no leading space
    for (int i = 0; i < 300; ++i) {
        feedFrame(h.app, makeFrame(FrameType::Letter, 0, static_cast<uint8_t>(i + 1), 'X'), 0);
    }
    CHECK_EQ(h.app.view().inText->size(), App::kMaxIncomingChars);
}

// ===========================================================================
// end-to-end: two devices over a simulated radio
// ===========================================================================

struct NetRig {
    struct Node {
        App app;
        Link link;
        std::vector<Frame> tx;  // raw frames put on the air
        int dropCount = 0;      // drop this many transmissions before delivering
    } a, b;

    NetRig() : a(), b() {
        a.app.setSender([this](const Frame& f) { a.link.send(f); });
        b.app.setSender([this](const Frame& f) { b.link.send(f); });
        a.link.setDeliver([this](const Frame& f) { a.app.onFrame(f, now_); });
        b.link.setDeliver([this](const Frame& f) { b.app.onFrame(f, now_); });
    }

    uint32_t now_ = 0;

    // Transmit one frame from `s` to `r` if s has something to send.
    bool step(Node& s, Node& r) {
        s.link.tick(now_);
        Frame f;
        if (!s.link.pollTx(f, now_)) return false;
        uint8_t raw[kFrameSize];
        encodeFrame(f, raw);
        s.link.onTxDone(now_);
        s.tx.push_back(f);
        if (s.dropCount > 0) {
            --s.dropCount;
            return true;  // lost on the air
        }
        r.link.onRx(raw, static_cast<uint8_t>(kFrameSize), now_);
        return true;
    }

    // Alternate A->B and B->A until both links are idle.
    void pump() {
        for (int i = 0; i < 100; ++i) {
            bool didA = step(a, b);
            bool didB = step(b, a);
            if (!didA && !didB) {
                if (a.link.txIdle() && b.link.txIdle()) break;
                // Nothing pollTx-able but not idle: waiting on ACK timers.
                now_ += 351;
            }
        }
    }

    void advance(uint32_t ms) { now_ += ms; }
};

TEST(network_two_devices_text) {
    NetRig rig;

    // A types H = ....  (presses 150 ms apart, released at +80 ms each)
    uint32_t t = rig.now_;
    for (int i = 0; i < 4; ++i) {
        rig.a.app.onButtonDown(t + i * 150);
        rig.a.app.onButtonUp(t + i * 150 + 80);
    }
    t += 3 * 150 + 80;          // last release
    rig.now_ = t + 700;         // letter gap
    rig.a.app.tick(rig.now_);
    rig.pump();
    CHECK_EQ(*rig.b.app.view().inText, "H");

    // A types I = ..  (same letter, two more dots after a pause would be a
    // new letter, so type it as a fresh letter)
    t = rig.now_ + 200;
    rig.a.app.onButtonDown(t);
    rig.a.app.onButtonUp(t + 80);
    rig.a.app.onButtonDown(t + 150);
    rig.a.app.onButtonUp(t + 230);
    rig.now_ = t + 230 + 700;
    rig.a.app.tick(rig.now_);
    rig.pump();
    CHECK_EQ(*rig.b.app.view().inText, "HI");
    CHECK(rig.b.app.view().unread);
    CHECK(rig.a.link.txIdle());
    CHECK(rig.b.link.txIdle());

    // Word pause -> space.
    rig.now_ = t + 230 + 2000;
    rig.a.app.tick(rig.now_);
    rig.pump();
    CHECK_EQ(*rig.b.app.view().inText, "HI ");

    // A types A = .-
    t = rig.now_ + 200;
    rig.a.app.onButtonDown(t);
    rig.a.app.onButtonUp(t + 80);    // dot
    rig.a.app.onButtonDown(t + 150);
    rig.a.app.onButtonUp(t + 550);   // dash (400 ms)
    rig.now_ = t + 550 + 700;
    rig.a.app.tick(rig.now_);
    rig.pump();
    CHECK_EQ(*rig.b.app.view().inText, "HI A");

    // End of message.
    rig.now_ = t + 550 + 10000;
    rig.a.app.tick(rig.now_);
    rig.pump();
    CHECK(rig.b.app.view().inComplete);

    // B opens view: unread cleared, text readable.
    t = rig.now_ + 500;
    rig.b.app.onButtonDown(t);
    rig.b.app.onButtonUp(t + 1500);
    CHECK(rig.b.app.view().mode == Mode::Viewing);
    CHECK(!rig.b.app.view().unread);
    CHECK_EQ(*rig.b.app.view().inText, "HI A");
}

TEST(network_dropped_packet_is_retried_once) {
    NetRig rig;
    rig.a.dropCount = 1;  // first transmission of A's first letter is lost

    // A types E = .
    rig.a.app.onButtonDown(rig.now_);
    rig.a.app.onButtonUp(rig.now_ + 80);
    rig.advance(800);
    rig.a.app.tick(rig.now_);
    rig.pump();  // first attempt dropped; ACK timeout elapsed inside pump()
    CHECK_EQ(*rig.b.app.view().inText, "E");
    CHECK_EQ(rig.b.app.view().inText->size(), 1u);  // retry not duplicated
    CHECK(rig.a.link.txIdle());
    CHECK(rig.b.link.txIdle());
}

TEST(network_both_devices_type_simultaneously) {
    NetRig rig;
    // Both press at the same time: T = - (dash).
    rig.a.app.onButtonDown(0);
    rig.b.app.onButtonDown(0);
    rig.a.app.onButtonUp(400);
    rig.b.app.onButtonUp(400);
    // Commit both at 1100.
    rig.now_ = 1100;
    rig.a.app.tick(rig.now_);
    rig.b.app.tick(rig.now_);
    // B transmits first this time: simulate both having queued frames; the
    // pump alternates A->B then B->A, so A's frame goes first and both
    // directions still complete (each side ACKs the other's frame).
    rig.pump();
    CHECK_EQ(*rig.b.app.view().inText, "T");
    CHECK_EQ(*rig.a.app.view().inText, "T");
    CHECK(rig.a.link.txIdle());
    CHECK(rig.b.link.txIdle());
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
