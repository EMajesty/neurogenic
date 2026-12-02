#include "neurogenic/dsp/granular.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace neurogenic::granular {
namespace {
constexpr double pi = 3.14159265358979323846;
float finite_clamp(float value, float lo, float hi, float fallback) noexcept {
    return std::isfinite(value) ? std::clamp(value, lo, hi) : fallback;
}
} // namespace

const std::array<float, Kernel::window_table_size> Kernel::hann_table_ = [] {
    std::array<float, Kernel::window_table_size> result{};
    for (std::size_t index = 0; index < result.size(); ++index) {
        const auto phase = static_cast<double>(index) / (result.size() - 1);
        result[index] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * pi * phase));
    }
    return result;
}();

bool SourceView::valid() const noexcept {
    return (interleaved || reader) && channels >= 1 && channels <= 2 && sample_rate != 0 &&
           frames != 0 && region_begin < region_end && region_end <= frames;
}

float SourceView::sample(std::size_t frame, std::uint16_t channel) const noexcept {
    if (reader) return reader(reader_context, frame, channel, version);
    return interleaved[frame * channels + channel];
}

Kernel::Kernel(std::uint32_t sample_rate, std::uint64_t seed) noexcept
    : sample_rate_(sample_rate ? sample_rate : 48000), seed_(seed ? seed : 1) {}

void Kernel::set_source(SourceView source) noexcept { source_ = source; }

void Kernel::set_grain_limit(std::uint16_t limit) noexcept {
    grain_limit_ = std::min<std::uint16_t>(limit, maximum_grains);
}

void Kernel::set_shared_admission(SharedAdmission *admission,
                                  std::uint8_t owner) noexcept {
    shared_admission_ = admission;
    shared_owner_ = std::min<std::uint8_t>(owner, 1);
}

void Kernel::set_shared_requesting(bool requesting) noexcept {
    if (shared_admission_)
        shared_admission_->requesting[shared_owner_] = requesting;
}

void Kernel::set_seed(std::uint64_t seed) noexcept {
    seed_ = seed ? seed : 1;
}

void Kernel::set_voice_gain(std::uint32_t index, float gain) noexcept {
    if (index < voices_.size())
        voices_[index].gain = finite_clamp(gain, 0.0F, 1.0F, 0.0F);
}

void Kernel::set_spawn_delay(double frames) noexcept {
    if (!std::isfinite(frames) || frames < 0.0) return;
    for (auto &voice : voices_)
        if (voice.active) voice.frames_until_spawn = frames;
}

std::uint64_t Kernel::voice_generation(std::uint32_t index) const noexcept {
    return index < voices_.size() ? voices_[index].generation : 0;
}

void Kernel::set_parameters(Parameters value) noexcept {
    value.position = finite_clamp(value.position, 0.0F, 1.0F, 0.0F);
    value.position_spray = finite_clamp(value.position_spray, 0.0F, 1.0F, 0.0F);
    value.duration_ms = finite_clamp(value.duration_ms, 5.0F, 1000.0F, 80.0F);
    value.duration_variation = finite_clamp(value.duration_variation, 0.0F, 1.0F, 0.0F);
    value.density = finite_clamp(value.density, 0.0F, 1000.0F, 12.0F);
    value.density_variation = finite_clamp(value.density_variation, 0.0F, 1.0F, 0.0F);
    value.pitch_semitones = finite_clamp(value.pitch_semitones, -48.0F, 48.0F, 0.0F);
    value.pitch_variation = finite_clamp(value.pitch_variation, 0.0F, 24.0F, 0.0F);
    if (value.pitch_variation_mode > PitchVariationMode::octave)
        value.pitch_variation_mode = PitchVariationMode::continuous;
    if (value.pitch_scale > PitchScale::pentatonic)
        value.pitch_scale = PitchScale::major;
    value.reverse_probability = finite_clamp(value.reverse_probability, 0.0F, 1.0F, 0.0F);
    value.amplitude = finite_clamp(value.amplitude, 0.0F, 1.0F, 0.25F);
    value.amplitude_variation = finite_clamp(value.amplitude_variation, 0.0F, 1.0F, 0.0F);
    value.source_width = finite_clamp(value.source_width, 0.0F, 1.0F, 0.5F);
    value.stereo_spread = finite_clamp(value.stereo_spread, 0.0F, 1.0F, 0.0F);
    value.output_gain = finite_clamp(value.output_gain, 0.0F, 4.0F, 1.0F);
    value.tukey_alpha = finite_clamp(value.tukey_alpha, 0.0F, 1.0F, 0.5F);
    parameters_ = value;
}

