#include "neurogenic/dsp/granular_history.hpp"
#include <array>
#include <atomic>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace {
using neurogenic::granular::RollingCapture;
using neurogenic::granular::RollingCaptureSource;

void require(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}

void fill(RollingCapture &capture, std::size_t frames, float value = 0.25F) {
    std::array<float, 64> left{}, right{};
    left.fill(value);
    right.fill(-value);
    while (frames) {
        const auto count = std::min(frames, left.size());
        capture.process({left.data(), count}, {right.data(), count});
        frames -= count;
    }
}
} // namespace

int main() {
    try {
        RollingCapture capture;
        require(capture.prepare(1000, 2.0F, 2.0F), "prepare capture");
        fill(capture, 2000);
        std::string error;

        require(capture.request_retain(0, 1500, 1, error), "queue long copy");
        capture.begin_callback(16);
        require(capture.snapshot().retention_copied_frames[0] == 16,
                "copy entered audio ownership");
        require(capture.cancel(0), "request cancellation while copying");
        require(capture.snapshot().retention_pending[0],
                "cancel does not release audio-owned bank");
        capture.begin_callback(16);
        require(!capture.snapshot().retention_pending[0] &&
                    capture.snapshot().canceled_requests == 1,
                "callback acknowledges cancellation before reuse");

        require(capture.request_retain(0, 8, 2, error), "queue completion race");
        capture.begin_callback(8);
        require(!capture.cancel(0) && capture.retained(0).has_value(),
                "completion linearizes before late cancellation");
        auto old = capture.retained(0);
        require(old && old->sample->frames() == 8, "published sample exact size");
        const auto old_first = old->sample->interleaved.front();
        require(capture.request_retain(0, 7, 3, error), "replace published region");
        capture.begin_callback(7);
        require(capture.retained(0)->identity == 3 &&
                    old->sample->frames() == 8 &&
                    old->sample->interleaved.front() == old_first,
                "old immutable consumer survives replacement");
        for (int observation = 0; observation < 1000; ++observation)
            require(capture.retained(0)->sample->frames() == 7,
                    "repeated retained observation is read-only");

        require(capture.request_retain(0, 101, 4, error) &&
                    capture.request_retain(1, 101, 5, error),
                "two requests queue independently");
        for (int callback = 0; callback < 202; ++callback)
            capture.begin_callback(1);
        require(capture.retained(0)->identity == 4 &&
                    capture.retained(1)->identity == 5,
                "round-robin materialization prevents starvation");

        require(!capture.request_retain(0, 2001, 6, error) &&
                    error == "invalid retained-region request",
                "oversized request rejected");
        RollingCapture exact;
        require(exact.prepare(1000, 1.0F, 1.0F), "prepare exact capture");
        fill(exact, 10);
        require(!exact.request_retain(0, 11, 7, error) &&
                    error == "requested exact range is not available",
                "exact request is never silently shortened");

        RollingCapture advancing;
        require(advancing.prepare(1000, 1.0F, 1.0F),
                "prepare advancing capture fairness fixture");
        fill(advancing, 1000);
        require(advancing.request_retain(0, 1000, 70, error) &&
                    advancing.request_retain(1, 1000, 71, error),
                "queue two full-history requests");
        std::array<float, 8> advancing_audio{};
        for (int callback = 0; callback < 64; ++callback) {
            advancing.begin_callback(32);
            advancing.capture(RollingCaptureSource::master_post_effects, 0,
                              advancing_audio, advancing_audio);
        }
        const auto advancing_state = advancing.snapshot();
        require(advancing.retained(0)->identity == 70 &&
                    advancing.retained(1)->identity == 71 &&
                    advancing_state.expired_requests == 0,
                "shared callback budget keeps both requests ahead of overwrite");

        // Exercise real concurrent control observation/cancellation against an
        // audio-owned copier. Synchronization only starts the two workers; all
        // RollingCapture coordination uses its production atomics.
        RollingCapture concurrent;
        require(concurrent.prepare(1000, 2.0F, 2.0F), "prepare concurrent capture");
        fill(concurrent, 2000);
        std::atomic<bool> start{};
        std::atomic<bool> done{};
        std::atomic<unsigned> observations{};
        std::thread audio([&] {
            while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
            std::array<float, 1> left{0.5F}, right{-0.5F};
            for (int iteration = 0; iteration < 20000; ++iteration) {
                concurrent.begin_callback(1);
                concurrent.capture(RollingCaptureSource::master_post_effects, 0,
                                   left, right);
            }
            done.store(true, std::memory_order_release);
        });
        std::thread control([&] {
            std::string local_error;
            start.store(true, std::memory_order_release);
            std::uint64_t identity = 100;
            while (!done.load(std::memory_order_acquire)) {
                const auto before = concurrent.snapshot();
                require(before.valid_end >= before.valid_begin,
                        "concurrent history snapshot is coherent");
                if (!before.retention_pending[identity & 1U])
                    (void)concurrent.request_retain(identity & 1U, 128,
                                                    identity++, local_error);
                else if ((identity & 3U) == 0)
                    (void)concurrent.cancel(identity & 1U);
                (void)concurrent.retained(0);
                (void)concurrent.retained(1);
                const auto count = observations.fetch_add(1, std::memory_order_relaxed);
                if (count && count % 257 == 0) concurrent.reset();
                if (count && count % 509 == 0)
                    concurrent.select_source(
                        RollingCaptureSource::master_post_effects, 0);
            }
        });
        audio.join();
        control.join();
        require(observations.load() > 0, "concurrent control path executed");
        for (int callback = 0; callback < 256; ++callback)
            concurrent.begin_callback(128);
        const auto final = concurrent.snapshot();
        require(final.valid_end >= final.valid_begin,
                "final publication remains coherent");

        // A coherent source change takes effect at a callback boundary and
        // invalidates the previous generation rather than mixing sources.
        const auto generation = final.capture_generation;
        concurrent.select_source(RollingCaptureSource::track_post_fader, 42);
        concurrent.begin_callback();
        const auto switched = concurrent.snapshot();
        require(switched.capture_generation != generation &&
                    switched.valid_begin == switched.valid_end,
                "source selection atomically invalidates history generation");

        RollingCapture unavailable;
        require(unavailable.prepare(1000, 1.0F, 1.0F),
                "prepare unavailable-source capture");
        fill(unavailable, 1000);
        require(unavailable.request_retain(0, 128, 900, error),
                "queue retention before source removal");
        unavailable.set_enabled(false);
        for (int callback = 0; callback < 4; ++callback)
            unavailable.begin_callback(32);
        require(unavailable.retained(0) &&
                    unavailable.retained(0)->identity == 900,
                "retention progresses while capture is disabled or source absent");

        std::cout << "rolling capture concurrency tests passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
