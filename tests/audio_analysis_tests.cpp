#include "support/audio_analysis.hpp"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

using namespace neurogenic::testing;
int main() try {
    std::size_t passed{}; const auto require = [&](bool value, const char *message) { if (!value) throw std::runtime_error(message); ++passed; };
    PcmCapture sine; sine.sample_rate = 48'000; sine.left.resize(4800); sine.right.resize(4800);
    for (std::size_t i = 0; i < sine.frames(); ++i) sine.left[i] = sine.right[i] =
        float(0.5 * std::sin(2 * std::numbers::pi * 1000 * i / sine.sample_rate));
    const auto values = audio::metrics(sine);
    require(std::abs(values.peak - 0.5) < 1e-5, "known sine peak");
    require(std::abs(values.rms - 0.5 / std::sqrt(2.0)) < 1e-3, "known sine RMS");
    require(std::abs(values.mean) < 1e-3 && values.non_finite == 0, "known sine DC and finite count");
    const auto spectral = audio::spectrum(sine, 4096);
    require(std::abs(spectral.dominant_frequency - 1000) < 4, "interpolated dominant frequency");
    require(spectral.band_energy(950, 1050) > spectral.band_energy(2000, 3000) * 100, "frequency-band energy");
    const auto stereo = audio::stereo(sine);
    require(std::abs(stereo.correlation - 1) < 1e-9 && stereo.side_energy < 1e-12, "mono-compatible stereo");
    PcmCapture inverted = sine; for (auto &sample : inverted.right) sample = -sample;
    const auto inverse = audio::stereo(inverted);
    require(std::abs(inverse.correlation + 1) < 1e-9 && inverse.mid_energy < 1e-12, "polarity-inverted stereo");
    PcmCapture impulse; impulse.sample_rate = 48'000; impulse.left.assign(100, 0); impulse.left[10] = 1; impulse.left[50] = 0.5F;
    const auto detected = audio::onsets(impulse, {.threshold=.1, .release_threshold=.01, .minimum_separation=5});
    require(detected == std::vector<std::size_t>({10, 50}), "bounded onset detection");
    const auto impulse_metrics = audio::metrics(impulse);
    require(impulse_metrics.first_non_silent == 10 && impulse_metrics.last_non_silent == 50 && impulse_metrics.clipped == 1, "onset extent and clipping");
    auto changed = sine; changed.left[123] += 0.01F;
    const auto comparison = audio::compare(sine, changed, 1e-5);
    require(comparison.compatible && !comparison.equal && comparison.first_differing_frame == 123 && comparison.first_differing_channel == 0, "actionable PCM difference");
    require(audio::compare(sine, changed, 0.02).equal, "explicit absolute tolerance");
    std::string error; require(!audio::valid(sine, {.first=4790, .frames=20}, error) && !error.empty(), "invalid window rejected");
    changed.left[0] = std::numeric_limits<float>::quiet_NaN();
    require(!audio::compare(sine, changed, 1).compatible, "non-finite comparison rejected");
    std::cout << "neurogenic.audio-analysis-tests.v1 passed=" << passed << '\n';
    return passed == 13 ? 0 : 1;
} catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
