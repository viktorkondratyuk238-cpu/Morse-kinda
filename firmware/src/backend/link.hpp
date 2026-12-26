#pragma once
#include <cstdint>
#include <deque>
#include <functional>

#include "protocol.hpp"

namespace morseish {

// Reliable single-hop link over the radio.
//
// Outgoing Letter/Space/End frames are queued and retried until the peer ACKs
// them (or `maxAttempts` is reached). Every valid incoming data frame is ACKed,
// including duplicates, but delivered to the handler exactly once.
//
// The frontend radio glue drives this class:
//   loop:
//     link.tick(now);
//     if (radio idle && link.pollTx(frame, now)) radio.startTx(encode(frame));
//     when TX finishes: link.onTxDone(now); radio.startRx();
//     on RX: link.onRx(raw, len, now);
struct LinkConfig {
    uint8_t maxAttempts = 4;   // transmissions per frame before giving up
    uint32_t retryMs = 350;    // wait this long for an ACK before retrying
};

class Link {
public:
    using Config = LinkConfig;
    using DeliverFn = std::function<void(const Frame&)>;

    explicit Link(LinkConfig cfg = LinkConfig());

    // Queue a data frame (Letter/Space/End). Returns false if `frame` is
    // invalid or is an Ack (acks are generated internally).
    bool send(const Frame& frame);

    // Returns the next frame to put on the air: retries first, then queued
    // ACKs, then new data frames. Returns false when nothing to send.
    bool pollTx(Frame& out, uint32_t now);

    // Call when the radio reports the frame from pollTx() was transmitted.
    void onTxDone(uint32_t now);

    // Call with every raw received payload.
    void onRx(const uint8_t* data, uint8_t len, uint32_t now);

    // Advance timers: arms retries or drops a frame after maxAttempts.
    void tick(uint32_t now);

    void setDeliver(DeliverFn fn) { deliver_ = std::move(fn); }

    // Test hooks.
    bool txIdle() const {
        return !hasCur_ && !txBusy_ && !retryPending_ && queue_.empty() && ackQueue_.empty();
    }
    uint8_t attempts() const { return attempts_; }

private:
    bool isDuplicate(uint8_t msgId, uint8_t seq) const;
    void noteReceived(uint8_t msgId, uint8_t seq);
    void queueAck(uint8_t msgId, uint8_t seq);

    LinkConfig cfg_;
    DeliverFn deliver_;

    std::deque<Frame> queue_;     // pending data frames
    std::deque<Frame> ackQueue_;  // pending ACKs (sent before new data)

    Frame cur_{};
    bool hasCur_ = false;
    uint8_t attempts_ = 0;
    bool txBusy_ = false;
    bool txIsData_ = false;
    bool awaitingAck_ = false;
    bool retryPending_ = false;
    uint32_t txDoneAt_ = 0;

    // Receive-side de-duplication (wrap-aware).
    bool rxHasMsg_ = false;
    uint8_t rxMsgId_ = 0;
    uint8_t rxLastSeq_ = 0;
};

}  // namespace morseish