bool Kernel::note_on(std::uint32_t index, float pitch) noexcept {
    if (index >= voices_.size()) return false;
    auto &voice = voices_[index];
    // Grains from the preceding occupant keep the last gain they heard. They
    // remain window-bounded but can never follow this slot's new envelope.
    for (auto &grain : grains_)
        if (grain.active && grain.voice == index &&
            grain.voice_generation == voice.generation)
            grain.detached_gain = voice.gain;
    if (++voice.generation == 0) ++voice.generation;
    voice.active = true;
    voice.pitch = finite_clamp(pitch, -48.0F, 48.0F, 0.0F);
    voice.frames_until_spawn = 0.0;
    voice.random_state = seed_ ^ (0x9e3779b97f4a7c15ULL * (index + 1));
    return true;
}

void Kernel::note_off(std::uint32_t index) noexcept {
    if (index < voices_.size()) voices_[index].active = false;
}

bool Kernel::trigger(std::uint32_t voice) noexcept {
    return voice < voices_.size() && spawn(voice);
}

float Kernel::random(Voice &voice) noexcept {
    auto x = voice.random_state;
    x ^= x >> 12U; x ^= x << 25U; x ^= x >> 27U;
    voice.random_state = x;
    const auto bits = (x * 2685821657736338717ULL) >> 40U;
    return static_cast<float>(bits) / static_cast<float>(1ULL << 24U);
}

double Kernel::next_interval(Voice &voice) noexcept {
    if (parameters_.density <= 0.0F) return std::numeric_limits<double>::infinity();
    const auto variation = (static_cast<double>(random(voice)) * 2.0 - 1.0) *
                           parameters_.density_variation;
    const auto density = std::max(0.001, static_cast<double>(parameters_.density) *
                                           (1.0 + variation));
    return static_cast<double>(sample_rate_) / density;
}

bool Kernel::spawn(std::uint32_t voice_index) noexcept {
    if (!source_.valid() || voice_index >= voices_.size()) {
        ++diagnostics_.rejected; return false;
    }
    const auto fair_share = shared_admission_ &&
                            shared_admission_->requesting[0] &&
                            shared_admission_->requesting[1]
        ? static_cast<std::uint16_t>((shared_admission_->limit +
                                     (shared_owner_ == 0 ? 1 : 0)) / 2)
        : std::numeric_limits<std::uint16_t>::max();
    if (active_grains_ >= grain_limit_ ||
        (shared_admission_ &&
         shared_admission_->active_by_owner[shared_owner_] >= fair_share) ||
        (shared_admission_ && shared_admission_->active >= shared_admission_->limit)) {
        ++diagnostics_.rejected;
        if (shared_admission_) ++shared_admission_->rejected;
        return false;
    }
    auto slot = std::find_if(grains_.begin(), grains_.end(), [](const Grain &g) { return !g.active; });
    if (slot == grains_.end()) { ++diagnostics_.rejected; return false; }
    auto &voice = voices_[voice_index];
    if (voice.random_state == 0)
        voice.random_state = seed_ ^ (0x9e3779b97f4a7c15ULL * (voice_index + 1));
    const auto bipolar = [&](float amount) {
        return (random(voice) * 2.0F - 1.0F) * amount;
    };
    const auto region_frames = source_.region_end - source_.region_begin;
    const auto normalized = std::clamp(parameters_.position +
        bipolar(parameters_.position_spray), 0.0F, 1.0F);
    const auto duration_scale = std::max(0.05F, 1.0F + bipolar(parameters_.duration_variation));
    const auto duration = std::max(1U, static_cast<std::uint32_t>(std::llround(
        parameters_.duration_ms * duration_scale * sample_rate_ / 1000.0)));
    auto variation = bipolar(parameters_.pitch_variation);
    switch (parameters_.pitch_variation_mode) {
    case PitchVariationMode::continuous: break;
    case PitchVariationMode::chromatic:
        variation = std::round(variation); break;
    case PitchVariationMode::major_scale: {
        constexpr std::array<std::array<int, 7>, 3> scales{{
            {{0, 2, 4, 5, 7, 9, 11}}, {{0, 2, 3, 5, 7, 8, 10}},
            {{0, 2, 4, 7, 9, 12, 14}}
        }};
        constexpr std::array<int, 3> lengths{7, 7, 5};
        const auto scale_index = static_cast<std::size_t>(parameters_.pitch_scale);
        const auto length = lengths[scale_index];
        const auto degree = static_cast<int>(std::llround(variation * length / 12.0F));
        const auto octave = degree >= 0 ? degree / length
                                        : -((-degree + length - 1) / length);
        const auto index = degree - octave * length;
        variation = static_cast<float>(octave * 12 +
            scales[scale_index][static_cast<std::size_t>(index)]);
        break;
    }
    case PitchVariationMode::octave:
        variation = 12.0F * std::round(variation / 12.0F); break;
    }
    const auto semitones = parameters_.pitch_semitones + voice.pitch + variation;
    auto increment = std::pow(2.0, static_cast<double>(semitones) / 12.0) *
                     static_cast<double>(source_.sample_rate) / sample_rate_;
    if (random(voice) < parameters_.reverse_probability) increment = -increment;
    const auto start = static_cast<double>(source_.region_begin) +
                       normalized * static_cast<double>(region_frames - 1);
    const auto amplitude = parameters_.amplitude *
        std::max(0.0F, 1.0F + bipolar(parameters_.amplitude_variation));
    const auto pan = std::clamp(bipolar(parameters_.stereo_spread), -1.0F, 1.0F);
    const auto left_gain = pan > 0.0F ? 1.0F - pan : 1.0F;
    const auto right_gain = pan < 0.0F ? 1.0F + pan : 1.0F;
    *slot = {true, static_cast<std::uint16_t>(voice_index), voice.generation, source_,
             start, increment, duration, 0, parameters_.window,
             parameters_.boundary, parameters_.interpolation, amplitude,
             left_gain, right_gain, parameters_.tukey_alpha, voice.gain};
    ++active_grains_;
    ++diagnostics_.started;
    if (shared_admission_) {
        ++shared_admission_->active;
        ++shared_admission_->active_by_owner[shared_owner_];
        ++shared_admission_->started;
    }
    return true;
}

