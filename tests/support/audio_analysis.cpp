#include "audio_analysis.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <stdexcept>

namespace neurogenic::testing::audio {
namespace {
Window resolved(const PcmCapture &pcm, Window window) {
    if (!window.frames) window.frames = pcm.frames() - std::min(window.first, pcm.frames());
    return window;
}
double mono(const PcmCapture &pcm, std::size_t frame) {
    return pcm.right.empty() ? pcm.left[frame] :
        (static_cast<double>(pcm.left[frame]) + pcm.right[frame]) * 0.5;
}
bool power_of_two(std::size_t value) { return value >= 2 && !(value & (value - 1)); }
}

bool valid(const PcmCapture &pcm, Window window, std::string &error) {
    window = resolved(pcm, window);
    if (!pcm.sample_rate) error = "capture sample rate is zero";
    else if (!pcm.frames() || pcm.channels() < 1 || pcm.channels() > 2)
        error = "capture channel lengths are inconsistent or empty";
    else if (window.first > pcm.frames() || window.frames > pcm.frames() - window.first)
        error = "analysis window is outside the capture";
    else if (!pcm.finite()) error = "capture contains non-finite samples";
    else { error.clear(); return true; }
    return false;
}

Metrics metrics(const PcmCapture &pcm, Window window, double threshold, double clip) {
    if (!std::isfinite(threshold) || threshold < 0 || !std::isfinite(clip) || clip < 0)
        throw std::invalid_argument("invalid PCM metric threshold");
    window = resolved(pcm, window);
    if (window.first > pcm.frames() || window.frames > pcm.frames() - window.first)
        throw std::out_of_range("PCM metric window is outside capture");
    Metrics result; long double sum{}, squares{}; std::size_t count{};
    for (std::size_t frame = window.first; frame < window.first + window.frames; ++frame) {
        const auto inspect = [&](float value) {
            if (!std::isfinite(value)) { ++result.non_finite; return; }
            const auto absolute = std::abs(double(value));
            result.peak = std::max(result.peak, absolute); sum += value; squares += double(value) * value; ++count;
            result.clipped += absolute >= clip;
        };
        inspect(pcm.left[frame]); if (!pcm.right.empty()) inspect(pcm.right[frame]);
        const auto amplitude = std::max(std::abs(double(pcm.left[frame])),
            pcm.right.empty() ? 0.0 : std::abs(double(pcm.right[frame])));
        if (std::isfinite(amplitude) && amplitude > threshold) {
            if (!result.first_non_silent) result.first_non_silent = frame - window.first;
            result.last_non_silent = frame - window.first;
        }
        if (frame > window.first) {
            result.maximum_discontinuity = std::max(result.maximum_discontinuity,
                std::abs(double(pcm.left[frame]) - pcm.left[frame - 1]));
            if (!pcm.right.empty()) result.maximum_discontinuity = std::max(result.maximum_discontinuity,
                std::abs(double(pcm.right[frame]) - pcm.right[frame - 1]));
        }
    }
    if (count) { result.mean = double(sum / count); result.energy = double(squares);
        result.rms = std::sqrt(double(squares / count));
        result.crest = result.rms ? result.peak / result.rms : 0; }
    return result;
}

std::vector<std::size_t> onsets(const PcmCapture &pcm, OnsetOptions options, Window window) {
    if (!std::isfinite(options.threshold) || !std::isfinite(options.release_threshold) ||
        options.threshold <= 0 || options.release_threshold < 0 ||
        options.release_threshold > options.threshold || !options.minimum_separation)
        throw std::invalid_argument("invalid onset options");
    window = resolved(pcm, window); std::vector<std::size_t> result; bool armed = true;
    for (std::size_t i = 0; i < window.frames; ++i) {
        const auto amplitude = std::abs(mono(pcm, window.first + i));
        if (armed && amplitude >= options.threshold &&
            (result.empty() || i - result.back() >= options.minimum_separation)) {
            result.push_back(i); armed = false;
        } else if (!armed && amplitude <= options.release_threshold) armed = true;
    }
    return result;
}

Spectrum spectrum(const PcmCapture &pcm, std::size_t size, std::uint16_t channel, Window window) {
    if (!power_of_two(size) || size > 65'536) throw std::invalid_argument("FFT size must be a power of two in 2..65536");
    if (channel >= pcm.channels()) throw std::invalid_argument("FFT channel is unavailable");
    window = resolved(pcm, window); if (window.frames < size) throw std::invalid_argument("FFT window is shorter than FFT size");
    std::vector<std::complex<double>> bins(size);
    const auto &values = channel ? pcm.right : pcm.left;
    for (std::size_t i = 0; i < size; ++i) bins[i] = double(values[window.first + i]) *
        (0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / double(size - 1)));
    for (std::size_t i = 1, j = 0; i < size; ++i) { std::size_t bit = size >> 1;
        for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(bins[i], bins[j]); }
    for (std::size_t length = 2; length <= size; length <<= 1) {
        const auto root = std::polar(1.0, -2 * std::numbers::pi / double(length));
        for (std::size_t i = 0; i < size; i += length) { std::complex<double> weight{1};
            for (std::size_t j = 0; j < length / 2; ++j) { const auto even = bins[i + j], odd = bins[i + j + length / 2] * weight;
                bins[i + j] = even + odd; bins[i + j + length / 2] = even - odd; weight *= root; } }
    }
    Spectrum result{pcm.sample_rate, size, std::vector<double>(size / 2 + 1)};
    long double weighted{}, total{}; std::size_t peak = 1;
    for (std::size_t i = 0; i < result.power.size(); ++i) { result.power[i] = std::norm(bins[i]) / (size * size);
        if (i && result.power[i] > result.power[peak]) peak = i; total += result.power[i]; weighted += result.power[i] * i; }
    double offset{}; if (peak > 0 && peak + 1 < result.power.size()) { const auto a = result.power[peak - 1], b = result.power[peak], c = result.power[peak + 1];
        const auto denominator = a - 2 * b + c; if (denominator) offset = std::clamp(0.5 * (a - c) / denominator, -0.5, 0.5); }
    result.dominant_frequency = (peak + offset) * pcm.sample_rate / double(size);
    result.centroid = total ? double(weighted / total) * pcm.sample_rate / double(size) : 0;
    return result;
}
double Spectrum::band_energy(double low, double high) const {
    if (!std::isfinite(low) || !std::isfinite(high) || low < 0 || high < low || high > sample_rate * 0.5)
        throw std::invalid_argument("invalid spectral band");
    double result{}; for (std::size_t i = 0; i < power.size(); ++i) { const auto hz = i * sample_rate / double(fft_size);
        if (hz >= low && hz <= high) result += power[i]; } return result;
}
StereoMetrics stereo(const PcmCapture &pcm, Window window) {
    if (pcm.channels() != 2) throw std::invalid_argument("stereo analysis requires two channels");
    window = resolved(pcm, window); StereoMetrics result; long double cross{};
    for (std::size_t i = window.first; i < window.first + window.frames; ++i) { const auto l = pcm.left[i], r = pcm.right[i];
        result.left_energy += l * l; result.right_energy += r * r; cross += l * r;
        const auto mid = (l + r) * 0.5, side = (l - r) * 0.5; result.mid_energy += mid * mid; result.side_energy += side * side; }
    const auto total = result.left_energy + result.right_energy;
    result.balance = total ? (result.right_energy - result.left_energy) / total : 0;
    const auto norm = std::sqrt(result.left_energy * result.right_energy);
    result.correlation = norm ? double(cross / norm) : 0; return result;
}
Comparison compare(const PcmCapture &a, const PcmCapture &b, double absolute, double relative) {
    if (!std::isfinite(absolute) || !std::isfinite(relative) || absolute < 0 || relative < 0)
        throw std::invalid_argument("invalid PCM comparison tolerance");
    Comparison result; if (a.sample_rate != b.sample_rate || a.channels() != b.channels() || a.frames() != b.frames()) {
        result.diagnostic = "capture rate, channels, or frame count differs"; return result; }
    if (!a.finite() || !b.finite()) { result.diagnostic = "capture contains non-finite PCM"; return result; }
    result.compatible = true; long double squares{}; std::size_t samples{};
    for (std::uint16_t channel = 0; channel < a.channels(); ++channel) { const auto &left = channel ? a.right : a.left; const auto &right = channel ? b.right : b.left;
        for (std::size_t frame = 0; frame < left.size(); ++frame) { const auto error = std::abs(double(left[frame]) - right[frame]);
            result.maximum_error = std::max(result.maximum_error, error); squares += error * error; ++samples;
            const auto allowed = absolute + relative * std::max(std::abs(double(left[frame])), std::abs(double(right[frame])));
            if (error > allowed && !result.first_differing_frame) { result.first_differing_frame = frame; result.first_differing_channel = channel; } } }
    result.rms_error = samples ? std::sqrt(double(squares / samples)) : 0; result.equal = !result.first_differing_frame;
    result.diagnostic = result.equal ? "PCM matched" : "PCM differs at frame " + std::to_string(*result.first_differing_frame) + " channel " + std::to_string(*result.first_differing_channel);
    return result;
}
} // namespace neurogenic::testing::audio
