#include "link.hpp"

namespace morseish {

Link::Link(LinkConfig cfg) : cfg_(cfg) {
    if (cfg_.maxAttempts == 0) cfg_.maxAttempts = 1;
}

bool Link::send(const Frame& f) {
    if (f.type == FrameType::Ack || !isValidFrame(f)) return false;
    queue_.push_back(f);
    if (queue_.size() > 16) queue_.pop_front();
    return true;
}

void Link::queueAck(uint8_t msgId, uint8_t seq) {
    Frame a;
    a.type = FrameType::Ack;
    a.msgId = msgId;
    a.seq = seq;
    a.payload = 0;
    ackQueue_.push_back(a);
    if (ackQueue_.size() > 4) ackQueue_.pop_front();
}

bool Link::pollTx(Frame& out, uint32_t now) {
    (void)now;
    if (txBusy_) return false;

    if (retryPending_) {
        retryPending_ = false;
        ++attempts_;
        txBusy_ = true;
        txIsData_ = true;
        out = cur_;
        return true;
    }
    if (!ackQueue_.empty()) {
        out = ackQueue_.front();
        ackQueue_.pop_front();
        txBusy_ = true;
        txIsData_ = false;
        return true;
    }
    if (!hasCur_ && !queue_.empty()) {
        cur_ = queue_.front();
        queue_.pop_front();
        hasCur_ = true;
        attempts_ = 1;
        awaitingAck_ = false;
        retryPending_ = false;
        txBusy_ = true;
        txIsData_ = true;
        out = cur_;
        return true;
    }
    return false;
}

void Link::onTxDone(uint32_t now) {
    txBusy_ = false;
    if (txIsData_) {
        txIsData_ = false;
        awaitingAck_ = true;
        txDoneAt_ = now;
    }
}

void Link::tick(uint32_t now) {
    if (!hasCur_ || !awaitingAck_ || txBusy_ || retryPending_) return;
    if (static_cast<uint32_t>(now - txDoneAt_) < cfg_.retryMs) return;
    if (attempts_ >= cfg_.maxAttempts) {
        // Give up on this frame; the next pollTx() moves on.
        hasCur_ = false;
        awaitingAck_ = false;
    } else {
        retryPending_ = true;
    }
}

bool Link::isDuplicate(uint8_t msgId, uint8_t seq) const {
    if (!rxHasMsg_) return false;
    const int8_t msgDiff = static_cast<int8_t>(msgId - rxMsgId_);
    if (msgDiff > 0) return false;   // newer message
    if (msgDiff < 0) return true;    // stale message from before
    return static_cast<int8_t>(seq - rxLastSeq_) <= 0;
}

void Link::noteReceived(uint8_t msgId, uint8_t seq) {
    rxHasMsg_ = true;
    rxMsgId_ = msgId;
    rxLastSeq_ = seq;
}

void Link::onRx(const uint8_t* data, uint8_t len, uint32_t now) {
    (void)now;
    Frame f;
    if (!decodeFrame(data, len, f)) return;

    if (f.type == FrameType::Ack) {
        if (hasCur_ && cur_.msgId == f.msgId && cur_.seq == f.seq) {
            hasCur_ = false;
            awaitingAck_ = false;
            retryPending_ = false;
        }
        return;
    }

    const bool dup = isDuplicate(f.msgId, f.seq);
    queueAck(f.msgId, f.seq);
    if (dup) return;
    noteReceived(f.msgId, f.seq);
    if (deliver_) deliver_(f);
}

}  // namespace morseish