std::size_t Kernel::map_index(const SourceView &source, std::int64_t index,
                              Boundary boundary) noexcept {
    const auto begin = static_cast<std::int64_t>(source.region_begin);
    const auto end = static_cast<std::int64_t>(source.region_end);
    if (boundary == Boundary::wrap) {
        const auto length = end - begin;
        auto relative = (index - begin) % length;
        if (relative < 0) relative += length;
        return static_cast<std::size_t>(begin + relative);
    }
    return static_cast<std::size_t>(std::clamp(index, begin, end - 1));
}

bool Kernel::position_valid(const SourceView &source, double position,
                            Boundary boundary) noexcept {
    return boundary != Boundary::stop ||
           (position >= source.region_begin && position < source.region_end);
}

float Kernel::read(const Grain &grain, std::uint16_t channel) const noexcept {
    const auto &source = grain.source;
    if (!source.valid() || !position_valid(source, grain.position, grain.boundary)) return 0.0F;
    const auto base = static_cast<std::int64_t>(std::floor(grain.position));
    const auto fraction = static_cast<float>(grain.position - std::floor(grain.position));
    const auto sample = [&](std::int64_t frame) {
        if (grain.boundary == Boundary::stop &&
            (frame < static_cast<std::int64_t>(source.region_begin) ||
             frame >= static_cast<std::int64_t>(source.region_end))) return 0.0F;
        const auto mapped = map_index(source, frame, grain.boundary);
        const auto source_channel = source.channels == 1 ? 0U : std::min<std::uint16_t>(channel, 1);
        return source.sample(mapped, source_channel);
    };
    if (grain.interpolation == Interpolation::linear)
        return sample(base) + (sample(base + 1) - sample(base)) * fraction;
    const auto p0 = sample(base - 1), p1 = sample(base), p2 = sample(base + 1), p3 = sample(base + 2);
    const auto a = -0.5F * p0 + 1.5F * p1 - 1.5F * p2 + 0.5F * p3;
    const auto b = p0 - 2.5F * p1 + 2.0F * p2 - 0.5F * p3;
    const auto c = -0.5F * p0 + 0.5F * p2;
    return ((a * fraction + b) * fraction + c) * fraction + p1;
}

float Kernel::evaluate_window(Window window, std::uint32_t age,
                              std::uint32_t duration, float alpha) noexcept {
    if (duration <= 1) return window == Window::rectangular ? 1.0F : 0.0F;
    const auto x = std::clamp(static_cast<double>(age) / (duration - 1), 0.0, 1.0);
    switch (window) {
    case Window::hann: return static_cast<float>(0.5 - 0.5 * std::cos(2.0 * pi * x));
    case Window::triangle: return static_cast<float>(1.0 - std::abs(2.0 * x - 1.0));
    case Window::tukey: {
        alpha = finite_clamp(alpha, 0.0F, 1.0F, 0.5F);
        if (alpha <= 0.0F) return 1.0F;
        if (x < alpha / 2.0) return static_cast<float>(0.5 * (1.0 + std::cos(pi * (2.0 * x / alpha - 1.0))));
        if (x > 1.0 - alpha / 2.0) return static_cast<float>(0.5 * (1.0 + std::cos(pi * (2.0 * x / alpha - 2.0 / alpha + 1.0))));
        return 1.0F;
    }
    case Window::rectangular: return 1.0F;
    }
    return 0.0F;
}

