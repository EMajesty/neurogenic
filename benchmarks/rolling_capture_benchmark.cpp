#include "neurogenic/dsp/granular_history.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

namespace {

std::uint64_t percentile(std::vector<std::uint64_t> values, double fraction) {
    std::sort(values.begin(), values.end());
    const auto index = static_cast<std::size_t>(
        std::min<double>(values.size() - 1, std::floor(fraction * values.size())));
    return values[index];
}

} // namespace

int main() {
    using neurogenic::granular::RollingCapture;
    using neurogenic::granular::RollingCaptureSource;
    constexpr std::uint32_t sample_rate = 48000;
    constexpr std::size_t iterations = 1024;

    for (const auto block : {64U, 128U, 256U})
        for (const auto requests : {1U, 2U}) {
            RollingCapture capture;
            if (!capture.prepare(sample_rate, 8.0F, 8.0F)) return 2;
            capture.select_source(RollingCaptureSource::physical_input);
            std::vector<float> left(block), right(block);
            for (std::size_t frame = 0; frame < block; ++frame) {
                left[frame] = std::sin(static_cast<float>(frame) * 0.03F);
                right[frame] = std::cos(static_cast<float>(frame) * 0.04F);
            }
            for (std::size_t frame = 0; frame < sample_rate * 8U; frame += block) {
                capture.begin_callback();
                capture.capture(RollingCaptureSource::physical_input, 0, left, right);
            }
            std::string error;
            for (std::size_t slot = 0; slot < requests; ++slot)
                if (!capture.request_retain(slot, sample_rate * 8U,
                                            100 + slot, error)) {
                    std::cerr << error << '\n';
                    return 3;
                }

            std::vector<std::uint64_t> samples;
            samples.reserve(iterations);
            std::size_t completed_at{};
            for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
                const auto started = std::chrono::steady_clock::now();
                capture.begin_callback();
                capture.capture(RollingCaptureSource::physical_input, 0, left, right);
                samples.push_back(static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now() - started).count()));
                const auto state = capture.snapshot();
                if (!state.retention_pending[0] &&
                    (requests == 1 || !state.retention_pending[1])) {
                    completed_at = iteration + 1;
                    break;
                }
            }
            const auto total = std::accumulate(samples.begin(), samples.end(),
                                               std::uint64_t{});
            std::cout << "neurogenic.rolling-capture-benchmark.v1"
                      << " block=" << block
                      << " pending=" << requests
                      << " copy_budget=4096"
                      << " callbacks_to_complete=" << completed_at
                      << " mean_ns=" << total / samples.size()
                      << " median_ns=" << percentile(samples, 0.50)
                      << " p95_ns=" << percentile(samples, 0.95)
                      << " peak_ns=" << *std::max_element(samples.begin(), samples.end())
                      << " expired=" << capture.snapshot().expired_requests
                      << " memory_bytes=" << capture.memory_bytes() << '\n';
        }
}
