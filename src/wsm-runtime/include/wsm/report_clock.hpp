#pragma once
// Up to which moment it is known what was on the Mac screen.
//
// macOS puts a new window on its screen before anything tells WSM about it, so a picture may only be
// shown once a look at macOS' windows that was taken *after* it has arrived. Counting the reports
// isn't enough: several that were held up arrive together and are all old. So each one carries the
// time macOS took it, by a clock of its own; the quickest of the last seconds tells how that clock
// and ours relate.
#include <algorithm>
#include <cstdint>

namespace wsm::runtime {

class ReportClock {
public:
    // `guest_ms`: before macOS looked; `now`: the report has arrived.
    void report(double guest_ms, int64_t now) {
        const double away = static_cast<double>(now) - guest_ms;
        // Paused, restarted or started anew: the old relation means nothing.
        if (started_ && (away > std::min(away_, old_away_) + 1000 || away < std::min(away_, old_away_) - 1000)) started_ = false;
        if (!started_) {
            started_ = true;
            away_ = old_away_ = away;
            turned_ = late_turned_ = now;
            proven_ = now - 1;
            late_ = old_late_ = 0;
        }
        if (now - turned_ >= 5000) { old_away_ = away_; away_ = away; turned_ = now; }
        away_ = std::min(away_, away);
        if (now - late_turned_ >= 1000) { old_late_ = late_; late_ = 0; late_turned_ = now; }
        late_ = std::max(late_, now - proven_);
        proven_ = std::max(proven_, static_cast<int64_t>(guest_ms + std::min(away_, old_away_)));
    }
    void reset() { *this = {}; }

    // Pictures that arrived up to then may be shown. The steady delay, the longest one of the last
    // moments, keeps an animation even: pictures appear as far apart as they came.
    int64_t delay() const { return std::clamp<int64_t>(std::max(late_, old_late_) + 2, 10, 200); }
    int64_t shown_until(int64_t now) const {
        if (!started_) return INT64_MIN;
        // Nothing heard for long: a picture that moves is worth more than certainty.
        if (now - proven_ > 3000) return now;
        return std::min(proven_, now - delay());
    }

private:
    bool started_ = false;
    double away_ = 0, old_away_ = 0;
    int64_t turned_ = 0, late_turned_ = 0, proven_ = 0, late_ = 0, old_late_ = 0;
};

}  // namespace wsm::runtime
