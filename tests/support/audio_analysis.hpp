#pragma once

#include "scenario_harness.hpp"
#include <limits>

namespace neurogenic::testing::audio {

struct Window { std::size_t first{}, frames{}; };
struct Metrics {
    double peak{}, rms{}, mean{}, energy{}, crest{};
    std::size_t clipped{}, non_finite{};
    double maximum_discontinuity{};
    std::optional<std::size_t> first_non_silent, last_non_silent;
};
struct OnsetOptions {
    double threshold{1.0e-4}, release_threshold{5.0e-5};
    std::size_t minimum_separation{1};
};
struct Spectrum {
    std::uint32_t sample_rate{};
    std::size_t fft_size{};
    std::vector<double> power;
    double dominant_frequency{}, centroid{};
    [[nodiscard]] double band_energy(double minimum_hz, double maximum_hz) const;
};
struct StereoMetrics {
    double left_energy{}, right_energy{}, balance{}, correlation{};
    double mid_energy{}, side_energy{};
};
struct Comparison {
    bool compatible{}, equal{};
    double maximum_error{}, rms_error{};
    std::optional<std::size_t> first_differing_frame;
    std::optional<std::uint16_t> first_differing_channel;
    std::string diagnostic;
};

[[nodiscard]] bool valid(const PcmCapture &, Window, std::string &error);
[[nodiscard]] Metrics metrics(const PcmCapture &, Window = {}, double silence_threshold = 1.0e-6,
                              double clipping_threshold = 1.0);
[[nodiscard]] std::vector<std::size_t> onsets(const PcmCapture &, OnsetOptions, Window = {});
[[nodiscard]] Spectrum spectrum(const PcmCapture &, std::size_t fft_size,
                                std::uint16_t channel = 0, Window = {});
[[nodiscard]] StereoMetrics stereo(const PcmCapture &, Window = {});
[[nodiscard]] Comparison compare(const PcmCapture &, const PcmCapture &,
                                 double absolute_tolerance, double relative_tolerance = 0);

} // namespace neurogenic::testing::audio
