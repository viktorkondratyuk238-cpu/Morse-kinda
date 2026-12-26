#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "link.hpp"
#include "morse_tree.hpp"

namespace morseish {

struct Timing {
    uint32_t dotMaxMs = 300;      // press shorter than this = dot
    uint32_t viewMinMs = 1200;    // press at least this long = open read view
    uint32_t letterGapMs = 700;   // pause after last symbol commits the letter
    uint32_t wordGapMs = 2000;    // pause inserts a word space
    uint32_t endGapMs = 10000;    // pause ends the message
};

struct TextLayout {
    uint8_t cols = 10;  // characters per line in the read view
    uint8_t rows = 6;   // visible lines in the read view
};

enum class Mode : uint8_t { Typing, Viewing };

// Everything the UI needs to draw one frame.
struct ViewState {
    Mode mode = Mode::Typing;
    uint8_t cursor = MorseTree::ROOT;  // highlighted tree node (1..31)
    char pendingLetter = 0;            // letter at `cursor`, 0 if none
    bool unread = false;               // new text arrived since the view was opened
    const std::string* inText = nullptr;
    bool inComplete = false;           // peer sent End for the current message
    uint16_t scrollLine = 0;           // first visible wrapped line (Viewing)
    uint16_t totalLines = 0;
    uint16_t maxScroll = 0;
};

// Hardware-agnostic application state machine.
//
// Typing mode: short press = dot, long press = dash (moves the cursor down the
// Morse tree). A pause commits the letter and sends it over the link; a longer
// pause sends a word space; a very long pause sends End. Holding the button
// for >= viewMinMs opens the read view instead.
// Viewing mode: short press scrolls the received message one line down, any
// longer press returns to the tree.
class App {
public:
    static constexpr size_t kMaxIncomingChars = 240;

    using SendFn = std::function<void(const Frame&)>;

    explicit App(Timing timing = {}, TextLayout layout = {});

    void setSender(SendFn fn) { send_ = std::move(fn); }

    // Optional boot-time seed (e.g. from radio RNG) so a rebooted sender does
    // not reuse the same msgId the peer just saw.
    void seedOutMessageId(uint8_t id) { outMsgId_ = id; }

    void onButtonDown(uint32_t now);
    void onButtonUp(uint32_t now);
    void tick(uint32_t now);

    // Called by the link for every de-duplicated incoming data frame.
    void onFrame(const Frame& frame, uint32_t now);

    ViewState view() const;

private:
    void enterView(uint32_t now);
    void exitView();
    void commitPendingLetter();
    void emit(FrameType type, char payload);
    void clampScroll();
    uint16_t maxScroll() const;

    Timing timing_;
    TextLayout layout_;
    SendFn send_;

    Mode mode_ = Mode::Typing;
    bool down_ = false;
    uint32_t downAt_ = 0;
    uint32_t lastSymbolAt_ = 0;
    uint8_t cursor_ = MorseTree::ROOT;

    // Outgoing message state.
    uint8_t outMsgId_ = 0;
    uint8_t outSeq_ = 0;
    bool outActive_ = false;       // letters sent in current message, End not yet sent
    bool outLastWasSpace_ = true;

    // Latest incoming message.
    std::string inText_;
    uint8_t inMsgId_ = 0;
    bool inHasMsg_ = false;
    bool inComplete_ = false;
    bool unread_ = false;
    uint16_t scrollLine_ = 0;
};

}  // namespace morseish
