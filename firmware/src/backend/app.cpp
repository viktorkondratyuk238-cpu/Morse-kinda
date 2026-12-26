#include "app.hpp"

#include <algorithm>

#include "wrap.hpp"

namespace morseish {

App::App(Timing timing, TextLayout layout) : timing_(timing), layout_(layout) {}

void App::onButtonDown(uint32_t now) {
    if (down_) return;
    down_ = true;
    downAt_ = now;
}

void App::onButtonUp(uint32_t now) {
    if (!down_) return;
    down_ = false;
    const uint32_t dur = static_cast<uint32_t>(now - downAt_);

    if (mode_ == Mode::Viewing) {
        if (dur < timing_.dotMaxMs) {
            scrollLine_ = static_cast<uint16_t>(scrollLine_ + 1);
            clampScroll();
        } else {
            exitView();
        }
        return;
    }

    // Typing mode.
    if (dur >= timing_.viewMinMs) {
        enterView(now);
        return;
    }
    const bool dash = dur >= timing_.dotMaxMs;
    const uint8_t next = MorseTree::child(cursor_, dash);
    if (next != 0) {
        cursor_ = next;
        lastSymbolAt_ = now;
    }
}

void App::tick(uint32_t now) {
    // Never time out while the button is held: the press in progress may be
    // the next symbol of the same letter.
    if (down_) return;

    const uint32_t idle = static_cast<uint32_t>(now - lastSymbolAt_);

    // 1) Commit the pending letter after a short pause.
    if (cursor_ != MorseTree::ROOT && idle >= timing_.letterGapMs) {
        commitPendingLetter();
    }

    // 2) Word space, then end of message, after longer pauses. Only when no
    //    symbols are pending (the letter above was just committed, if any).
    if (outActive_ && cursor_ == MorseTree::ROOT) {
        if (!outLastWasSpace_ && idle >= timing_.wordGapMs) {
            emit(FrameType::Space, 0);
        }
        if (idle >= timing_.endGapMs) {
            emit(FrameType::End, 0);
        }
    }
}

void App::onFrame(const Frame& f, uint32_t now) {
    (void)now;
    switch (f.type) {
        case FrameType::Letter:
        case FrameType::Space: {
            const bool newMsg = !inHasMsg_ || f.msgId != inMsgId_;
            if (newMsg) {
                inText_.clear();
                inMsgId_ = f.msgId;
                inHasMsg_ = true;
                inComplete_ = false;
                scrollLine_ = 0;
            }
            if (f.type == FrameType::Letter) {
                if (inText_.size() < kMaxIncomingChars) inText_.push_back(f.payload);
            } else {
                if (!inText_.empty() && inText_.back() != ' ' &&
                    inText_.size() < kMaxIncomingChars) {
                    inText_.push_back(' ');
                }
            }
            if (mode_ != Mode::Viewing) unread_ = true;
            clampScroll();
            break;
        }
        case FrameType::End:
            if (inHasMsg_ && f.msgId == inMsgId_) {
                inComplete_ = true;
                // A word-gap space sent just before the end of a message is
                // a trailing space, not a real word separator.
                if (!inText_.empty() && inText_.back() == ' ') inText_.pop_back();
                clampScroll();
            }
            break;
        case FrameType::Ack:
            break;
    }
}

ViewState App::view() const {
    ViewState v;
    v.mode = mode_;
    v.cursor = cursor_;
    v.pendingLetter = MorseTree::letterAt(cursor_);
    v.unread = unread_;
    v.inText = &inText_;
    v.inComplete = inComplete_;
    v.totalLines = static_cast<uint16_t>(wrapText(inText_, layout_.cols).size());
    v.maxScroll = maxScroll();
    v.scrollLine = std::min(scrollLine_, v.maxScroll);
    return v;
}

void App::enterView(uint32_t now) {
    if (cursor_ != MorseTree::ROOT) {
        commitPendingLetter();
        lastSymbolAt_ = now;  // word/end timers restart after leaving the tree
    }
    mode_ = Mode::Viewing;
    unread_ = false;
    scrollLine_ = 0;
}

void App::exitView() {
    mode_ = Mode::Typing;
    scrollLine_ = 0;
}

void App::commitPendingLetter() {
    const char c = MorseTree::letterAt(cursor_);
    cursor_ = MorseTree::ROOT;
    if (c != 0) emit(FrameType::Letter, c);
}

void App::emit(FrameType type, char payload) {
    Frame f;
    f.type = type;
    f.msgId = outMsgId_;
    f.seq = outSeq_++;
    f.payload = payload;

    switch (type) {
        case FrameType::Letter:
            outActive_ = true;
            outLastWasSpace_ = false;
            break;
        case FrameType::Space:
            outLastWasSpace_ = true;
            break;
        case FrameType::End:
            ++outMsgId_;
            outSeq_ = 0;
            outActive_ = false;
            outLastWasSpace_ = true;
            break;
        case FrameType::Ack:
            break;
    }
    if (send_) send_(f);
}

uint16_t App::maxScroll() const {
    const uint16_t total = static_cast<uint16_t>(wrapText(inText_, layout_.cols).size());
    return total > layout_.rows ? static_cast<uint16_t>(total - layout_.rows) : 0;
}

void App::clampScroll() {
    scrollLine_ = std::min(scrollLine_, maxScroll());
}

}  // namespace morseish