float Kernel::grain_window(const Grain &grain) noexcept {
    if (grain.window != Window::hann)
        return evaluate_window(grain.window, grain.age, grain.duration,
                               grain.tukey_alpha);
    if (grain.duration <= 1) return 0.0F;
    const auto table_position = static_cast<double>(grain.age) *
        (window_table_size - 1) / (grain.duration - 1);
    const auto first = static_cast<std::size_t>(table_position);
    const auto second = std::min(first + 1, window_table_size - 1);
    const auto fraction = static_cast<float>(table_position - first);
    return hann_table_[first] + (hann_table_[second] - hann_table_[first]) * fraction;
}

void Kernel::process(std::span<float> left, std::span<float> right,
                     std::span<const Trigger> triggers) noexcept {
    const auto frames = std::min(left.size(), right.size());
    std::size_t trigger_index{};
    for (std::size_t frame = 0; frame < frames; ++frame) {
        std::size_t starts{};
        while (trigger_index < triggers.size() && triggers[trigger_index].frame_offset == frame) {
            if (starts++ < maximum_starts_per_frame) (void)trigger(triggers[trigger_index].voice);
            else ++diagnostics_.rejected;
            ++trigger_index;
        }
        for (std::size_t index = 0; index < voices_.size(); ++index) {
            auto &voice = voices_[index];
            if (!voice.active || parameters_.density <= 0.0F) continue;
            if (voice.frames_until_spawn <= 0.0) {
                if (starts++ < maximum_starts_per_frame) (void)spawn(index);
                else ++diagnostics_.rejected;
                voice.frames_until_spawn += next_interval(voice);
            }
            voice.frames_until_spawn -= 1.0;
        }
        float sum_left{}, sum_right{};
        for (auto &grain : grains_) {
            if (!grain.active) continue;
            if (grain.age >= grain.duration || !position_valid(grain.source, grain.position, grain.boundary)) {
                grain.active = false; --active_grains_; ++diagnostics_.retired;
                if (shared_admission_) {
                    --shared_admission_->active;
                    --shared_admission_->active_by_owner[shared_owner_];
                    ++shared_admission_->retired;
                }
                continue;
            }
            const auto &owner = voices_[grain.voice];
            const auto voice_gain = owner.generation == grain.voice_generation
                                      ? owner.gain : grain.detached_gain;
            const auto envelope = grain_window(grain) * grain.amplitude *
                                  voice_gain;
            const auto source_left = read(grain, 0);
            const auto source_right = read(grain, grain.source.channels == 1 ? 0 : 1);
            const auto mid = 0.5F * (source_left + source_right);
            const auto side = 0.5F * (source_left - source_right) *
                              (2.0F * parameters_.source_width);
            sum_left += (mid + side) * envelope * grain.left_gain;
            sum_right += (mid - side) * envelope * grain.right_gain;
            grain.position += grain.increment;
            ++grain.age;
            if (grain.age >= grain.duration) {
                grain.active = false; --active_grains_; ++diagnostics_.retired;
                if (shared_admission_) {
                    --shared_admission_->active;
                    --shared_admission_->active_by_owner[shared_owner_];
                    ++shared_admission_->retired;
                }
            }
        }
        const auto safe = [&](float value) {
            value *= parameters_.output_gain;
            return std::isfinite(value) && std::abs(value) >= 1.0e-30F ? value : 0.0F;
        };
        left[frame] += safe(sum_left);
        right[frame] += safe(sum_right);
    }
}

void Kernel::reset() noexcept {
    if (shared_admission_) {
        shared_admission_->active = static_cast<std::uint16_t>(
            shared_admission_->active >= active_grains_
                ? shared_admission_->active - active_grains_ : 0);
        shared_admission_->retired += active_grains_;
        shared_admission_->active_by_owner[shared_owner_] =
            shared_admission_->active_by_owner[shared_owner_] >= active_grains_
                ? shared_admission_->active_by_owner[shared_owner_] - active_grains_
                : 0;
        shared_admission_->requesting[shared_owner_] = false;
    }
    grains_ = {}; voices_ = {}; diagnostics_ = {};
    active_grains_ = 0;
}

Diagnostics Kernel::diagnostics() const noexcept {
    auto result = diagnostics_;
    result.active_grains = active_grains_;
    result.active_voices = static_cast<std::uint16_t>(std::count_if(voices_.begin(), voices_.end(), [](const Voice &v) { return v.active; }));
    return result;
}

} // namespace neurogenic::granular
