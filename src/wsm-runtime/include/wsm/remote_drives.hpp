#pragma once
// Drives mapped from a NAS or another PC, for the share in macOS (~/Windows).
//
// Windows answers for a drive whose server is gone only after up to a minute. Such a question is
// asked on a thread of its own; whoever needs the answer waits a moment, then goes on without the
// drive, so the list and the other drives never wait for it.
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace wsm::runtime {

struct DriveSpace { uint64_t free = 0, total = 0; };

class RemoteDrives {
public:
    using Probe = std::function<std::optional<DriveSpace>(char letter)>;   // empty: can't be reached
    using Clock = std::chrono::steady_clock;

    explicit RemoteDrives(Probe probe, std::chrono::milliseconds patience = std::chrono::milliseconds(1500),
                          std::chrono::milliseconds good_for = std::chrono::seconds(10))
        : state_(std::make_shared<State>()), patience_(patience), good_for_(good_for) { state_->probe = std::move(probe); }

    // Its space when the drive answers, or answered within the last moments; empty otherwise.
    std::optional<DriveSpace> reach(char letter) {
        const auto st = state_;
        std::unique_lock<std::mutex> lk(st->mu);
        Drive& d = st->drives[letter];              // a map's entries stay where they are
        if (d.asked && Clock::now() - d.answered < good_for_) return d.space;
        // One question at a time for each drive: they must not pile up on one that is gone.
        if (!d.asking) {
            d.asking = true;
            std::thread([st, letter] {
                auto space = st->probe(letter);
                std::lock_guard<std::mutex> l(st->mu);
                Drive& a = st->drives[letter];
                a.space = space;
                a.answered = Clock::now();
                a.asked = true;
                a.asking = false;
                ++a.answers;
                st->cv.notify_all();
            }).detach();
        }
        const uint64_t before = d.answers;
        // Known to be gone: don't let every request wait again while that is asked anew.
        const auto wait = d.asked && !d.space ? std::chrono::milliseconds(0) : patience_;
        if (!st->cv.wait_for(lk, wait, [&] { return d.answers != before; }) && d.asking) {
            if (wait.count()) { d.space.reset(); d.asked = true; }      // `answered` stays old: asked again next time
            return {};
        }
        return d.space;
    }

private:
    struct Drive {
        std::optional<DriveSpace> space;
        Clock::time_point answered{};
        bool asked = false, asking = false;
        uint64_t answers = 0;
    };
    struct State {                                  // outlives this object while a question is open
        std::mutex mu;
        std::condition_variable cv;
        std::map<char, Drive> drives;
        Probe probe;
    };
    std::shared_ptr<State> state_;
    std::chrono::milliseconds patience_, good_for_;
};

}  // namespace wsm::runtime
