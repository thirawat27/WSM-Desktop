#pragma once
// When a window's picture may be kept to fill in what other windows cover.
//
// A new window is on the Mac screen before macOS' list says so. A picture kept in between shows that
// window, and stayed inside the covered one like a ghost. So a picture is only a candidate until
// macOS has reported its windows several times *after* it was taken, with nothing changed.
#include <cstdint>

namespace wsm::runtime {

class PictureProof {
public:
    enum class Step {
        Nothing,        // the candidate waits for its proof
        Drop,           // the windows changed: the candidate may show what isn't its own
        Take,           // no candidate: this picture becomes one
        Promote,        // the candidate is proven: it is the kept picture now, and this one the candidate
    };

    // `reports`: lists received so far. `change`: counts every change in them. `still_ms`: since the
    // last change. A window that closes fades out for a moment after it left the list.
    Step next(uint64_t reports, uint64_t change, int64_t still_ms) {
        if (taken_ && change != change_) { taken_ = false; return Step::Drop; }
        if (still_ms < 500) return Step::Nothing;
        if (taken_ && reports < reports_ + 4) return Step::Nothing;
        const Step step = taken_ ? Step::Promote : Step::Take;
        if (taken_) proven_ = candidate_;
        candidate_ = picture_;
        taken_ = true;
        reports_ = reports;
        change_ = change;
        return step;
    }
    void reset() { taken_ = false; proven_ = 0; }
    void new_picture() { ++picture_; }
    // The newest picture is the kept one: a still window needs no further round.
    bool done() const { return proven_ == picture_; }

private:
    bool taken_ = false;
    uint64_t reports_ = 0, change_ = 0;
    uint64_t picture_ = 1, candidate_ = 0, proven_ = 0;
};

}  // namespace wsm::runtime
