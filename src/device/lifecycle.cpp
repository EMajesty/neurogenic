#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/dsp/granular_history.hpp"
#include "neurogenic/device/assets.hpp"
#include "neurogenic/dsp/granular.hpp"
#include "neurogenic/audio/mixer.hpp"
#include "neurogenic/dsp/effect_chain.hpp"
#include "neurogenic/instrument/subtractive_synth.hpp"
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <limits>
#include <set>
#include <type_traits>

namespace neurogenic {
namespace {
float parameter_value(const DeviceInstanceState &state, std::string_view id,
                      float fallback) {
    const auto found = std::find_if(
        state.parameter_values.begin(), state.parameter_values.end(),
        [&](const auto &value) { return value.id.value == id; });
    return found == state.parameter_values.end() ? fallback : found->value;
}
class MissingDevice final : public DeviceProcessor {
  public:
    explicit MissingDevice(bool effect) : effect_(effect) {}
    bool prepare(const DevicePrepareSpecification &, const DeviceInstanceState &,
                 std::string &error) override { error.clear(); return true; }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        if (effect_) {
            std::copy(context.input_left.begin(), context.input_left.end(),
                      context.output_left.begin());
            std::copy(context.input_right.begin(), context.input_right.end(),
                      context.output_right.begin());
        } else {
            std::fill(context.output_left.begin(), context.output_left.end(), 0);
            std::fill(context.output_right.begin(), context.output_right.end(), 0);
        }
    }
    void reset() noexcept override {}
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &, std::string &error) const override {
        error.clear(); return true;
    }
  private:
    bool effect_{};
};

// The production sampler's voices and immutable sample versions remain owned
// by AudioEngine. This lifecycle adapter represents that already-rendered
// source in a prepared track chain without introducing a second voice pool.
class NativeSamplerAdapter final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs != 2 || spec.audio_outputs != 2) {
            error = "host-rendered sampler adapter requires stereo input";
            return false;
        }
        state_ = state;
        error.clear();
        return true;
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        std::copy(context.input_left.begin(), context.input_left.end(),
                  context.output_left.begin());
        std::copy(context.input_right.begin(), context.input_right.end(),
                  context.output_right.begin());
    }
    void reset() noexcept override {}
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_;
        error.clear();
        return true;
    }
  private:
    DeviceInstanceState state_;
};

class ProofInstrument final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_outputs != 2 || spec.maximum_block_size == 0) {
            error = "proof instrument requires stereo output"; return false;
        }
        state_ = state;
        gain_ = parameter_value(state, "gain",
                                state.parameters.empty() ? 0.25F
                                                         : state.parameters[0]);
        error.clear(); return std::isfinite(gain_);
    }
    void activate() noexcept override { active_ = false; }
    void process(DeviceProcessContext &context) noexcept override {
        std::size_t cursor{};
        const auto render = [&](std::size_t end) {
            const float value = active_ ? velocity_ * gain_ : 0.0F;
            std::fill(context.output_left.begin() + cursor,
                      context.output_left.begin() + end, value);
            std::fill(context.output_right.begin() + cursor,
                      context.output_right.begin() + end, value);
            cursor = end;
        };
        for (const auto &event : context.events) {
            const auto offset = std::min<std::size_t>(event.frame_offset,
                                                       context.output_left.size());
            render(offset);
            if (event.type == DeviceEventType::note_on) {
                active_ = true; velocity_ = event.value; owner_ = event.note;
            } else if (event.type == DeviceEventType::note_off &&
                       event.note == owner_) {
                active_ = false;
            } else if ((event.type == DeviceEventType::parameter ||
                        event.type == DeviceEventType::modulation) &&
                       event.runtime_parameter == 0) {
                gain_ = std::clamp(event.value, 0.0F, 1.0F);
            }
        }
        render(context.output_left.size());
    }
    void reset() noexcept override { active_ = false; owner_ = {}; }
    void deactivate() noexcept override { reset(); }
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_; error.clear(); return true;
    }
  private:
    DeviceInstanceState state_;
    NoteIdentity owner_{};
    float gain_{0.25F}, velocity_{};
    bool active_{};
};

class ProofEffect final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs == 0 || spec.audio_outputs != 2) {
            error = "proof effect requires audio input and stereo output";
            return false;
        }
        state_ = state;
        gain_ = parameter_value(state, "gain",
                                state.parameters.empty() ? 1.0F
                                                         : state.parameters[0]);
        error.clear(); return std::isfinite(gain_);
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        std::size_t cursor{};
        const auto render = [&](std::size_t end) {
            for (; cursor < end; ++cursor) {
                context.output_left[cursor] = context.input_left[cursor] * gain_;
                context.output_right[cursor] = context.input_right[cursor] * gain_;
            }
        };
        for (const auto &event : context.events) {
            render(std::min<std::size_t>(event.frame_offset,
                                         context.output_left.size()));
            if ((event.type == DeviceEventType::parameter ||
                 event.type == DeviceEventType::modulation) &&
                event.runtime_parameter == 0)
                gain_ = std::clamp(event.value, 0.0F, 2.0F);
        }
        render(context.output_left.size());
    }
    void reset() noexcept override {}
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_; error.clear(); return true;
    }
  private:
    DeviceInstanceState state_;
    float gain_{1.0F};
};

class NativeEffectDevice final : public DeviceProcessor {
  public:
    explicit NativeEffectDevice(EffectProcessorType type) : type_(type) {}

    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs == 0 || spec.audio_outputs != 2 ||
            spec.maximum_block_size == 0) {
            error = "native effect requires audio input and stereo output";
            return false;
        }
        sample_rate_ = std::max(1U, spec.sample_rate);
        state_ = state;
        const auto descriptors = effect_parameter_descriptors(type_);
        parameter_count_ = descriptors.size();
        parameters_.fill(0.0F);
        for (std::size_t index = 0; index < descriptors.size(); ++index)
            parameters_[index] = parameter_value(
                state, descriptors[index].stable_id,
                descriptors[index].default_value);
        wet_ = parameter_value(state, "wet", 1.0F);
        if (!std::isfinite(wet_) || wet_ < 0.0F || wet_ > 1.0F) {
            error = "invalid native effect wet value";
            return false;
        }
        if (type_ == EffectProcessorType::stereo_delay) {
            const auto frames = static_cast<std::size_t>(sample_rate_) * 2 + 1;
            delay_left_.assign(frames, 0.0F);
            delay_right_.assign(frames, 0.0F);
        } else {
            delay_left_.clear();
            delay_right_.clear();
        }
        reset();
        error.clear();
        return true;
    }

    void activate() noexcept override {}

    void process(DeviceProcessContext &context) noexcept override {
        std::size_t cursor{};
        const auto render = [&](std::size_t end) {
            for (; cursor < end; ++cursor) {
                const auto dry_left = context.input_left[cursor];
                const auto dry_right = context.input_right[cursor];
                auto left = dry_left;
                auto right = dry_right;
                if (type_ == EffectProcessorType::gain) {
                    left *= parameters_[0];
                    right *= parameters_[0];
                } else if (type_ == EffectProcessorType::stereo_delay) {
                    const auto delay = std::clamp<std::size_t>(
                        static_cast<std::size_t>(parameters_[0] * sample_rate_),
                        1, delay_left_.size() - 1);
                    const auto read =
                        (delay_cursor_ + delay_left_.size() - delay) %
                        delay_left_.size();
                    const auto delayed_left = delay_left_[read];
                    const auto delayed_right = delay_right_[read];
                    delay_left_[delay_cursor_] =
                        left + delayed_right * parameters_[1];
                    delay_right_[delay_cursor_] =
                        right + delayed_left * parameters_[1];
                    left = left * (1.0F - parameters_[2]) +
                           delayed_left * parameters_[2];
                    right = right * (1.0F - parameters_[2]) +
                            delayed_right * parameters_[2];
                    delay_cursor_ = (delay_cursor_ + 1) % delay_left_.size();
                } else if (type_ == EffectProcessorType::low_pass_filter) {
                    const auto coefficient = std::clamp(
                        2.0F * std::sin(3.14159265358979323846F *
                                        std::min(parameters_[0],
                                                 sample_rate_ * 0.45F) /
                                        sample_rate_),
                        0.0001F, 0.99F);
                    const auto damping = 2.0F - 1.9F * parameters_[1];
                    filter_band_left_ += coefficient *
                        (left - filter_left_ - damping * filter_band_left_);
                    filter_left_ += coefficient * filter_band_left_;
                    filter_band_right_ += coefficient *
                        (right - filter_right_ - damping * filter_band_right_);
                    filter_right_ += coefficient * filter_band_right_;
                    left = filter_left_;
                    right = filter_right_;
                } else {
                    const auto normal =
                        std::max(0.0001F, std::tanh(parameters_[0]));
                    const auto saturated_left =
                        std::tanh(left * parameters_[0]) / normal;
                    const auto saturated_right =
                        std::tanh(right * parameters_[0]) / normal;
                    left += (saturated_left - left) * parameters_[1];
                    right += (saturated_right - right) * parameters_[1];
                }
                context.output_left[cursor] =
                    dry_left + (left - dry_left) * wet_;
                context.output_right[cursor] =
                    dry_right + (right - dry_right) * wet_;
            }
        };
        for (const auto &event : context.events) {
            render(std::min<std::size_t>(event.frame_offset,
                                         context.output_left.size()));
            if (event.type != DeviceEventType::parameter &&
                event.type != DeviceEventType::modulation)
                continue;
            if (event.runtime_parameter < parameter_count_)
                parameters_[event.runtime_parameter] = event.value;
            else if (event.runtime_parameter == parameter_count_)
                wet_ = std::clamp(event.value, 0.0F, 1.0F);
        }
        render(context.output_left.size());
    }

    void reset() noexcept override {
        filter_left_ = filter_right_ = 0.0F;
        filter_band_left_ = filter_band_right_ = 0.0F;
        delay_cursor_ = 0;
        std::fill(delay_left_.begin(), delay_left_.end(), 0.0F);
        std::fill(delay_right_.begin(), delay_right_.end(), 0.0F);
    }
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_;
        error.clear();
        return true;
    }

  private:
    EffectProcessorType type_;
    DeviceInstanceState state_;
    std::array<float, maximum_effect_parameters> parameters_{};
    std::size_t parameter_count_{};
    std::uint32_t sample_rate_{48000};
    float wet_{1.0F};
    float filter_left_{}, filter_right_{};
    float filter_band_left_{}, filter_band_right_{};
    std::vector<float> delay_left_, delay_right_;
    std::size_t delay_cursor_{};
};

class NativeSubtractiveSynthDevice final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs != 0 || spec.audio_outputs != 2 ||
            !spec.maximum_block_size) {
            error = "subtractive synth requires note input and stereo output";
            return false;
        }
        synth_ = std::make_unique<SubtractiveSynth>(spec.sample_rate, 32);
        state_ = state;
        constexpr std::array<std::string_view, 12> identities{
            "waveform", "attack", "decay", "sustain", "release", "cutoff",
            "resonance", "pulse-width", "velocity-sensitivity", "gain",
            "filter-enabled", "pitch"};
        for (const auto &value : state.parameter_values) {
            const auto identity = std::find(identities.begin(), identities.end(),
                                            value.id.value);
            if (identity == identities.end() ||
                !synth_->set_parameter(
                    static_cast<std::uint32_t>(identity - identities.begin() + 1),
                    value.value)) {
                error = "invalid subtractive synth parameter state";
                synth_.reset();
                return false;
            }
        }
        error.clear();
        return true;
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        if (!synth_) return;
        std::fill(context.output_left.begin(), context.output_left.end(), 0.0F);
        std::fill(context.output_right.begin(), context.output_right.end(), 0.0F);
        std::size_t cursor{};
        const auto render = [&](std::size_t end) {
            if (end > cursor)
                synth_->process(context.output_left.subspan(cursor, end - cursor),
                                context.output_right.subspan(cursor, end - cursor));
            cursor = end;
        };
        for (const auto &event : context.events) {
            render(std::min<std::size_t>(event.frame_offset,
                                         context.output_left.size()));
            switch (event.type) {
            case DeviceEventType::note_off:
                synth_->note_off(event.pitch, event.note);
                break;
            case DeviceEventType::note_on:
                synth_->note_on(event.pitch, event.value, event.note);
                break;
            case DeviceEventType::performance_slot_off:
            case DeviceEventType::performance_slot_on:
                break;
            case DeviceEventType::parameter:
            case DeviceEventType::modulation:
                (void)synth_->set_parameter(event.runtime_parameter + 1,
                                            event.value);
                break;
            case DeviceEventType::transport:
                break;
            }
        }
        render(context.output_left.size());
    }
    void reset() noexcept override { if (synth_) synth_->reset(); }
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_;
        error.clear();
        return true;
    }

  private:
    std::unique_ptr<SubtractiveSynth> synth_;
    DeviceInstanceState state_;
};

class NativeDroneSynthDevice final : public DeviceProcessor {
  public:
    static constexpr std::size_t parameter_count = 40;
    static constexpr std::size_t pitched_voices = 8;
    static constexpr std::size_t continuous_voice = pitched_voices;
    static constexpr std::size_t voice_count = pitched_voices + 1;

    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs != 0 || spec.audio_outputs != 2 ||
            spec.sample_rate < 8000 || !spec.maximum_block_size) {
            error = "drone synth requires note input and stereo output";
            return false;
        }
        sample_rate_ = spec.sample_rate;
        state_ = state;
        values_ = defaults();
        for (const auto &parameter : state.parameter_values) {
            const auto index = parameter_index(parameter.id.value);
            if (index >= parameter_count || !std::isfinite(parameter.value)) {
                error = "invalid drone parameter state";
                return false;
            }
            values_[index] = parameter.value;
        }
        effective_ = values_;
        smoothed_ = values_;
        random_state_ = seed_value();
        reset();
        continuous_latched_off_ = false;
        continuous_was_enabled_ = values_[8] >= 0.5F;
        error.clear();
        return true;
    }

    void activate() noexcept override {
        if (values_[8] >= 0.5F && !continuous_latched_off_)
            start_continuous();
    }

    void process(DeviceProcessContext &context) noexcept override {
        std::fill(context.output_left.begin(), context.output_left.end(), 0.0F);
        std::fill(context.output_right.begin(), context.output_right.end(), 0.0F);
        effective_ = values_;
        std::size_t event_index{};
        for (std::size_t frame = 0; frame < context.output_left.size(); ++frame) {
            while (event_index < context.events.size() &&
                   context.events[event_index].frame_offset <= frame)
                handle_event(context.events[event_index++]);
            float left{}, right{};
            update_smoothing();
            for (auto &voice : voices_)
                if (voice.active) render_voice(voice, left, right);
            output_current_ += (clamped(39) - output_current_) * 0.0015F;
            const auto finite = std::isfinite(left) && std::isfinite(right);
            context.output_left[frame] = finite ? left * output_current_ : 0.0F;
            context.output_right[frame] = finite ? right * output_current_ : 0.0F;
            if (!finite) reset_signal_state();
        }
    }

    void reset() noexcept override {
        voices_.fill({});
        continuous_latched_off_ = values_[8] >= 0.5F;
        continuous_was_enabled_ = values_[8] >= 0.5F;
        output_current_ = std::clamp(values_[39], 0.0F, 1.5F);
        age_counter_ = 0;
        random_state_ = seed_value();
    }
    void deactivate() noexcept override {}

    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_;
        state.parameter_values.clear();
        const auto ids = identities();
        state.parameter_values.reserve(ids.size());
        for (std::size_t index = 0; index < ids.size(); ++index)
            state.parameter_values.push_back(
                {{std::string(ids[index])}, values_[index]});
        error.clear();
        return true;
    }

  private:
    enum class Envelope : std::uint8_t { attack, decay, sustain, release };
    struct Resonator { float integrator_one{}, integrator_two{}; };
    struct Voice {
        NoteIdentity owner{};
        std::uint64_t age{};
        std::array<double, 3> phase{};
        std::array<Resonator, 6> resonators{};
        float envelope{}, release_start{}, velocity{1.0F};
        float feedback{}, smooth_random{}, random_target{}, hold_phase{};
        float lfo_phase{}, spatial_phase{};
        // A separate slow phase keeps the resonator bank from tracking the
        // pitch LFO in lockstep.  It is voice-local and bounded, so the
        // callback remains allocation-free and deterministic.
        float resonator_phase{};
        Envelope stage{Envelope::attack};
        std::uint8_t pitch{60};
        bool active{}, continuous{}, continuous_releasing{};
    };

    static constexpr std::array<std::string_view, parameter_count> identities() {
        return {"pitch", "structure", "interaction", "fold", "resonance",
                "motion", "space", "intensity", "continuous",
                "continuous-note", "polyphony", "attack", "decay",
                "sustain", "release", "velocity", "osc-a-shape",
                "osc-a-level", "osc-b-ratio", "osc-b-detune",
                "osc-b-shape", "osc-b-level", "osc-c-ratio",
                "osc-c-shape", "osc-c-level", "phase-mod", "ring-mod",
                "coupling", "feedback", "drive", "resonator-tune",
                "resonator-spread", "resonator-decay", "resonator-mix",
                "motion-rate", "random-depth", "seed", "stereo-rate",
                "width", "output"};
    }
    static constexpr std::array<float, parameter_count> defaults() {
        return {0, .35F, .25F, .2F, .35F, .25F, .6F, .35F, 0, 36, 4,
                .08F, .5F, .8F, 2.5F, .7F, .15F, .75F, 1.5F, 7,
                .45F, .55F, .5F, 0, .35F, .2F, .15F, .15F, .1F, 6,
                0, .35F, .65F, .45F, .08F, .25F, 104, .05F, .75F, .5F};
    }
    static std::size_t parameter_index(std::string_view identity) noexcept {
        const auto ids = identities();
        const auto found = std::find(ids.begin(), ids.end(), identity);
        return found == ids.end() ? parameter_count
                                  : static_cast<std::size_t>(found - ids.begin());
    }
    float clamped(std::size_t index) const noexcept {
        const auto value = smoothed_[index];
        return std::isfinite(value) ? value : defaults()[index];
    }
    void update_smoothing() noexcept {
        const auto coefficient = 1.0F - std::exp(-1.0F /
            (0.012F * static_cast<float>(sample_rate_)));
        for (std::size_t index = 0; index < parameter_count; ++index) {
            const auto discrete = index == 8 || index == 10 || index == 36;
            if (discrete) smoothed_[index] = effective_[index];
            else smoothed_[index] += (effective_[index] - smoothed_[index]) *
                                     coefficient;
        }
    }
    std::uint32_t seed_value() const noexcept {
        return std::max(1U, static_cast<std::uint32_t>(
            std::clamp(values_[36], 1.0F, 65535.0F)));
    }
    float random_bipolar() noexcept {
        auto value = random_state_;
        value ^= value << 13U; value ^= value >> 17U; value ^= value << 5U;
        random_state_ = value ? value : 1U;
        return static_cast<float>(random_state_ & 0x00ffffffU) /
                   static_cast<float>(0x00800000U) - 1.0F;
    }
    static float poly_blep(float phase, float increment) noexcept {
        if (phase < increment) {
            const auto x = phase / increment;
            return x + x - x * x - 1.0F;
        }
        if (phase > 1.0F - increment) {
            const auto x = (phase - 1.0F) / increment;
            return x * x + x + x + 1.0F;
        }
        return 0.0F;
    }
    static float oscillator(float phase, float increment, float shape) noexcept {
        constexpr float tau = 6.2831853071795864769F;
        const auto sine = std::sin(tau * phase);
        auto saw = 2.0F * phase - 1.0F;
        saw -= poly_blep(phase, std::min(increment, 0.49F));
        const auto triangle = 2.0F * std::fabs(2.0F * phase - 1.0F) - 1.0F;
        shape = std::clamp(shape, 0.0F, 1.0F);
        return shape < 0.5F
            ? std::lerp(sine, triangle, shape * 2.0F)
            : std::lerp(triangle, saw, (shape - 0.5F) * 2.0F);
    }
    static float fold(float input, float amount) noexcept {
        const auto gain = 1.0F + std::clamp(amount, 0.0F, 1.0F) * 7.0F;
        auto value = std::fmod(input * gain + 3.0F, 4.0F);
        if (value < 0.0F) value += 4.0F;
        value = value < 2.0F ? value - 1.0F : 3.0F - value;
        return value;
    }
    static float midi_frequency(float note) noexcept {
        return 440.0F * std::exp2((note - 69.0F) / 12.0F);
    }
    void start_voice(Voice &voice, std::uint8_t pitch, float velocity,
                     NoteIdentity owner, bool continuous) noexcept {
        voice = {};
        voice.owner = owner;
        voice.pitch = pitch;
        voice.velocity = continuous ? 1.0F : std::clamp(velocity, 0.0F, 1.0F);
        voice.age = ++age_counter_;
        voice.active = true;
        voice.continuous = continuous;
        voice.random_target = random_bipolar();
    }
    void start_continuous() noexcept {
        if (voices_[continuous_voice].active &&
            voices_[continuous_voice].continuous_releasing) {
            voices_[continuous_voice].continuous_releasing = false;
            voices_[continuous_voice].stage = Envelope::attack;
        } else if (!voices_[continuous_voice].active)
            start_voice(voices_[continuous_voice], static_cast<std::uint8_t>(
                std::clamp(values_[9], 0.0F, 127.0F)), 1.0F, {}, true);
    }
    void note_on(const DeviceEvent &event) noexcept {
        const auto limit = static_cast<std::size_t>(
            std::clamp(effective_[10], 1.0F, 8.0F));
        auto *voice = static_cast<Voice *>(nullptr);
        for (std::size_t index = 0; index < limit; ++index)
            if (!voices_[index].active) { voice = &voices_[index]; break; }
        if (!voice) {
            voice = &voices_[0];
            for (std::size_t index = 1; index < limit; ++index)
                if (voices_[index].age < voice->age) voice = &voices_[index];
        }
        start_voice(*voice, event.pitch, event.value, event.note, false);
    }
    void note_off(const DeviceEvent &event) noexcept {
        for (std::size_t index = 0; index < pitched_voices; ++index) {
            auto &voice = voices_[index];
            if (voice.active && voice.owner == event.note) {
                voice.release_start = voice.envelope;
                voice.stage = Envelope::release;
            }
        }
    }
    void handle_event(const DeviceEvent &event) noexcept {
        if (event.type == DeviceEventType::note_on) note_on(event);
        else if (event.type == DeviceEventType::note_off) note_off(event);
        else if ((event.type == DeviceEventType::parameter ||
                  event.type == DeviceEventType::modulation) &&
                 event.runtime_parameter < parameter_count &&
                 std::isfinite(event.value)) {
            effective_[event.runtime_parameter] = event.value;
            if (event.type == DeviceEventType::parameter) {
                values_[event.runtime_parameter] = event.value;
                if (event.runtime_parameter == 36)
                    random_state_ = seed_value();
            }
            if (event.runtime_parameter == 8 &&
                event.type == DeviceEventType::parameter) {
                const auto enabled = event.value >= 0.5F;
                if (!enabled) {
                    auto &voice = voices_[continuous_voice];
                    if (voice.active) {
                        voice.release_start = voice.envelope;
                        voice.stage = Envelope::release;
                        voice.continuous_releasing = true;
                    }
                    continuous_latched_off_ = false;
                } else if (!continuous_was_enabled_ && !continuous_latched_off_)
                    start_continuous();
                continuous_was_enabled_ = enabled;
            }
        } else if (event.type == DeviceEventType::transport && event.value < 0.0F) {
            // Host PANIC uses the reset-class transport event. Continuous is
            // latched off until the authored switch is explicitly cycled.
            for (auto &voice : voices_) voice.active = false;
            continuous_latched_off_ = values_[8] >= 0.5F;
        }
    }
    float advance_envelope(Voice &voice) noexcept {
        if (voice.continuous) {
            if (voice.continuous_releasing) {
                voice.envelope -= voice.release_start /
                    (0.03F * static_cast<float>(sample_rate_));
                if (voice.envelope <= 0.0F) {
                    voice.envelope = 0.0F;
                    voice.active = false;
                }
                return voice.envelope;
            }
            voice.envelope += (1.0F - voice.envelope) * 0.001F;
            return voice.envelope;
        }
        const auto seconds = [&](std::size_t index) {
            return std::max(0.001F, clamped(index));
        };
        switch (voice.stage) {
        case Envelope::attack:
            voice.envelope += 1.0F / (seconds(11) * sample_rate_);
            if (voice.envelope >= 1.0F) {
                voice.envelope = 1.0F; voice.stage = Envelope::decay;
            }
            break;
        case Envelope::decay: {
            const auto sustain = std::clamp(clamped(13), 0.0F, 1.0F);
            voice.envelope -= (1.0F - sustain) /
                              (seconds(12) * sample_rate_);
            if (voice.envelope <= sustain) {
                voice.envelope = sustain; voice.stage = Envelope::sustain;
            }
            break;
        }
        case Envelope::sustain:
            voice.envelope += (std::clamp(clamped(13), 0.0F, 1.0F) -
                               voice.envelope) * 0.001F;
            break;
        case Envelope::release:
            voice.envelope -= voice.release_start /
                              (seconds(14) * sample_rate_);
            if (voice.envelope <= 0.0F) {
                voice.envelope = 0.0F; voice.active = false;
            }
            break;
        }
        const auto velocity_amount = std::clamp(clamped(15), 0.0F, 1.0F);
        return voice.envelope * std::lerp(1.0F, voice.velocity, velocity_amount);
    }
    float resonator(Resonator &state, float input, float frequency,
                    float damping) const noexcept {
        constexpr float pi = 3.14159265358979323846F;
        const auto normalized = std::clamp(
            frequency / static_cast<float>(sample_rate_), 0.0001F, 0.45F);
        const auto g = std::tan(pi * normalized);
        const auto k = std::clamp(damping, 0.08F, 1.8F);
        const auto a1 = 1.0F / (1.0F + g * (g + k));
        const auto a2 = g * a1;
        const auto a3 = g * a2;
        const auto v3 = input - state.integrator_two;
        const auto band = a1 * state.integrator_one + a2 * v3;
        const auto low = state.integrator_two +
                         a2 * state.integrator_one + a3 * v3;
        state.integrator_one = 2.0F * band - state.integrator_one;
        state.integrator_two = 2.0F * low - state.integrator_two;
        return band;
    }
    void render_voice(Voice &voice, float &left, float &right) noexcept {
        constexpr float tau = 6.2831853071795864769F;
        const auto envelope = advance_envelope(voice);
        if (!voice.active) return;
        const auto motion = std::clamp(clamped(5), 0.0F, 1.0F);
        const auto rate = std::clamp(clamped(34), 0.005F, 20.0F);
        voice.hold_phase += rate / static_cast<float>(sample_rate_);
        if (voice.hold_phase >= 1.0F) {
            voice.hold_phase -= 1.0F;
            voice.random_target = random_bipolar();
        }
        voice.smooth_random += (voice.random_target - voice.smooth_random) *
                               std::min(1.0F, rate * 4.0F / sample_rate_);
        voice.lfo_phase += rate / static_cast<float>(sample_rate_);
        voice.lfo_phase -= std::floor(voice.lfo_phase);
        voice.resonator_phase += (rate * (0.17F + motion * 0.23F)) /
                                 static_cast<float>(sample_rate_);
        voice.resonator_phase -= std::floor(voice.resonator_phase);
        const auto lfo = std::sin(tau * voice.lfo_phase);
        const auto random_motion = voice.smooth_random * clamped(35);
        const auto modulation = (lfo * 0.65F + random_motion * 0.35F) * motion;
        const auto played_note = voice.continuous ? clamped(9) :
                                                   static_cast<float>(voice.pitch);
        const auto base_note = played_note + clamped(0) +
                               modulation * 0.7F;
        const auto base = midi_frequency(base_note);
        const auto structure = std::clamp(clamped(1), 0.0F, 1.0F);
        const std::array<float, 3> frequency{
            base, base * std::clamp(clamped(18), .125F, 8.0F) *
                std::exp2(clamped(19) / 1200.0F),
            base * std::clamp(clamped(22), .0625F, 8.0F)};
        std::array<float, 3> raw{};
        for (std::size_t oscillator_index = 0; oscillator_index < 3;
             ++oscillator_index) {
            const auto increment = std::min(0.45F, frequency[oscillator_index] /
                                                    sample_rate_);
            voice.phase[oscillator_index] += increment;
            voice.phase[oscillator_index] -=
                std::floor(voice.phase[oscillator_index]);
        }
        raw[1] = oscillator(static_cast<float>(voice.phase[1]),
                            frequency[1] / sample_rate_, clamped(20));
        raw[2] = oscillator(static_cast<float>(voice.phase[2]),
                            frequency[2] / sample_rate_, clamped(23));
        const auto phase_mod = std::clamp(clamped(25) + clamped(2) * 0.5F,
                                          0.0F, 1.5F);
        const auto phase_a = static_cast<float>(voice.phase[0]) +
                             raw[1] * phase_mod * 0.15F +
                             voice.feedback * clamped(28) * 0.08F;
        raw[0] = oscillator(phase_a - std::floor(phase_a),
                            frequency[0] / sample_rate_, clamped(16));
        const auto interaction = std::clamp(clamped(2), 0.0F, 1.0F);
        auto source = raw[0] * clamped(17) + raw[1] * clamped(21) +
                      raw[2] * clamped(24);
        source += raw[0] * raw[1] * std::clamp(clamped(26) + interaction * .4F,
                                               0.0F, 1.4F);
        source += (raw[1] - raw[2]) * clamped(27) * 0.35F;
        const auto folded = fold(source * 0.45F,
                                 std::clamp(clamped(3) + clamped(7) * .35F,
                                            0.0F, 1.0F));
        const auto drive = std::exp2(std::clamp(clamped(29), 0.0F, 30.0F) /
                                     6.0205999F);
        source = std::tanh(folded * drive) / std::max(1.0F, std::sqrt(drive));
        voice.feedback = source;
        const auto tune = std::exp2(clamped(30) / 12.0F);
        const auto spread = std::clamp(clamped(31) + structure * .5F,
                                       0.0F, 1.5F);
        const std::array<float, 3> ratios{1.0F, 1.5F + spread * .414F,
                                         2.0F + spread * 1.17F};
        const auto damping = std::lerp(1.2F, 0.08F,
            std::clamp(clamped(32) * .75F + clamped(4) * .25F, 0.0F, 1.0F));
        float resonant_left{}, resonant_right{};
        const auto resonator_motion = std::sin(
            tau * voice.resonator_phase + played_note * 0.071F);
        for (std::size_t index = 0; index < 3; ++index) {
            const auto bank_motion = resonator_motion * motion *
                                     (0.018F + 0.025F * clamped(4));
            const auto resonant_frequency = std::clamp(
                base * tune * ratios[index] * std::exp2(bank_motion),
                20.0F, sample_rate_ * .22F);
            resonant_left += resonator(voice.resonators[index], source,
                                       resonant_frequency * (1.0F - .003F * spread),
                                       damping);
            resonant_right += resonator(voice.resonators[index + 3], source,
                                        resonant_frequency * (1.0F + .003F * spread),
                                        damping);
        }
        const auto mix = std::clamp(clamped(33), 0.0F, 1.0F);
        auto mono_left = std::lerp(source, resonant_left / 3.0F, mix);
        auto mono_right = std::lerp(source, resonant_right / 3.0F, mix);
        voice.spatial_phase += std::clamp(clamped(37), .005F, 5.0F) /
                               static_cast<float>(sample_rate_);
        voice.spatial_phase -= std::floor(voice.spatial_phase);
        const auto spatial = std::sin(tau * voice.spatial_phase +
                                      played_note * .37F);
        const auto width = std::clamp(clamped(38) * clamped(6), 0.0F, 1.0F);
        const auto pan = spatial * width;
        const auto mid = 0.5F * (mono_left + mono_right);
        const auto side = 0.5F * (mono_left - mono_right) * width;
        mono_left = (mid + side) * std::sqrt(1.0F - pan);
        mono_right = (mid - side) * std::sqrt(1.0F + pan);
        const auto gain = envelope * (0.18F + clamped(7) * .12F);
        left += mono_left * gain;
        right += mono_right * gain;
    }
    void reset_signal_state() noexcept {
        for (auto &voice : voices_) {
            voice.feedback = 0.0F;
            voice.resonators.fill({});
        }
    }

    DeviceInstanceState state_;
    std::array<float, parameter_count> values_{}, effective_{}, smoothed_{};
    std::array<Voice, voice_count> voices_{};
    std::uint32_t sample_rate_{48000}, random_state_{104};
    std::uint64_t age_counter_{};
    float output_current_{0.5F};
    bool continuous_latched_off_{}, continuous_was_enabled_{};
};

class NativeDrumSynthDevice final : public DeviceProcessor {
  public:
    static constexpr std::size_t slot_count = 16;
    static constexpr std::size_t parameters_per_slot = 14;
    static constexpr std::size_t parameter_count =
        slot_count * parameters_per_slot;
    static constexpr std::size_t voice_count = 32;

    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs != 0 || spec.audio_outputs != 2 ||
            spec.sample_rate < 8000 || !spec.maximum_block_size) {
            error = "drum synth requires note input and stereo output";
            return false;
        }
        sample_rate_ = spec.sample_rate;
        state_ = state;
        values_ = defaults();
        for (const auto &parameter : state.parameter_values) {
            const auto index = parameter_index(parameter.id.value);
            if (index >= parameter_count || !std::isfinite(parameter.value)) {
                error = "invalid drum parameter state";
                return false;
            }
            values_[index] = parameter.value;
        }
        effective_ = values_;
        reset();
        error.clear();
        return true;
    }
    void activate() noexcept override {}
    void deactivate() noexcept override {}
    void reset() noexcept override {
        voices_.fill({});
        age_counter_ = 0;
    }
    void process(DeviceProcessContext &context) noexcept override {
        std::fill(context.output_left.begin(), context.output_left.end(), 0.0F);
        std::fill(context.output_right.begin(), context.output_right.end(), 0.0F);
        effective_ = values_;
        std::size_t event_index{};
        for (std::size_t frame = 0; frame < context.output_left.size(); ++frame) {
            while (event_index < context.events.size() &&
                   context.events[event_index].frame_offset <= frame)
                handle_event(context.events[event_index++]);
            float left{}, right{};
            for (auto &voice : voices_)
                if (voice.active) render(voice, left, right);
            context.output_left[frame] = std::isfinite(left) ? left : 0.0F;
            context.output_right[frame] = std::isfinite(right) ? right : 0.0F;
        }
    }
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_;
        state.parameter_values.clear();
        state.parameter_values.reserve(parameter_count);
        for (std::size_t slot = 0; slot < slot_count; ++slot)
            for (std::size_t parameter = 0; parameter < parameters_per_slot;
                 ++parameter)
                state.parameter_values.push_back(
                    {{parameter_identity(slot, parameter)},
                     values_[slot * parameters_per_slot + parameter]});
        error.clear();
        return true;
    }

  private:
    enum Engine : std::uint8_t {
        kick, snare, hat, clap, tom, metal, noise, impulse
    };
    struct Filter { float one{}, two{}; };
    struct Voice {
        NoteIdentity owner{};
        std::array<float, parameters_per_slot> parameters{};
        std::array<double, 3> phase{};
        Filter filter{};
        std::uint64_t age{};
        std::uint32_t random{1}, frame{}, release_frame{};
        std::uint8_t slot{}, engine{};
        float choke_gain{1.0F};
        bool active{}, choking{}, gated_release{};
    };
    static constexpr std::array<std::string_view, parameters_per_slot> names{
        "engine", "note", "tune", "decay", "body", "tone", "transient",
        "texture", "pan", "level", "mute", "choke", "velocity", "gate"};
    static std::string parameter_identity(std::size_t slot,
                                          std::size_t parameter) {
        auto identity = std::string("slot-");
        if (slot + 1 < 10) identity += '0';
        identity += std::to_string(slot + 1);
        identity += '-';
        identity += names[parameter];
        return identity;
    }
    static std::size_t parameter_index(std::string_view identity) {
        for (std::size_t slot = 0; slot < slot_count; ++slot)
            for (std::size_t parameter = 0; parameter < parameters_per_slot;
                 ++parameter)
                if (identity == parameter_identity(slot, parameter))
                    return slot * parameters_per_slot + parameter;
        return parameter_count;
    }
    static constexpr std::array<float, parameter_count> defaults() {
        std::array<float, parameter_count> result{};
        constexpr std::array<float, slot_count> engines{
            kick, snare, hat, hat, clap, tom, tom, tom,
            metal, noise, impulse, metal, noise, tom, hat, clap};
        for (std::size_t slot = 0; slot < slot_count; ++slot) {
            const auto base = slot * parameters_per_slot;
            result[base] = engines[slot];
            result[base + 1] = 36.0F + static_cast<float>(slot);
            result[base + 2] = 0.0F;
            result[base + 3] = slot == 3 ? 0.8F : 0.35F;
            result[base + 4] = 0.6F;
            result[base + 5] = 0.5F;
            result[base + 6] = 0.45F;
            result[base + 7] = 0.35F;
            result[base + 8] = (static_cast<float>(slot % 4) - 1.5F) * 0.12F;
            result[base + 9] = 0.8F;
            result[base + 10] = 0.0F;
            result[base + 11] = (slot == 2 || slot == 3 || slot == 14) ? 1.0F : 0.0F;
            result[base + 12] = 1.0F;
            result[base + 13] = 0.0F;
        }
        return result;
    }
    float slot_value(std::size_t slot, std::size_t parameter) const noexcept {
        const auto value = effective_[slot * parameters_per_slot + parameter];
        return std::isfinite(value) ? value :
            defaults()[slot * parameters_per_slot + parameter];
    }
    static float midi_ratio(float semitones) noexcept {
        return std::exp2(semitones / 12.0F);
    }
    static float phase_sine(double phase) noexcept {
        return std::sin(static_cast<float>(phase) * 6.2831853071795864769F);
    }
    static float random_bipolar(Voice &voice) noexcept {
        auto state = voice.random;
        state ^= state << 13U; state ^= state >> 17U; state ^= state << 5U;
        voice.random = state ? state : 1U;
        return static_cast<float>(voice.random & 0x00ffffffU) /
                   static_cast<float>(0x00800000U) - 1.0F;
    }
    float filter(Voice &voice, float input, float frequency,
                 float resonance, bool highpass = false) const noexcept {
        constexpr float pi = 3.14159265358979323846F;
        const auto normalized = std::clamp(
            frequency / static_cast<float>(sample_rate_), 0.0001F, 0.45F);
        const auto g = std::tan(pi * normalized);
        const auto k = std::lerp(1.8F, 0.12F,
                                 std::clamp(resonance, 0.0F, 1.0F));
        const auto a1 = 1.0F / (1.0F + g * (g + k));
        const auto a2 = g * a1;
        const auto a3 = g * a2;
        const auto v3 = input - voice.filter.two;
        const auto band_value = a1 * voice.filter.one + a2 * v3;
        const auto low = voice.filter.two + a2 * voice.filter.one + a3 * v3;
        voice.filter.one = 2.0F * band_value - voice.filter.one;
        voice.filter.two = 2.0F * low - voice.filter.two;
        return highpass ? input - k * band_value - low : band_value;
    }
    void advance(double &phase, float frequency) const noexcept {
        phase += std::min(0.45, static_cast<double>(frequency) /
                                  static_cast<double>(sample_rate_));
        phase -= std::floor(phase);
    }
    void trigger(const DeviceEvent &event, std::size_t slot) noexcept {
        if (slot_value(slot, 10) >= 0.5F) return;
        const auto choke = static_cast<unsigned>(
            std::clamp(slot_value(slot, 11), 0.0F, 8.0F));
        if (choke)
            for (auto &active : voices_)
                if (active.active && active.slot != slot &&
                    static_cast<unsigned>(active.parameters[11]) == choke)
                    active.choking = true;
        Voice *voice{};
        for (auto &candidate : voices_)
            if (!candidate.active) { voice = &candidate; break; }
        if (!voice) {
            voice = &voices_.front();
            for (auto &candidate : voices_)
                if (candidate.age < voice->age) voice = &candidate;
        }
        *voice = {};
        voice->active = true;
        voice->owner = event.note;
        voice->slot = static_cast<std::uint8_t>(slot);
        voice->age = ++age_counter_;
        voice->engine = static_cast<std::uint8_t>(
            std::clamp(slot_value(slot, 0), 0.0F, 7.0F));
        voice->random = static_cast<std::uint32_t>(
            0x9e3779b9U ^ (slot * 0x85ebca6bU) ^ voice->age);
        for (std::size_t index = 0; index < parameters_per_slot; ++index)
            voice->parameters[index] = slot_value(slot, index);
        voice->parameters[12] = std::lerp(1.0F,
            std::clamp(event.value, 0.0F, 1.0F),
            std::clamp(voice->parameters[12], 0.0F, 1.0F));
    }
    void release(const DeviceEvent &event) noexcept {
        for (auto &voice : voices_)
            if (voice.active && voice.owner == event.note &&
                voice.parameters[13] >= 0.5F && !voice.gated_release) {
                voice.gated_release = true;
                voice.release_frame = voice.frame;
            }
    }
    void handle_event(const DeviceEvent &event) noexcept {
        if (event.type == DeviceEventType::performance_slot_on) {
            if (event.runtime_parameter < slot_count)
                trigger(event, event.runtime_parameter);
        } else if (event.type == DeviceEventType::performance_slot_off) {
            release(event);
        } else if (event.type == DeviceEventType::note_on) {
            for (std::size_t slot = 0; slot < slot_count; ++slot)
                if (static_cast<std::uint8_t>(std::clamp(
                        slot_value(slot, 1), 0.0F, 127.0F)) == event.pitch) {
                    trigger(event, slot);
                }
        } else if (event.type == DeviceEventType::note_off) {
            release(event);
        } else if ((event.type == DeviceEventType::parameter ||
                    event.type == DeviceEventType::modulation) &&
                   event.runtime_parameter < parameter_count &&
                   std::isfinite(event.value)) {
            effective_[event.runtime_parameter] = event.value;
            if (event.type == DeviceEventType::parameter)
                values_[event.runtime_parameter] = event.value;
        } else if (event.type == DeviceEventType::transport && event.value < 0.0F) {
            voices_.fill({});
        }
    }
    void render(Voice &voice, float &left, float &right) noexcept {
        const auto seconds = static_cast<float>(voice.frame) /
                             static_cast<float>(sample_rate_);
        const auto decay = std::clamp(voice.parameters[3], 0.01F, 8.0F);
        const auto natural_envelope = std::exp(-6.0F * seconds / decay);
        auto ownership_gain = 1.0F;
        if (voice.gated_release) ownership_gain *= std::max(0.0F,
            1.0F - static_cast<float>(voice.frame - voice.release_frame) /
                       (0.01F * static_cast<float>(sample_rate_)));
        if (voice.choking) {
            voice.choke_gain -= 1.0F /
                (0.005F * static_cast<float>(sample_rate_));
            ownership_gain *= std::max(0.0F, voice.choke_gain);
        }
        if (natural_envelope < 0.00005F || ownership_gain <= 0.0F) {
            voice.active = false;
            return;
        }
        const auto tune = midi_ratio(std::clamp(voice.parameters[2], -36.0F, 36.0F));
        const auto body = std::clamp(voice.parameters[4], 0.0F, 1.0F);
        const auto tone = std::clamp(voice.parameters[5], 0.0F, 1.0F);
        const auto transient = std::clamp(voice.parameters[6], 0.0F, 1.0F);
        const auto texture = std::clamp(voice.parameters[7], 0.0F, 1.0F);
        const auto random = random_bipolar(voice);
        float signal{};
        switch (voice.engine) {
        case kick: {
            const auto frequency = 45.0F * tune *
                (1.0F + transient * 5.0F * std::exp(-seconds * 45.0F));
            advance(voice.phase[0], frequency);
            const auto sine = phase_sine(voice.phase[0]);
            const auto triangle = 0.6366197723675814F * std::asin(sine);
            signal = std::lerp(sine, triangle, tone) *
                     (0.7F + body * 0.3F);
            signal += random * transient * std::exp(-seconds * 220.0F) * 0.4F;
            signal = std::tanh(signal * (1.0F + texture * 5.0F));
            break;
        }
        case snare: {
            advance(voice.phase[0], 175.0F * tune);
            advance(voice.phase[1], 286.0F * tune);
            const auto resonant = (phase_sine(voice.phase[0]) * 0.7F +
                                   phase_sine(voice.phase[1]) * 0.3F) *
                                  std::exp(-seconds * (12.0F - body * 7.0F));
            const auto noisy = filter(voice, random, 900.0F + tone * 7000.0F,
                                      texture * 0.8F);
            signal = resonant * body + noisy * (1.0F - body);
            signal += random * transient * std::exp(-seconds * 180.0F) * 0.3F;
            break;
        }
        case hat: {
            const auto base = (3600.0F + tone * 3500.0F) * tune;
            advance(voice.phase[0], base);
            advance(voice.phase[1], base * (1.37F + texture * .19F));
            advance(voice.phase[2], base * (1.91F + texture * .31F));
            const auto metallic = (phase_sine(voice.phase[0]) > 0 ? 1.0F : -1.0F) *
                (phase_sine(voice.phase[1]) > 0 ? 1.0F : -1.0F) *
                (phase_sine(voice.phase[2]) > 0 ? 1.0F : -1.0F);
            signal = filter(voice, metallic * body + random * (1.0F - body),
                            3500.0F + tone * 7000.0F, .2F, true);
            signal *= 1.0F + transient * std::exp(-seconds * 180.0F);
            break;
        }
        case clap: {
            const auto spacing = (0.008F + texture * 0.024F) /
                                 std::clamp(tune, 0.25F, 4.0F);
            const auto bursts = 2U + static_cast<unsigned>(transient * 4.0F);
            float burst{};
            for (unsigned index = 0; index < bursts; ++index) {
                const auto local = seconds - static_cast<float>(index) * spacing;
                if (local >= 0.0F) burst += std::exp(-local * 180.0F);
            }
            const auto tail = std::exp(-seconds * (10.0F - body * 7.0F));
            signal = filter(voice, random,
                            (700.0F + tone * 6500.0F) * tune, .35F) *
                     (burst * 0.45F + tail * 0.35F);
            break;
        }
        case tom: {
            const auto frequency = 130.0F * tune *
                (1.0F + transient * 1.8F * std::exp(-seconds * 25.0F));
            advance(voice.phase[0], frequency);
            const auto fundamental = phase_sine(voice.phase[0]);
            const auto harmonic = std::sin(
                static_cast<float>(voice.phase[0]) * 12.566370614359172F);
            signal = std::lerp(fundamental,
                               fundamental * .7F + harmonic * .3F, tone);
            signal += random * (1.0F - body) * std::exp(-seconds * 90.0F) * .25F;
            signal = std::tanh(signal * (1.0F + texture * 3.0F));
            break;
        }
        case metal: {
            const auto base = 320.0F * tune;
            advance(voice.phase[1], base * (1.31F + texture * 2.7F));
            const auto modulation = phase_sine(voice.phase[1]) *
                                    (1.0F + body * 8.0F);
            advance(voice.phase[0], base);
            const auto carrier = std::sin(6.2831853071795864769F *
                static_cast<float>(voice.phase[0]) + modulation);
            signal = std::lerp(carrier,
                               carrier * phase_sine(voice.phase[1]), tone);
            signal = std::tanh(signal * (1.0F + transient * 4.0F));
            break;
        }
        case noise:
            signal = filter(voice, random,
                            (100.0F + tone * 12000.0F) * tune,
                            body * .9F, texture > .5F);
            signal = std::tanh(signal * (1.0F + transient * 6.0F));
            break;
        case impulse: {
            const auto duration = 0.0002F + body * 0.008F;
            if (seconds >= duration) {
                voice.active = false;
                return;
            }
            const auto shape = std::pow(1.0F - seconds / duration,
                                        0.25F + transient * 3.0F);
            signal = texture < .5F ? shape
                                    : shape * (random >= 0 ? 1.0F : -1.0F);
            if (tone > 0.05F) {
                advance(voice.phase[0], (200.0F + tone * 8000.0F) * tune);
                signal *= phase_sine(voice.phase[0]);
            }
            break;
        }
        }
        signal *= natural_envelope * ownership_gain;
        const auto gain = std::clamp(voice.parameters[9], 0.0F, 1.0F) *
                          std::clamp(voice.parameters[12], 0.0F, 1.0F) * 0.35F;
        const auto pan = std::clamp(voice.parameters[8], -1.0F, 1.0F);
        left += signal * gain * std::sqrt(0.5F * (1.0F - pan));
        right += signal * gain * std::sqrt(0.5F * (1.0F + pan));
        ++voice.frame;
    }

    DeviceInstanceState state_;
    std::array<float, parameter_count> values_{}, effective_{};
    std::array<Voice, voice_count> voices_{};
    std::uint32_t sample_rate_{48000};
    std::uint64_t age_counter_{};
};

class NativeGranularSynthDevice final : public DeviceProcessor {
  public:
    static constexpr std::size_t global_parameters = 10;
    static constexpr std::size_t cloud_parameters = 20;
    static constexpr std::size_t legacy_parameter_count =
        global_parameters + 2 * cloud_parameters;
    static constexpr std::size_t decay_index = legacy_parameter_count;
    static constexpr std::size_t sustain_index = decay_index + 1;
    static constexpr std::size_t velocity_index = sustain_index + 1;
    static constexpr std::size_t extension_base = velocity_index + 1;
    static constexpr std::size_t cloud_extension_parameters = 7;
    static constexpr std::size_t scale_base =
        extension_base + 2 * cloud_extension_parameters;
    static constexpr std::size_t parameter_count = scale_base + 2;

    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_inputs != 0 || spec.audio_outputs != 2 ||
            !spec.maximum_block_size || state.assets.size() > 2) {
            error = "granular synth requires note input, stereo output, and at most two assets";
            return false;
        }
        sample_rate_ = spec.sample_rate;
        state_ = state;
        values_.fill(0.0F);
        // Defaults for descriptors appended in implementation 1.1. Older
        // NDS2 states legitimately do not contain these identities.
        values_[decay_index] = 0.15F;
        values_[sustain_index] = 0.8F;
        values_[velocity_index] = 1.0F;
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            values_[extension(cloud)] = cloud == 0 ? 104.0F : 105.0F;
            values_[extension(cloud) + 2] = 0.5F;
            values_[scale_base + cloud] = 0.0F;
        }
        for (const auto &parameter : state.parameter_values)
            if (const auto index = parameter_index(parameter.id.value);
                index < values_.size()) values_[index] = parameter.value;
        effective_values_ = values_;
        runtime_position_[0] = values_[base(0) + 5];
        runtime_position_[1] = values_[base(1) + 5];
        kernels_[0] = std::make_unique<granular::Kernel>(sample_rate_, seed(0));
        kernels_[1] = std::make_unique<granular::Kernel>(sample_rate_, seed(1));
        for (std::size_t cloud = 0; cloud < kernels_.size(); ++cloud)
            kernels_[cloud]->set_shared_admission(&shared_admission_,
                                                  static_cast<std::uint8_t>(cloud));
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            if (cloud < state.assets.size() && spec.prepared_assets) {
                if (const auto *asset = spec.prepared_assets->find(state.assets[cloud])) {
                    owners_[cloud] = asset->owner;
                    const auto *sample = asset->sample();
                    sources_[cloud] = {asset->asset, asset->version,
                        sample->interleaved.data(),
                        sample->interleaved.size() / sample->channels,
                        sample->channels, sample->sample_rate, 0,
                        sample->interleaved.size() / sample->channels};
                }
            }
            kernels_[cloud]->set_source(sources_[cloud]);
        }
        apply_configuration();
        filter_g_current_ = filter_g_target_;
        filter_k_current_ = filter_k_target_;
        error.clear();
        return true;
    }
    void activate() noexcept override { start_continuous_if_enabled(); }
    void process(DeviceProcessContext &context) noexcept override {
        std::fill(context.output_left.begin(), context.output_left.end(), 0.0F);
        std::fill(context.output_right.begin(), context.output_right.end(), 0.0F);
        transport_ = context.transport;
        apply_configuration();
        synchronize_density_phase(context.output_left.size());
        for (std::size_t cloud = 0; cloud < kernels_.size(); ++cloud)
            kernels_[cloud]->set_shared_requesting(
                effective_values_[base(cloud)] >= 0.5F &&
                kernels_[cloud]->diagnostics().active_voices != 0);
        std::size_t event_index{};
        for (std::size_t frame = 0; frame < context.output_left.size(); ++frame) {
            while (event_index < context.events.size() &&
                   context.events[event_index].frame_offset == frame) {
                handle_event(context.events[event_index++]);
            }
            update_envelopes();
            update_traversal();
            std::span<float> left{context.output_left.data() + frame, 1};
            std::span<float> right{context.output_right.data() + frame, 1};
            // Alternating the bounded callback-owned service order makes a
            // genuinely simultaneous final-slot contest fair without grain
            // stealing or cross-kernel pool scans.
            if (fairness_phase_) {
                kernels_[1]->process(left, right);
                kernels_[0]->process(left, right);
            } else {
                kernels_[0]->process(left, right);
                kernels_[1]->process(left, right);
            }
            fairness_phase_ = !fairness_phase_;
            const auto drive = effective_values_[7];
            const auto output = effective_values_[8];
            filter_g_current_ += (filter_g_target_ - filter_g_current_) * 0.002F;
            filter_k_current_ += (filter_k_target_ - filter_k_current_) * 0.002F;
            auto shape = [&](float input, float &ic1eq, float &ic2eq) {
                const auto a1 = 1.0F /
                    (1.0F + filter_g_current_ *
                     (filter_g_current_ + filter_k_current_));
                const auto a2 = filter_g_current_ * a1;
                const auto a3 = filter_g_current_ * a2;
                const auto v3 = input - ic2eq;
                const auto v1 = a1 * ic1eq + a2 * v3;
                const auto low = ic2eq + a2 * ic1eq + a3 * v3;
                ic1eq = 2.0F * v1 - ic1eq;
                ic2eq = 2.0F * low - ic2eq;
                const auto driven = std::tanh(low * (1.0F + drive * 7.0F));
                return std::isfinite(driven) ? driven * output : 0.0F;
            };
            context.output_left[frame] = shape(context.output_left[frame], filter_ic1eq_[0], filter_ic2eq_[0]);
            context.output_right[frame] = shape(context.output_right[frame], filter_ic1eq_[1], filter_ic2eq_[1]);
        }
    }
    void reset() noexcept override {
        for (auto &kernel : kernels_) if (kernel) kernel->reset();
        voices_ = {};
        continuous_active_ = false;
        panic_latched_ = true;
        filter_ic1eq_ = {}; filter_ic2eq_ = {};
        shared_admission_ = {};
        sync_valid_ = {}; sync_mode_ = {}; traversal_sync_mode_ = {};
        expected_absolute_frame_ = 0;
        last_musical_tick_ = 0; last_playing_ = false;
    }
    void deactivate() noexcept override { reset(); }
    bool capture_state(DeviceInstanceState &state, std::string &error) const override {
        state = state_;
        for (auto &parameter : state.parameter_values)
            if (const auto index = parameter_index(parameter.id.value);
                index < values_.size()) parameter.value = values_[index];
        error.clear();
        return true;
    }

  private:
    enum class EnvelopeStage : std::uint8_t { off, attack, decay, sustain, release };
    struct Voice {
        NoteIdentity note{};
        EnvelopeStage stage{};
        float level{}, velocity{}, release_step{};
        std::array<std::uint64_t, 2> generation{};
    };
    static std::uint64_t seed(std::size_t cloud) noexcept {
        return 0x4752414e554c4152ULL ^ (0x9e3779b97f4a7c15ULL * (cloud + 1));
    }
    static std::size_t base(std::size_t cloud) noexcept {
        return global_parameters + cloud * cloud_parameters;
    }
    static std::size_t extension(std::size_t cloud) noexcept {
        return extension_base + cloud * cloud_extension_parameters;
    }
    static std::size_t parameter_index(std::string_view id) noexcept {
        constexpr std::array<std::string_view, global_parameters> globals{
            "continuous", "polyphony", "grain-budget", "attack", "release",
            "cutoff", "resonance", "drive", "output", "cloud-balance"};
        constexpr std::array<std::string_view, cloud_parameters> locals{
            "enabled", "level", "root-note", "region-start", "region-end",
            "position", "freeze", "scan-speed", "spray", "duration", "density",
            "timing-variation", "duration-variation", "pitch", "pitch-variation",
            "reverse", "stereo-width", "window", "interpolation", "boundary"};
        const auto global = std::find(globals.begin(), globals.end(), id);
        if (global != globals.end()) return global - globals.begin();
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const std::string_view prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
            if (!id.starts_with(prefix)) continue;
            const auto local_id = id.substr(prefix.size());
            const auto local = std::find(locals.begin(), locals.end(), local_id);
            if (local != locals.end()) return base(cloud) + (local - locals.begin());
        }
        constexpr std::array<std::string_view, 3> envelope{
            "decay", "sustain", "velocity-response"};
        const auto envelope_id = std::find(envelope.begin(), envelope.end(), id);
        if (envelope_id != envelope.end())
            return decay_index + (envelope_id - envelope.begin());
        constexpr std::array<std::string_view, cloud_extension_parameters> extensions{
            "seed", "gain-variation", "pan-variation", "pitch-mode",
            "schedule", "density-sync", "traversal-sync"};
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const std::string_view prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
            if (!id.starts_with(prefix)) continue;
            const auto local = std::find(extensions.begin(), extensions.end(),
                                         id.substr(prefix.size()));
            if (local != extensions.end())
                return extension(cloud) + (local - extensions.begin());
        }
        for (std::size_t cloud = 0; cloud < 2; ++cloud)
            if (id == (cloud == 0 ? "cloud-a-scale" : "cloud-b-scale"))
                return scale_base + cloud;
        return parameter_count;
    }
    static float synchronized_density(std::uint32_t mode, double tempo) noexcept {
        if (!mode || !std::isfinite(tempo) || tempo <= 0.0) return 0.0F;
        constexpr std::array<float, 7> grains_per_beat{0, 1, 2, 4.0F / 3.0F,
                                                       3, 4, 6};
        return static_cast<float>(tempo / 60.0) * grains_per_beat[mode];
    }
    static float synchronized_scan(std::uint32_t mode, double tempo) noexcept {
        if (!mode || !std::isfinite(tempo) || tempo <= 0.0) return 0.0F;
        constexpr std::array<float, 7> beats_per_region{0, 4, 8, 16, 2, 1, 0.5F};
        return static_cast<float>(tempo / 60.0) / beats_per_region[mode];
    }
    void synchronize_density_phase(std::size_t frames) noexcept {
        const auto transport_discontinuity = !last_playing_ ||
            transport_.absolute_frame != expected_absolute_frame_ ||
            transport_.musical_tick < last_musical_tick_;
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const auto mode = static_cast<std::uint32_t>(std::clamp(
                effective_values_[extension(cloud) + 5], 0.0F, 6.0F));
            const auto discontinuity = !sync_valid_[cloud] || transport_discontinuity ||
                mode != sync_mode_[cloud] ||
                transport_.musical_tick < last_musical_tick_;
            if (mode && transport_.playing && discontinuity &&
                std::isfinite(transport_.tempo) && transport_.tempo > 0.0) {
                constexpr std::array<std::uint64_t, 7> interval_ticks{
                    0, ticks_per_quarter, ticks_per_quarter / 2,
                    ticks_per_quarter * 3 / 4, ticks_per_quarter / 3,
                    ticks_per_quarter / 4, ticks_per_quarter / 6};
                const auto interval = interval_ticks[mode];
                const auto remainder = transport_.musical_tick % interval;
                const auto ticks_until = remainder ? interval - remainder : 0;
                const auto delay = static_cast<double>(ticks_until) *
                    sample_rate_ * 60.0 /
                    (transport_.tempo * static_cast<double>(ticks_per_quarter));
                kernels_[cloud]->set_spawn_delay(delay);
            }
            sync_valid_[cloud] = mode != 0 && transport_.playing;
            sync_mode_[cloud] = mode;

            const auto traversal_mode = static_cast<std::uint32_t>(std::clamp(
                effective_values_[extension(cloud) + 6], 0.0F, 6.0F));
            if (traversal_mode && transport_.playing &&
                (transport_discontinuity ||
                 traversal_mode != traversal_sync_mode_[cloud])) {
                constexpr std::array<std::uint64_t, 7> region_ticks{
                    0, ticks_per_quarter * 4, ticks_per_quarter * 8,
                    ticks_per_quarter * 16, ticks_per_quarter * 2,
                    ticks_per_quarter, ticks_per_quarter / 2};
                const auto period = region_ticks[traversal_mode];
                runtime_position_[cloud] = static_cast<float>(
                    static_cast<double>(transport_.musical_tick % period) /
                    static_cast<double>(period));
            }
            traversal_sync_mode_[cloud] = traversal_mode;
        }
        expected_absolute_frame_ = transport_.absolute_frame + frames;
        last_musical_tick_ = transport_.musical_tick;
        last_playing_ = transport_.playing;
    }
    void apply_configuration() noexcept {
        const auto total = static_cast<std::uint16_t>(std::clamp(effective_values_[2], 1.0F, 256.0F));
        shared_admission_.limit = total;
        const bool a = effective_values_[base(0)] >= 0.5F;
        const bool b = effective_values_[base(1)] >= 0.5F;
        // Both clouds may borrow idle capacity. A is processed first and wins
        // the final simultaneous slot deterministically.
        kernels_[0]->set_grain_limit(a ? total : 0);
        kernels_[1]->set_grain_limit(b ? total : 0);
        kernels_[0]->set_shared_requesting(a && kernels_[0]->diagnostics().active_voices);
        kernels_[1]->set_shared_requesting(b && kernels_[1]->diagnostics().active_voices);
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const auto offset = base(cloud);
            auto source = sources_[cloud];
            if (source.valid()) {
                const auto frames = source.frames;
                source.region_begin = std::min<std::size_t>(frames - 1,
                    static_cast<std::size_t>(effective_values_[offset + 3] * (frames - 1)));
                source.region_end = std::max(source.region_begin + 1,
                    std::min(frames, static_cast<std::size_t>(
                        effective_values_[offset + 4] * frames)));
            }
            kernels_[cloud]->set_source(source);
            granular::Parameters p;
            p.position = runtime_position_[cloud];
            p.position_spray = effective_values_[offset + 8];
            p.duration_ms = effective_values_[offset + 9];
            const auto ext = extension(cloud);
            const auto density_sync = static_cast<std::uint32_t>(
                std::clamp(effective_values_[ext + 5], 0.0F, 6.0F));
            p.density = density_sync
                ? (transport_.playing ? synchronized_density(density_sync, transport_.tempo) : 0.0F)
                : effective_values_[offset + 10];
            p.density_variation = effective_values_[ext + 4] >= 0.5F
                ? effective_values_[offset + 11] : 0.0F;
            p.duration_variation = effective_values_[offset + 12];
            p.pitch_semitones = effective_values_[offset + 13];
            p.pitch_variation = effective_values_[offset + 14];
            p.pitch_variation_mode = static_cast<granular::PitchVariationMode>(
                std::clamp<int>(effective_values_[ext + 3], 0, 3));
            p.pitch_scale = static_cast<granular::PitchScale>(
                std::clamp<int>(effective_values_[scale_base + cloud], 0, 2));
            p.reverse_probability = effective_values_[offset + 15];
            p.source_width = effective_values_[offset + 16];
            p.stereo_spread = effective_values_[ext + 2];
            p.amplitude_variation = effective_values_[ext + 1];
            const auto balance = std::clamp(effective_values_[9], -1.0F, 1.0F);
            const auto balance_gain = cloud == 0 ? (1.0F - balance) * 0.5F
                                                 : (1.0F + balance) * 0.5F;
            p.amplitude = effective_values_[offset + 1] * balance_gain * 0.5F;
            p.window = static_cast<granular::Window>(std::clamp<int>(effective_values_[offset + 17], 0, 3));
            p.interpolation = static_cast<granular::Interpolation>(std::clamp<int>(effective_values_[offset + 18], 0, 1));
            p.boundary = static_cast<granular::Boundary>(std::clamp<int>(effective_values_[offset + 19], 0, 2));
            kernels_[cloud]->set_parameters(p);
            kernels_[cloud]->set_seed(static_cast<std::uint64_t>(
                std::clamp(effective_values_[ext], 1.0F, 65535.0F)));
        }
        const auto cutoff = std::clamp(effective_values_[5], 20.0F, 20000.0F);
        filter_g_target_ = std::tan(3.14159265358979323846F *
            std::min(cutoff, sample_rate_ * 0.45F) / sample_rate_);
        filter_k_target_ = 2.0F - 1.9F *
            std::clamp(effective_values_[6], 0.0F, 0.95F);
    }
    void start_continuous_if_enabled() noexcept {
        if (effective_values_[0] < 0.5F || panic_latched_ || continuous_active_) return;
        continuous_active_ = true;
        for (auto &kernel : kernels_) (void)kernel->note_on(15, 0.0F);
        for (auto &kernel : kernels_) kernel->set_voice_gain(15, 1.0F);
        for (std::size_t cloud = 0; cloud < kernels_.size(); ++cloud)
            kernels_[cloud]->set_shared_requesting(
                effective_values_[base(cloud)] >= 0.5F);
    }
    void handle_event(const DeviceEvent &event) noexcept {
        if (event.type == DeviceEventType::parameter ||
            event.type == DeviceEventType::modulation) {
            if (event.runtime_parameter < values_.size() && std::isfinite(event.value)) {
                const auto old_continuous = effective_values_[0];
                effective_values_[event.runtime_parameter] = event.value;
                if (event.type == DeviceEventType::parameter)
                    values_[event.runtime_parameter] = event.value;
                for (std::size_t cloud = 0; cloud < 2; ++cloud)
                    if (event.runtime_parameter == base(cloud) + 5)
                        runtime_position_[cloud] = std::clamp(event.value, 0.0F, 1.0F);
                apply_configuration();
                if (event.runtime_parameter == 0) {
                    if (event.value < 0.5F) {
                        for (auto &kernel : kernels_) kernel->note_off(15);
                        continuous_active_ = false; panic_latched_ = false;
                    } else if (old_continuous < 0.5F) start_continuous_if_enabled();
                }
            }
            return;
        }
        if (event.type == DeviceEventType::note_on) {
            const auto limit = static_cast<std::size_t>(std::clamp(effective_values_[1], 1.0F, 15.0F));
            auto slot = std::find_if(voices_.begin(), voices_.begin() + limit,
                                     [](const Voice &v) { return v.stage == EnvelopeStage::off; });
            if (slot == voices_.begin() + limit) slot = voices_.begin();
            const auto index = static_cast<std::size_t>(slot - voices_.begin());
            for (auto &kernel : kernels_) kernel->note_off(index);
            *slot = {event.note, EnvelopeStage::attack, 0.0F,
                     1.0F - std::clamp(effective_values_[velocity_index], 0.0F, 1.0F) *
                         (1.0F - std::clamp(event.value, 0.0F, 1.0F)), {}};
            for (std::size_t cloud = 0; cloud < 2; ++cloud) {
                const auto root = effective_values_[base(cloud) + 2];
                (void)kernels_[cloud]->note_on(index,
                    static_cast<float>(event.pitch) - root);
                slot->generation[cloud] = kernels_[cloud]->voice_generation(index);
                kernels_[cloud]->set_shared_requesting(
                    effective_values_[base(cloud)] >= 0.5F);
            }
        } else if (event.type == DeviceEventType::note_off) {
            for (auto &voice : voices_)
                if (voice.stage != EnvelopeStage::off && voice.note == event.note)
                    if (voice.stage != EnvelopeStage::release) {
                        voice.stage = EnvelopeStage::release;
                        voice.release_step = voice.level /
                            std::max(1.0F, effective_values_[4] * sample_rate_);
                    }
        }
    }
    void update_envelopes() noexcept {
        const auto attack_frames = std::max(1.0F, effective_values_[3] * sample_rate_);
        const auto decay_frames = std::max(1.0F, effective_values_[decay_index] * sample_rate_);
        const auto sustain = std::clamp(effective_values_[sustain_index], 0.0F, 1.0F);
        for (std::size_t index = 0; index < voices_.size(); ++index) {
            auto &voice = voices_[index];
            if (voice.stage == EnvelopeStage::attack) {
                voice.level = std::min(voice.velocity, voice.level + voice.velocity / attack_frames);
                if (voice.level >= voice.velocity) voice.stage = EnvelopeStage::decay;
            } else if (voice.stage == EnvelopeStage::decay) {
                const auto target = voice.velocity * sustain;
                voice.level = std::max(target, voice.level -
                    voice.velocity * (1.0F - sustain) / decay_frames);
                if (voice.level <= target) voice.stage = EnvelopeStage::sustain;
            } else if (voice.stage == EnvelopeStage::sustain) {
                const auto target = voice.velocity * sustain;
                voice.level += (target - voice.level) *
                    std::min(1.0F, 200.0F / sample_rate_);
            } else if (voice.stage == EnvelopeStage::release) {
                voice.level = std::max(0.0F, voice.level - voice.release_step);
                if (voice.level == 0.0F) {
                    voice.stage = EnvelopeStage::off;
                    for (auto &kernel : kernels_) kernel->note_off(index);
                }
            }
            for (auto &kernel : kernels_) kernel->set_voice_gain(index, voice.level);
        }
    }
    void update_traversal() noexcept {
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const auto offset = base(cloud);
            if (effective_values_[offset + 6] < 0.5F) {
                const auto sync = static_cast<std::uint32_t>(std::clamp(
                    effective_values_[extension(cloud) + 6], 0.0F, 6.0F));
                const auto speed = sync
                    ? (transport_.playing ? synchronized_scan(sync, transport_.tempo) : 0.0F)
                    : effective_values_[offset + 7];
                auto next = runtime_position_[cloud] + speed / sample_rate_;
                const auto boundary = static_cast<int>(effective_values_[offset + 19]);
                if (boundary == static_cast<int>(granular::Boundary::wrap)) {
                    next -= std::floor(next);
                    if (next < 0.0F) next += 1.0F;
                } else next = std::clamp(next, 0.0F, 1.0F);
                runtime_position_[cloud] = next;
                auto p = kernels_[cloud]->parameters(); p.position = next;
                kernels_[cloud]->set_parameters(p);
            }
        }
    }

    DeviceInstanceState state_;
    std::array<float, parameter_count> values_{};
    std::array<float, parameter_count> effective_values_{};
    std::array<std::unique_ptr<granular::Kernel>, 2> kernels_;
    std::array<std::shared_ptr<const Sample>, 2> owners_;
    std::array<granular::SourceView, 2> sources_;
    std::array<Voice, 15> voices_{};
    std::array<float, 2> filter_ic1eq_{}, filter_ic2eq_{};
    std::array<float, 2> runtime_position_{};
    granular::SharedAdmission shared_admission_{};
    DeviceTransportView transport_{};
    float filter_g_target_{0.001F}, filter_g_current_{0.001F};
    float filter_k_target_{1.8F}, filter_k_current_{1.8F};
    std::uint32_t sample_rate_{48000};
    bool continuous_active_{}, panic_latched_{}, fairness_phase_{};
    std::array<bool, 2> sync_valid_{};
    std::array<std::uint32_t, 2> sync_mode_{};
    std::array<std::uint32_t, 2> traversal_sync_mode_{};
    std::uint64_t expected_absolute_frame_{}, last_musical_tick_{};
    bool last_playing_{};
};

class NativeGranularEffectDevice final : public DeviceProcessor {
  public:
    static constexpr std::size_t global_parameters = 10;
    static constexpr std::size_t cloud_parameters = 22;
    static constexpr std::size_t parameter_count =
        global_parameters + cloud_parameters * 2;

    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (!spec.audio_inputs || spec.audio_outputs != 2 ||
            !spec.maximum_block_size || !spec.sample_rate) {
            error = "granular effect requires prepared stereo processing";
            return false;
        }
        sample_rate_ = spec.sample_rate;
        state_ = state;
        values_.fill(0.0F);
        constexpr std::array<float, global_parameters> defaults{
            0.5F, 0.0F, 4.0F, 64.0F, 0.0F,
            0.0F, 18000.0F, 0.1F, 0.0F, 0.8F};
        std::copy(defaults.begin(), defaults.end(), values_.begin());
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            auto *v = values_.data() + cloud_base(cloud);
            constexpr std::array<float, cloud_parameters> cloud_defaults{
                1.0F, 1.0F, 0.2F, 0.0F, 0.08F, 100.0F, 0.0F, 12.0F,
                0.0F, 0.0F, 0.0F, 0.0F, 0.5F, 0.35F, 0.0F, 0.0F,
                1.0F, 104.0F, 0.0F, 0.0F, 0.0F, 0.0F};
            std::copy(cloud_defaults.begin(), cloud_defaults.end(), v);
            v[17] += static_cast<float>(cloud);
        }
        for (const auto &parameter : state.parameter_values) {
            const auto index = parameter_index(parameter.id.value);
            if (index < parameter_count) values_[index] = parameter.value;
        }
        if (state.parameter_values.empty())
            for (std::size_t index = 0;
                 index < std::min(state.parameters.size(), values_.size()); ++index)
                values_[index] = state.parameters[index];
        if (std::any_of(values_.begin(), values_.end(),
                        [](float value) { return !std::isfinite(value); }) ||
            !history_.prepare(sample_rate_, 8.0F)) {
            error = "invalid granular effect state or history allocation";
            return false;
        }
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            kernels_[cloud] = std::make_unique<granular::Kernel>(sample_rate_);
            kernels_[cloud]->set_shared_admission(&admission_,
                                                   static_cast<std::uint8_t>(cloud));
            runtime_position_[cloud] = values_[cloud_base(cloud) + 2];
        }
        reset();
        freeze_armed_ = values_[1] >= 0.5F;
        wet_current_ = std::clamp(values_[0], 0.0F, 1.0F);
        filter_g_current_ = filter_g_target_;
        filter_k_current_ = filter_k_target_;
        error.clear();
        return true;
    }

    void activate() noexcept override {
        for (auto &kernel : kernels_) (void)kernel->note_on(0);
    }

    void process(DeviceProcessContext &context) noexcept override {
        if (context.output_left.empty() || context.output_right.empty()) {
            apply_events(context.events);
            bypass_suspended_ = true;
            return;
        }
        if (bypass_suspended_) {
            clear_runtime();
            bypass_suspended_ = false;
        }
        transport_ = context.transport;
        // Transport discontinuities are block-boundary facts.  Evaluating this
        // in process_frame() would repeatedly restart the scheduler throughout
        // the first block after start/seek.
        for (std::size_t cloud = 0; cloud < 2; ++cloud)
            synchronize_phase(cloud);
        std::size_t cursor{};
        const auto render = [&](std::size_t end) {
            apply_configuration();
            for (; cursor < end; ++cursor) process_frame(context, cursor);
        };
        for (const auto &event : context.events) {
            render(std::min<std::size_t>(event.frame_offset,
                                         context.output_left.size()));
            apply_event(event);
        }
        render(context.output_left.size());
        expected_absolute_frame_ = context.transport.absolute_frame +
                                   context.output_left.size();
        last_tick_ = context.transport.musical_tick;
        last_playing_ = context.transport.playing;
    }

    void reset() noexcept override {
        clear_runtime();
        bypass_suspended_ = false;
    }
    void deactivate() noexcept override { reset(); }
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_;
        error.clear();
        return true;
    }

  private:
    static constexpr std::size_t cloud_base(std::size_t cloud) noexcept {
        return global_parameters + cloud * cloud_parameters;
    }
    static std::size_t parameter_index(std::string_view id) noexcept {
        constexpr std::array<std::string_view, global_parameters> globals{
            "wet", "freeze", "history-length", "grain-budget",
            "cloud-balance", "feedback", "cutoff", "resonance", "drive",
            "output"};
        const auto global = std::find(globals.begin(), globals.end(), id);
        if (global != globals.end()) return global - globals.begin();
        constexpr std::array<std::string_view, cloud_parameters> locals{
            "enabled", "level", "position", "scan-speed", "spray",
            "duration", "duration-variation", "density", "timing-variation",
            "pitch", "pitch-variation", "reverse", "stereo-width",
            "pan-variation", "gain-variation", "window", "interpolation",
            "seed", "schedule", "density-sync", "pitch-mode", "scale"};
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const auto prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
            if (!id.starts_with(prefix)) continue;
            const auto local_id = id.substr(8);
            const auto local = std::find(locals.begin(), locals.end(), local_id);
            if (local != locals.end())
                return cloud_base(cloud) + (local - locals.begin());
        }
        return parameter_count;
    }
    static float sync_density(std::uint32_t mode, double tempo) noexcept {
        if (!mode || !std::isfinite(tempo) || tempo <= 0.0) return 0.0F;
        constexpr std::array<float, 7> per_beat{0, 1, 2, 4.0F / 3.0F, 3, 4, 6};
        return static_cast<float>(tempo / 60.0) * per_beat[mode];
    }
    void apply_events(std::span<const DeviceEvent> events) noexcept {
        for (const auto &event : events) apply_event(event);
    }
    void apply_event(const DeviceEvent &event) noexcept {
        if ((event.type == DeviceEventType::parameter ||
             event.type == DeviceEventType::modulation) &&
            event.runtime_parameter < values_.size() &&
            std::isfinite(event.value)) {
            values_[event.runtime_parameter] = event.value;
            if (event.type == DeviceEventType::parameter) {
                const auto update = std::find_if(
                    state_.parameter_values.begin(), state_.parameter_values.end(),
                    [&](const auto &value) {
                        return parameter_index(value.id.value) ==
                               event.runtime_parameter;
                    });
                if (update != state_.parameter_values.end())
                    update->value = event.value;
            }
            if (event.runtime_parameter == 1) {
                freeze_armed_ = event.value >= 0.5F;
                freeze_active_ = freeze_armed_ && history_.valid_frames() > 4;
            }
            for (std::size_t cloud = 0; cloud < 2; ++cloud)
                if (event.runtime_parameter == cloud_base(cloud) + 2)
                    runtime_position_[cloud] = std::clamp(event.value, 0.0F, 1.0F);
        }
    }
    void apply_configuration() noexcept {
        admission_.limit = static_cast<std::uint16_t>(
            std::clamp(values_[3], 1.0F, 256.0F));
        for (std::size_t cloud = 0; cloud < 2; ++cloud) {
            const auto base = cloud_base(cloud);
            const bool enabled = values_[base] >= 0.5F;
            kernels_[cloud]->set_grain_limit(enabled ? admission_.limit : 0);
            kernels_[cloud]->set_shared_requesting(enabled);
            granular::Parameters p;
            p.position = 1.0F - std::clamp(runtime_position_[cloud], 0.0F, 1.0F);
            p.position_spray = values_[base + 4];
            p.duration_ms = values_[base + 5];
            p.duration_variation = values_[base + 6];
            const auto sync = static_cast<std::uint32_t>(
                std::clamp(values_[base + 19], 0.0F, 6.0F));
            p.density = sync
                ? (transport_.playing ? sync_density(sync, transport_.tempo) : 0.0F)
                : values_[base + 7];
            p.density_variation = values_[base + 18] >= 0.5F
                ? values_[base + 8] : 0.0F;
            p.pitch_semitones = values_[base + 9];
            p.pitch_variation = values_[base + 10];
            p.pitch_variation_mode = static_cast<granular::PitchVariationMode>(
                std::clamp<int>(values_[base + 20], 0, 3));
            p.pitch_scale = static_cast<granular::PitchScale>(
                std::clamp<int>(values_[base + 21], 0, 2));
            p.reverse_probability = values_[base + 11];
            const auto balance = std::clamp(values_[4], -1.0F, 1.0F);
            const auto cloud_gain = cloud == 0 ? 1.0F - std::max(0.0F, balance)
                                               : 1.0F + std::min(0.0F, balance);
            p.amplitude = std::clamp(values_[base + 1] * cloud_gain * 0.12F,
                                     0.0F, 1.0F);
            p.source_width = values_[base + 12];
            p.stereo_spread = values_[base + 13];
            p.amplitude_variation = values_[base + 14];
            p.window = static_cast<granular::Window>(
                std::clamp<int>(values_[base + 15], 0, 3));
            p.interpolation = static_cast<granular::Interpolation>(
                std::clamp<int>(values_[base + 16], 0, 1));
            p.boundary = granular::Boundary::stop;
            kernels_[cloud]->set_parameters(p);
            kernels_[cloud]->set_seed(static_cast<std::uint64_t>(
                std::clamp(values_[base + 17], 1.0F, 65535.0F)));
        }
        const auto cutoff = std::clamp(values_[6], 20.0F, 20000.0F);
        filter_g_target_ = std::tan(3.14159265358979323846F *
            std::min(cutoff, sample_rate_ * 0.45F) / sample_rate_);
        filter_k_target_ = 2.0F - 1.9F * std::clamp(values_[7], 0.0F, 0.95F);
    }
    void synchronize_phase(std::size_t cloud) noexcept {
        const auto base = cloud_base(cloud);
        const auto mode = static_cast<std::uint32_t>(
            std::clamp(values_[base + 19], 0.0F, 6.0F));
        const auto discontinuity = !last_playing_ ||
            transport_.absolute_frame != expected_absolute_frame_ ||
            transport_.musical_tick < last_tick_ || mode != sync_mode_[cloud];
        if (mode && transport_.playing && discontinuity &&
            std::isfinite(transport_.tempo) && transport_.tempo > 0.0) {
            constexpr std::array<std::uint64_t, 7> intervals{
                0, ticks_per_quarter, ticks_per_quarter / 2,
                ticks_per_quarter * 3 / 4, ticks_per_quarter / 3,
                ticks_per_quarter / 4, ticks_per_quarter / 6};
            const auto interval = intervals[mode];
            const auto remainder = transport_.musical_tick % interval;
            const auto delay_ticks = remainder ? interval - remainder : 0;
            kernels_[cloud]->set_spawn_delay(
                static_cast<double>(delay_ticks) * sample_rate_ * 60.0 /
                (transport_.tempo * ticks_per_quarter));
        }
        sync_mode_[cloud] = mode;
    }
    void process_frame(DeviceProcessContext &context, std::size_t frame) noexcept {
        const auto dry_left = frame < context.input_left.size()
            ? context.input_left[frame] : 0.0F;
        const auto dry_right = frame < context.input_right.size()
            ? context.input_right[frame] : dry_left;
        if (freeze_armed_ && !freeze_active_ && history_.valid_frames() > 4)
            freeze_active_ = true;
        const bool frozen = freeze_active_;
        if (!frozen) {
            const auto feedback = std::clamp(feedback_current_, -1.0F, 1.0F);
            history_.write(dry_left + feedback * feedback_left_,
                           dry_right + feedback * feedback_right_);
        }
        const auto source = history_.source(
            std::clamp(values_[2], 0.25F, 8.0F));
        std::array<float, 1> wet_left{}, wet_right{};
        const auto process_cloud = [&](std::size_t cloud) {
            auto parameters = kernels_[cloud]->parameters();
            parameters.position =
                1.0F - std::clamp(runtime_position_[cloud], 0.0F, 1.0F);
            kernels_[cloud]->set_parameters(parameters);
            kernels_[cloud]->set_source(source);
            kernels_[cloud]->process(wet_left, wet_right);
            if (!frozen) {
                const auto speed = std::clamp(values_[cloud_base(cloud) + 3],
                                              -4.0F, 4.0F);
                runtime_position_[cloud] = std::clamp(
                    runtime_position_[cloud] + speed / sample_rate_, 0.0F, 1.0F);
            }
        };
        if (fairness_phase_) {
            process_cloud(1); process_cloud(0);
        } else {
            process_cloud(0); process_cloud(1);
        }
        fairness_phase_ = !fairness_phase_;
        filter_g_current_ += (filter_g_target_ - filter_g_current_) * 0.002F;
        filter_k_current_ += (filter_k_target_ - filter_k_current_) * 0.002F;
        const auto filter = [&](float input, float &ic1eq, float &ic2eq) {
            const auto a1 = 1.0F / (1.0F + filter_g_current_ *
                                      (filter_g_current_ + filter_k_current_));
            const auto a2 = filter_g_current_ * a1;
            const auto a3 = filter_g_current_ * a2;
            const auto v3 = input - ic2eq;
            const auto v1 = a1 * ic1eq + a2 * v3;
            const auto low = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0F * v1 - ic1eq;
            ic2eq = 2.0F * low - ic2eq;
            const auto driven = std::tanh(low * (1.0F +
                std::clamp(values_[8], 0.0F, 1.0F) * 7.0F));
            return std::isfinite(driven) ? driven : 0.0F;
        };
        const auto shaped_left = filter(wet_left[0], filter_ic1eq_[0], filter_ic2eq_[0]);
        const auto shaped_right = filter(wet_right[0], filter_ic1eq_[1], filter_ic2eq_[1]);
        feedback_current_ += (std::clamp(values_[5], 0.0F, 0.85F) -
                              feedback_current_) * 0.002F;
        // Explicit bounded saturation prevents a dense recursive texture from
        // becoming an uncontrolled feedback oscillator.
        feedback_left_ = std::tanh(shaped_left);
        feedback_right_ = std::tanh(shaped_right);
        wet_current_ += (std::clamp(values_[0], 0.0F, 1.0F) - wet_current_) * 0.002F;
        const auto output = std::clamp(values_[9], 0.0F, 2.0F);
        context.output_left[frame] = dry_left * (1.0F - wet_current_) +
                                     shaped_left * output * wet_current_;
        context.output_right[frame] = dry_right * (1.0F - wet_current_) +
                                      shaped_right * output * wet_current_;
    }
    void clear_runtime() noexcept {
        history_.clear();
        admission_ = {};
        filter_ic1eq_ = {};
        filter_ic2eq_ = {};
        feedback_left_ = feedback_right_ = feedback_current_ = 0.0F;
        freeze_armed_ = values_[1] >= 0.5F;
        freeze_active_ = false;
        expected_absolute_frame_ = last_tick_ = 0;
        last_playing_ = false;
        sync_mode_ = {};
        for (std::size_t cloud = 0; cloud < kernels_.size(); ++cloud) {
            auto &kernel = kernels_[cloud];
            if (!kernel) continue;
            kernel->reset();
            kernel->set_shared_admission(&admission_, static_cast<std::uint8_t>(cloud));
            (void)kernel->note_on(0);
        }
    }

    DeviceInstanceState state_;
    std::array<float, parameter_count> values_{};
    std::array<std::unique_ptr<granular::Kernel>, 2> kernels_;
    granular::StereoHistory history_;
    granular::SharedAdmission admission_{};
    DeviceTransportView transport_{};
    std::array<float, 2> runtime_position_{};
    std::array<float, 2> filter_ic1eq_{}, filter_ic2eq_{};
    std::array<std::uint32_t, 2> sync_mode_{};
    float filter_g_target_{0.001F}, filter_g_current_{0.001F};
    float filter_k_target_{1.8F}, filter_k_current_{1.8F};
    float wet_current_{0.5F}, feedback_current_{};
    float feedback_left_{}, feedback_right_{};
    std::uint32_t sample_rate_{48000};
    std::uint64_t expected_absolute_frame_{}, last_tick_{};
    bool last_playing_{}, bypass_suspended_{}, freeze_armed_{}, freeze_active_{};
    bool fairness_phase_{};
};

std::unique_ptr<DeviceProcessor> proof_instrument_factory() {
    return std::make_unique<ProofInstrument>();
}
std::unique_ptr<DeviceProcessor> proof_effect_factory() {
    return std::make_unique<ProofEffect>();
}
bool proof_state_migration(DeviceInstanceState &state,
                           DeviceStateFormatVersion target,
                           std::string &error) {
    if (state.state_format.value == 1 && target.value == 2) {
        state.state_format = target;
        error.clear();
        return true;
    }
    error = "proof device state format is incompatible";
    return false;
}

template <typename T> void append_integer(std::vector<std::uint8_t> &out, T value) {
    static_assert(std::is_unsigned_v<T>);
    const auto offset = out.size();
    out.resize(offset + sizeof(T));
    for (std::size_t byte = 0; byte < sizeof(T); ++byte)
        out[offset + byte] =
            static_cast<std::uint8_t>(value >> (byte * 8U));
}
template <typename T>
bool read_integer(std::span<const std::uint8_t> in, std::size_t &cursor,
                  T &value) {
    static_assert(std::is_unsigned_v<T>);
    if (cursor + sizeof(T) > in.size()) return false;
    value = 0;
    for (std::size_t byte = 0; byte < sizeof(T); ++byte)
        value |= static_cast<T>(in[cursor++]) << (byte * 8U);
    return true;
}
void append_float(std::vector<std::uint8_t> &out, float value) {
    append_integer(out, std::bit_cast<std::uint32_t>(value));
}
bool read_float(std::span<const std::uint8_t> in, std::size_t &cursor,
                float &value) {
    std::uint32_t bits{};
    if (!read_integer(in, cursor, bits)) return false;
    value = std::bit_cast<float>(bits);
    return true;
}
} // namespace

std::unique_ptr<DeviceProcessor> native_gain_device_factory() {
    return std::make_unique<NativeEffectDevice>(EffectProcessorType::gain);
}
std::unique_ptr<DeviceProcessor> native_delay_device_factory() {
    return std::make_unique<NativeEffectDevice>(EffectProcessorType::stereo_delay);
}
std::unique_ptr<DeviceProcessor> native_low_pass_device_factory() {
    return std::make_unique<NativeEffectDevice>(EffectProcessorType::low_pass_filter);
}
std::unique_ptr<DeviceProcessor> native_saturation_device_factory() {
    return std::make_unique<NativeEffectDevice>(EffectProcessorType::saturation);
}
std::unique_ptr<DeviceProcessor> native_subtractive_synth_device_factory() {
    return std::make_unique<NativeSubtractiveSynthDevice>();
}
std::unique_ptr<DeviceProcessor> native_granular_synth_device_factory() {
    return std::make_unique<NativeGranularSynthDevice>();
}
std::unique_ptr<DeviceProcessor> native_granular_effect_device_factory() {
    return std::make_unique<NativeGranularEffectDevice>();
}
std::unique_ptr<DeviceProcessor> native_drone_synth_device_factory() {
    return std::make_unique<NativeDroneSynthDevice>();
}
std::size_t native_drone_processor_bytes() noexcept {
    return sizeof(NativeDroneSynthDevice);
}
std::unique_ptr<DeviceProcessor> native_drum_synth_device_factory() {
    return std::make_unique<NativeDrumSynthDevice>();
}
std::size_t native_drum_processor_bytes() noexcept {
    return sizeof(NativeDrumSynthDevice);
}
std::unique_ptr<DeviceProcessor> native_sampler_adapter_factory() {
    return std::make_unique<NativeSamplerAdapter>();
}

struct PreparedDeviceGraph::Runtime {
    struct Entry {
        DeviceInstanceState state;
        DeviceCategory category{DeviceCategory::instrument};
        TrackId track{};
        DeviceRoutingScope routing_scope{DeviceRoutingScope::track};
        DeviceRoutingId routing{};
        std::vector<DeviceParameterDescriptor> parameters;
        std::unique_ptr<DeviceProcessor> processor;
        std::uint8_t transfer_source{0xff};
        bool host_rendered_source{};
        bool transferred{};
    };
    DevicePrepareSpecification specification;
    std::vector<Entry> entries;
    std::vector<float> a_left, a_right, b_left, b_right;
    std::array<DeviceEvent, maximum_events_per_block> filtered{};
    std::uint64_t generation{};
    std::uint64_t transfer_source_generation{};
    std::atomic<bool> active{};
};

std::atomic<std::uint64_t> next_graph_generation{1};

PreparedDeviceGraph::~PreparedDeviceGraph() {
    // Reclamation is a control-thread operation. The callback has already
    // issued stop_processing() at retirement; this is the matching ownership
    // transition before processor/plugin destruction.
    if (runtime_)
        for (auto &entry : runtime_->entries)
            if (entry.processor) entry.processor->deactivate();
}
PreparedDeviceGraph::PreparedDeviceGraph() = default;

bool PreparedDeviceGraph::prepare(const DeviceGraphConfiguration &configuration,
                                  const DeviceRegistry &registry,
                                  const DevicePrepareSpecification &spec,
                                  std::string &error) {
    if (runtime_ && runtime_->active.load(std::memory_order_acquire)) {
        error = "cannot prepare an active device graph; deactivate it first";
        return false;
    }
    if (!spec.maximum_block_size || !spec.maximum_events ||
        spec.maximum_events > maximum_events_per_block ||
        configuration.instances.size() > configuration.maximum_instances) {
        error = "invalid prepared device graph capacity"; return false;
    }
    auto candidate = std::make_unique<Runtime>();
    candidate->specification = spec;
    candidate->entries.reserve(configuration.instances.size());
    candidate->a_left.resize(spec.maximum_block_size);
    candidate->a_right.resize(spec.maximum_block_size);
    candidate->b_left.resize(spec.maximum_block_size);
    candidate->b_right.resize(spec.maximum_block_size);
    candidate->generation = next_graph_generation.fetch_add(
        1, std::memory_order_relaxed);
    std::set<std::uint64_t> instance_ids;
    bool has_source{};
    TrackId active_track{};
    std::vector<const DeviceInstanceConfiguration *> ordered;
    ordered.reserve(configuration.instances.size());
    for (const auto &entry : configuration.instances) ordered.push_back(&entry);
    // Keep source order for same-track/same-category entries without
    // std::stable_sort's temporary buffer. This is control-thread work, but
    // the no-temporary-buffer form also keeps allocator-instrumented lifecycle
    // validation deterministic.
    const auto precedes = [](const auto *a, const auto *b) {
        if (a->track != b->track) return a->track < b->track;
        return a->category == DeviceCategory::instrument &&
               b->category != DeviceCategory::instrument;
    };
    for (std::size_t index = 1; index < ordered.size(); ++index) {
        const auto *value = ordered[index];
        std::size_t position = index;
        while (position && precedes(value, ordered[position - 1])) {
            ordered[position] = ordered[position - 1];
            --position;
        }
        ordered[position] = value;
    }
    for (const auto *configuration_pointer : ordered) {
        const auto &configuration_entry = *configuration_pointer;
        if (active_track != configuration_entry.track) {
            active_track = configuration_entry.track;
            has_source = false;
        }
        auto prepared_state = configuration_entry.state;
        if (!validate_device_state(prepared_state, error) ||
            !instance_ids.insert(prepared_state.instance.value).second) {
            error = "invalid or duplicate device instance identity";
            return false;
        }
        const auto *descriptor = registry.resolve(prepared_state.type.value);
        Runtime::Entry entry;
        if (!descriptor) {
            if (!configuration_entry.missing_allowed) {
                error = "device implementation is unavailable"; return false;
            }
            entry.category = configuration_entry.category;
            entry.processor = std::make_unique<MissingDevice>(
                entry.category == DeviceCategory::audio_effect);
        } else {
            if (descriptor->category != configuration_entry.category) {
                error = "configured device category disagrees with descriptor";
                return false;
            }
            if (prepared_state.state_format != descriptor->state_format) {
                if (!descriptor->state_migration ||
                    !descriptor->state_migration(
                        prepared_state, descriptor->state_format, error) ||
                    prepared_state.state_format != descriptor->state_format ||
                    !validate_device_state(prepared_state, error)) {
                    if (error.empty())
                        error = "device state format is incompatible";
                    return false;
                }
            }
            entry.category = descriptor->category;
            entry.parameters = descriptor->parameters;
            entry.host_rendered_source =
                prepared_state.type.value == sample_instrument_id;
            if (prepared_state.parameter_values.empty()) {
                if (prepared_state.parameters.size() > descriptor->parameters.size()) {
                    error = "legacy positional parameter state is oversized";
                    return false;
                }
                for (std::size_t index = 0; index < descriptor->parameters.size();
                     ++index)
                    prepared_state.parameter_values.push_back(
                        {descriptor->parameters[index].id,
                         index < prepared_state.parameters.size()
                             ? prepared_state.parameters[index]
                             : descriptor->parameters[index].default_value});
            }
            std::set<std::string> values;
            for (auto &value : prepared_state.parameter_values) {
                const auto parameter = std::find_if(
                    descriptor->parameters.begin(), descriptor->parameters.end(),
                    [&](const auto &candidate) {
                        return candidate.id == value.id;
                    });
                if (parameter == descriptor->parameters.end() ||
                    !values.insert(value.id.value).second ||
                    !std::isfinite(value.value) ||
                    value.value < parameter->minimum ||
                    value.value > parameter->maximum) {
                    error = "unknown, duplicate, or out-of-range device parameter";
                    return false;
                }
                value.value = quantize_device_parameter(*parameter, value.value);
            }
            for (const auto &parameter : descriptor->parameters)
                if (!values.contains(parameter.id.value))
                    prepared_state.parameter_values.push_back(
                        {parameter.id, parameter.default_value});
            prepared_state.parameters.clear();
        }
        entry.state = std::move(prepared_state);
        entry.track = configuration_entry.track;
        entry.routing_scope = configuration_entry.routing_scope;
        entry.routing = configuration_entry.routing.value
                            ? configuration_entry.routing
                            : DeviceRoutingId{configuration_entry.track};
        DevicePrepareSpecification instance_spec = spec;
        instance_spec.audio_inputs = has_source ? 2 : 0;
        if (entry.category == DeviceCategory::instrument) {
            if (entry.routing_scope != DeviceRoutingScope::track) {
                error = "instruments require track routing";
                return false;
            }
            // A new instrument begins a separate bounded track-local chain.
            has_source = true;
            instance_spec.audio_inputs = entry.host_rendered_source ? 2 : 0;
            active_track = entry.track;
        } else if (entry.category == DeviceCategory::audio_effect) {
            // An effect-only chain consumes the existing track buffer. This is
            // the migration bridge for legacy sampler/synth sources.
            if (entry.routing_scope == DeviceRoutingScope::track &&
                !entry.track && !has_source) {
                error = "track-local device effect has no track";
                return false;
            }
            if (!has_source || entry.routing_scope != DeviceRoutingScope::track)
                instance_spec.audio_inputs = 2;
            has_source = true;
            if (entry.routing_scope == DeviceRoutingScope::track)
                entry.track = active_track;
        } else { error = "unsupported device category in graph"; return false; }
        if (descriptor &&
            (instance_spec.audio_inputs < descriptor->ports.minimum_audio_inputs ||
             instance_spec.audio_inputs > descriptor->ports.maximum_audio_inputs ||
             instance_spec.audio_outputs < descriptor->ports.minimum_audio_outputs ||
             instance_spec.audio_outputs > descriptor->ports.maximum_audio_outputs)) {
            error = "configured device ports are incompatible";
            return false;
        }
        if (descriptor) {
            if (!descriptor->source_factory && !descriptor->preparation_factory) {
                error = "device has no prepared source factory"; return false;
            }
            if (descriptor->preparation_factory)
                entry.processor = descriptor->preparation_factory(
                    *descriptor, instance_spec, entry.state, error);
            else
                entry.processor = descriptor->source_factory();
            if (!entry.processor) { error = "device factory failed"; return false; }
        }
        if (!descriptor || !descriptor->preparation_factory) {
            if (!entry.processor->prepare(instance_spec, entry.state, error)) return false;
        }
        candidate->entries.push_back(std::move(entry));
    }
    runtime_ = std::move(candidate); error.clear(); return true;
}

void PreparedDeviceGraph::prepare_processor_transfers_from(
    const PreparedDeviceGraph &previous) noexcept {
    if (!runtime_ || !previous.runtime_) return;
    runtime_->transfer_source_generation = previous.runtime_->generation;
    for (auto &next : runtime_->entries) {
        next.transfer_source = 0xff;
        for (std::size_t index = 0; index < previous.runtime_->entries.size();
             ++index) {
            const auto &old = previous.runtime_->entries[index];
            // Parameters are intentionally excluded. Accepted authored values
            // are reconciled by ordinary bounded events and must not force a
            // voice/tail reset during an unrelated structural edit.
            if (old.state.instance == next.state.instance &&
                old.state.type == next.state.type &&
                old.state.implementation_version ==
                    next.state.implementation_version &&
                old.state.state_format == next.state.state_format &&
                old.state.audio_inputs == next.state.audio_inputs &&
                old.state.audio_outputs == next.state.audio_outputs &&
                old.state.assets == next.state.assets &&
                old.state.opaque == next.state.opaque &&
                old.category == next.category && old.track == next.track &&
                old.routing_scope == next.routing_scope &&
                old.routing == next.routing &&
                old.host_rendered_source == next.host_rendered_source) {
                next.transfer_source = static_cast<std::uint8_t>(index);
                break;
            }
        }
    }
}

std::size_t PreparedDeviceGraph::transfer_compatible_processors_from(
    PreparedDeviceGraph &previous) noexcept {
    if (!runtime_ || !previous.runtime_ ||
        runtime_->transfer_source_generation != previous.runtime_->generation ||
        runtime_->specification.sample_rate !=
            previous.runtime_->specification.sample_rate ||
        runtime_->specification.maximum_block_size !=
            previous.runtime_->specification.maximum_block_size ||
        runtime_->specification.maximum_events !=
            previous.runtime_->specification.maximum_events)
        return 0;
    std::size_t transferred{};
    for (auto &next : runtime_->entries) {
        if (next.transfer_source >= previous.runtime_->entries.size()) continue;
        auto &old = previous.runtime_->entries[next.transfer_source];
        // The source generation and prepared numeric index make this callback
        // check bounded. Numeric instance identity prevents accidental reuse
        // if a malformed plan is ever presented.
        if (old.state.instance != next.state.instance) continue;
        std::swap(next.processor, old.processor);
        next.transferred = true;
        ++transferred;
    }
    return transferred;
}

void PreparedDeviceGraph::activate() noexcept {
    if (!runtime_) return;
    for (auto &entry : runtime_->entries)
        if (!entry.transferred) entry.processor->activate();
    runtime_->active.store(true, std::memory_order_release);
}

void PreparedDeviceGraph::process(std::span<float> left,
                                  std::span<float> right,
                                  std::span<const DeviceEvent> events,
                                  const DeviceTransportView &transport,
                                  Mixer *mixer) noexcept {
    if (!runtime_ || left.size() > runtime_->specification.maximum_block_size ||
        right.size() != left.size()) return;
    auto input_left = std::span<const float>{};
    auto input_right = std::span<const float>{};
    auto output_left = std::span<float>(runtime_->a_left).first(left.size());
    auto output_right = std::span<float>(runtime_->a_right).first(right.size());
    bool use_a{true};
    TrackId active_track{};
    bool has_chain{};
    bool replaces_track{};
    const auto mix_chain = [&] {
        if (!has_chain) return;
        if (replaces_track && mixer) {
            auto destination_left = mixer->mutable_track_left(active_track);
            auto destination_right = mixer->mutable_track_right(active_track);
            if (destination_left.size() == input_left.size() &&
                destination_right.size() == input_right.size()) {
                std::copy(input_left.begin(), input_left.end(),
                          destination_left.begin());
                std::copy(input_right.begin(), input_right.end(),
                          destination_right.begin());
            }
            return;
        }
        for (std::size_t frame = 0; frame < left.size(); ++frame) {
            if (active_track && mixer)
                (void)mixer->add_track(active_track, frame, input_left[frame],
                                       input_right[frame]);
            else {
                left[frame] += input_left[frame];
                right[frame] += input_right[frame];
            }
        }
    };
    for (auto &entry : runtime_->entries) {
        if (entry.routing_scope != DeviceRoutingScope::track)
            continue;
        if (entry.track != active_track) {
            mix_chain();
            input_left = {};
            input_right = {};
            use_a = true;
            output_left = std::span<float>(runtime_->a_left).first(left.size());
            output_right = std::span<float>(runtime_->a_right).first(right.size());
            active_track = entry.track;
            has_chain = false;
            replaces_track = false;
        }
        if (entry.category == DeviceCategory::instrument) {
            has_chain = true;
            if (entry.host_rendered_source && mixer) {
                auto legacy_left = mixer->mutable_track_left(entry.track);
                auto legacy_right = mixer->mutable_track_right(entry.track);
                if (legacy_left.size() != left.size() ||
                    legacy_right.size() != right.size())
                    continue;
                input_left = legacy_left;
                input_right = legacy_right;
                replaces_track = true;
            } else {
                replaces_track = false;
            }
        } else if (!has_chain) {
            if (!mixer) continue;
            auto legacy_left = mixer->mutable_track_left(entry.track);
            auto legacy_right = mixer->mutable_track_right(entry.track);
            if (legacy_left.size() != left.size() ||
                legacy_right.size() != right.size())
                continue;
            input_left = legacy_left;
            input_right = legacy_right;
            has_chain = true;
            replaces_track = true;
        }
        std::size_t count{};
        for (const auto &event : events)
            if ((!event.graph_generation ||
                 event.graph_generation == runtime_->generation) &&
                (!event.target.value || event.target == entry.state.instance) &&
                count < runtime_->filtered.size())
                runtime_->filtered[count++] = event;
        DeviceProcessContext context{input_left, input_right, output_left,
                                     output_right,
                                     {runtime_->filtered.data(), count},
                                     transport, entry.state.instance,
                                     runtime_->specification.sample_rate};
        for (std::size_t index = 0; index < count; ++index) {
            const auto &event = runtime_->filtered[index];
            if ((event.type != DeviceEventType::parameter &&
                 event.type != DeviceEventType::modulation) ||
                event.runtime_parameter >= entry.parameters.size())
                continue;
            const auto &descriptor = entry.parameters[event.runtime_parameter];
            if (descriptor.read_only || !descriptor.available ||
                (event.type == DeviceEventType::modulation &&
                 !descriptor.modulatable))
                continue;
            const auto found = std::find_if(
                entry.state.parameter_values.begin(),
                entry.state.parameter_values.end(), [&](const auto &value) {
                    return value.id == descriptor.id;
                });
            if (found != entry.state.parameter_values.end() &&
                event.type == DeviceEventType::parameter)
                found->value = quantize_device_parameter(descriptor, event.value);
        }
        if (entry.state.bypass && entry.category == DeviceCategory::audio_effect) {
            // Consume controls without advancing filter/delay state.
            DeviceProcessContext controls{{}, {}, {}, {}, context.events,
                                          context.transport, context.instance,
                                          context.sample_rate};
            entry.processor->process(controls);
            std::copy(input_left.begin(), input_left.end(), output_left.begin());
            std::copy(input_right.begin(), input_right.end(), output_right.begin());
        } else entry.processor->process(context);
        input_left = output_left; input_right = output_right;
        use_a = !use_a;
        output_left = use_a ? std::span<float>(runtime_->a_left).first(left.size())
                            : std::span<float>(runtime_->b_left).first(left.size());
        output_right = use_a ? std::span<float>(runtime_->a_right).first(right.size())
                             : std::span<float>(runtime_->b_right).first(right.size());
    }
    mix_chain();
}

void PreparedDeviceGraph::process_effects(
    DeviceRoutingScope scope, DeviceRoutingId routing, std::span<float> left,
    std::span<float> right, std::span<const DeviceEvent> events,
    const DeviceTransportView &transport) noexcept {
    if (!runtime_ || left.size() > runtime_->specification.maximum_block_size ||
        right.size() != left.size())
        return;
    std::span<const float> input_left = left, input_right = right;
    auto output_left = std::span<float>(runtime_->a_left).first(left.size());
    auto output_right = std::span<float>(runtime_->a_right).first(right.size());
    bool use_a{true}, processed{};
    for (auto &entry : runtime_->entries) {
        if (entry.category != DeviceCategory::audio_effect ||
            entry.routing_scope != scope || entry.routing != routing)
            continue;
        std::size_t count{};
        for (const auto &event : events)
            if ((!event.graph_generation ||
                 event.graph_generation == runtime_->generation) &&
                event.target == entry.state.instance &&
                count < runtime_->filtered.size())
                runtime_->filtered[count++] = event;
        DeviceProcessContext context{input_left, input_right, output_left,
                                     output_right,
                                     {runtime_->filtered.data(), count},
                                     transport, entry.state.instance,
                                     runtime_->specification.sample_rate};
        if (entry.state.bypass) {
            DeviceProcessContext controls{{}, {}, {}, {}, context.events,
                                          context.transport, context.instance,
                                          context.sample_rate};
            entry.processor->process(controls);
            std::copy(input_left.begin(), input_left.end(), output_left.begin());
            std::copy(input_right.begin(), input_right.end(), output_right.begin());
        } else {
            entry.processor->process(context);
        }
        input_left = output_left;
        input_right = output_right;
        processed = true;
        use_a = !use_a;
        output_left = use_a ? std::span<float>(runtime_->a_left).first(left.size())
                            : std::span<float>(runtime_->b_left).first(left.size());
        output_right = use_a ? std::span<float>(runtime_->a_right).first(right.size())
                             : std::span<float>(runtime_->b_right).first(right.size());
    }
    if (processed) {
        std::copy(input_left.begin(), input_left.end(), left.begin());
        std::copy(input_right.begin(), input_right.end(), right.begin());
    }
}

void PreparedDeviceGraph::reset() noexcept {
    if (runtime_) for (auto &entry : runtime_->entries) entry.processor->reset();
}
void PreparedDeviceGraph::deactivate() noexcept {
    if (runtime_) {
        // The callback owns the stop acknowledgement. Destruction and plugin
        // deactivation remain deferred to control-thread reclamation.
        for (auto &entry : runtime_->entries) entry.processor->stop_processing();
        runtime_->active.store(false, std::memory_order_release);
    }
}
std::size_t PreparedDeviceGraph::instance_count() const noexcept {
    return runtime_ ? runtime_->entries.size() : 0;
}
bool PreparedDeviceGraph::capture_states(std::vector<DeviceInstanceState> &out,
                                         std::string &error) const {
    if (!runtime_) { error = "device graph is not prepared"; return false; }
    if (runtime_->active.load(std::memory_order_acquire)) {
        error = "active device state capture requires acknowledged quiescence";
        return false;
    }
    std::vector<DeviceInstanceState> candidate;
    candidate.reserve(runtime_->entries.size());
    for (const auto &entry : runtime_->entries) {
        auto state = entry.state;
        if (entry.processor && !entry.processor->capture_state(state, error))
            return false;
        // The graph is the acknowledged authority for host-authored event
        // values. Some native processors retain their preparation snapshot;
        // preserve the graph's event-reconciled values while accepting any
        // processor-owned opaque/current state returned above.
        state.parameter_values = entry.state.parameter_values;
        candidate.push_back(std::move(state));
    }
    out = std::move(candidate); error.clear(); return true;
}
std::uint64_t PreparedDeviceGraph::generation() const noexcept {
    return runtime_ ? runtime_->generation : 0;
}

bool PreparedDeviceGraph::owns_instrument(DeviceInstanceId instance) const noexcept {
    return runtime_ && std::any_of(
        runtime_->entries.begin(), runtime_->entries.end(), [&](const auto &entry) {
            return entry.category == DeviceCategory::instrument &&
                   entry.state.instance == instance;
        });
}

bool PreparedDeviceGraph::resolve_parameter(DeviceInstanceId instance,
                                            std::string_view stable_id,
                                            std::uint32_t &runtime) const noexcept {
    if (!runtime_) return false;
    const auto entry = std::find_if(runtime_->entries.begin(),
        runtime_->entries.end(), [&](const auto &candidate) {
            return candidate.state.instance == instance;
        });
    if (entry == runtime_->entries.end()) return false;
    const auto parameter = std::find_if(entry->parameters.begin(),
        entry->parameters.end(), [&](const auto &candidate) {
            return candidate.id.value == stable_id;
        });
    if (parameter == entry->parameters.end()) return false;
    runtime = static_cast<std::uint32_t>(parameter - entry->parameters.begin());
    return true;
}

bool validate_device_state(const DeviceInstanceState &state, std::string &error) {
    std::set<std::string> parameter_ids;
    if (state.type.value.empty() || state.type.value.size() > 255 ||
        !state.instance.value ||
        !state.state_format.value || state.parameters.size() > state.maximum_parameters ||
        state.assets.size() > state.maximum_assets ||
        state.opaque.size() > state.maximum_opaque_bytes ||
        state.audio_inputs > 2 || state.audio_outputs > 2 ||
        state.parameter_values.size() > state.maximum_parameters ||
        std::any_of(state.parameters.begin(), state.parameters.end(),
                    [](float value) { return !std::isfinite(value); }) ||
        std::any_of(state.parameter_values.begin(), state.parameter_values.end(),
                    [&](const auto &value) {
                        return value.id.value.empty() ||
                               value.id.value.size() > 127 ||
                               !std::isfinite(value.value) ||
                               !parameter_ids.insert(value.id.value).second;
                    })) {
        error = "invalid device instance state"; return false;
    }
    error.clear(); return true;
}

std::vector<std::uint8_t> serialize_device_state(const DeviceInstanceState &state) {
    std::string error;
    if (!validate_device_state(state, error)) return {};
    std::vector<std::uint8_t> out;
    out.reserve(64 + state.type.value.size() + state.parameters.size() * 4 +
                state.assets.size() * 8 + state.opaque.size());
    const bool identity_state = !state.parameter_values.empty();
    append_integer(out, identity_state ? std::uint32_t{0x3253444e}
                                       : std::uint32_t{0x3153444e});
    append_integer(out, std::uint16_t(state.type.value.size()));
    out.insert(out.end(), state.type.value.begin(), state.type.value.end());
    append_integer(out, state.instance.value);
    append_integer(out, state.implementation_version.major);
    append_integer(out, state.implementation_version.minor);
    append_integer(out, state.implementation_version.patch);
    append_integer(out, state.state_format.value);
    if (identity_state) {
        append_integer(out, std::uint16_t(state.parameter_values.size()));
        for (const auto &value : state.parameter_values) {
            append_integer(out, std::uint16_t(value.id.value.size()));
            out.insert(out.end(), value.id.value.begin(), value.id.value.end());
            append_float(out, value.value);
        }
    } else {
        append_integer(out, std::uint16_t(state.parameters.size()));
        for (float value : state.parameters) append_float(out, value);
    }
    append_integer(out, std::uint16_t(state.assets.size()));
    for (auto asset : state.assets) append_integer(out, asset.value);
    append_integer(out, std::uint32_t(state.opaque.size()));
    out.insert(out.end(), state.opaque.begin(), state.opaque.end());
    append_integer(out, state.audio_inputs);
    append_integer(out, state.audio_outputs);
    append_integer(out, std::uint8_t(state.bypass));
    return out;
}

bool deserialize_device_state(std::span<const std::uint8_t> input,
                              DeviceInstanceState &state, std::string &error) {
    DeviceInstanceState candidate;
    std::size_t cursor{}; std::uint32_t magic{}; std::uint16_t text{};
    if (!read_integer(input, cursor, magic) ||
        (magic != 0x3153444e && magic != 0x3253444e) ||
        !read_integer(input, cursor, text) || cursor + text > input.size()) {
        error = "invalid device state envelope"; return false;
    }
    candidate.type.value.assign(reinterpret_cast<const char *>(input.data() + cursor), text);
    cursor += text;
    std::uint16_t parameter_count{}, asset_count{}; std::uint32_t opaque_count{};
    if (!read_integer(input, cursor, candidate.instance.value) ||
        !read_integer(input, cursor, candidate.implementation_version.major) ||
        !read_integer(input, cursor, candidate.implementation_version.minor) ||
        !read_integer(input, cursor, candidate.implementation_version.patch) ||
        !read_integer(input, cursor, candidate.state_format.value) ||
        !read_integer(input, cursor, parameter_count) ||
        parameter_count > candidate.maximum_parameters) {
        error = "invalid device state fields"; return false;
    }
    if (magic == 0x3253444e) {
        candidate.parameter_values.reserve(parameter_count);
        for (std::size_t index = 0; index < parameter_count; ++index) {
            std::uint16_t id_size{};
            if (!read_integer(input, cursor, id_size) || id_size == 0 ||
                cursor + id_size > input.size()) {
                error = "truncated device parameter identity";
                return false;
            }
            DeviceInstanceState::ParameterValue value;
            value.id.value.assign(
                reinterpret_cast<const char *>(input.data() + cursor), id_size);
            cursor += id_size;
            if (!read_float(input, cursor, value.value)) {
                error = "truncated device parameter value";
                return false;
            }
            candidate.parameter_values.push_back(std::move(value));
        }
    } else {
        candidate.parameters.resize(parameter_count);
        for (auto &value : candidate.parameters)
            if (!read_float(input, cursor, value)) {
                error = "truncated device parameters";
                return false;
            }
    }
    if (!read_integer(input, cursor, asset_count) || asset_count > candidate.maximum_assets) {
        error = "invalid device assets"; return false;
    }
    candidate.assets.resize(asset_count);
    for (auto &asset : candidate.assets)
        if (!read_integer(input, cursor, asset.value)) { error = "truncated device assets"; return false; }
    if (!read_integer(input, cursor, opaque_count) || opaque_count > candidate.maximum_opaque_bytes ||
        cursor + opaque_count > input.size()) { error = "invalid opaque device state"; return false; }
    candidate.opaque.assign(input.begin() + cursor, input.begin() + cursor + opaque_count);
    cursor += opaque_count;
    std::uint8_t bypass{};
    if (!read_integer(input, cursor, candidate.audio_inputs) ||
        !read_integer(input, cursor, candidate.audio_outputs) ||
        !read_integer(input, cursor, bypass) || bypass > 1 ||
        cursor != input.size()) {
        error = "invalid device state trailer"; return false;
    }
    candidate.bypass = bypass != 0;
    if (!validate_device_state(candidate, error)) return false;
    state = std::move(candidate); error.clear(); return true;
}

void register_proof_device_factories(DeviceRegistry &registry,
                                     std::string &error) {
    const auto parameter = [](std::string id, std::string name, float minimum,
                              float maximum, float initial,
                              DeviceParameterKind kind =
                                  DeviceParameterKind::continuous,
                              DeviceParameterMapping mapping =
                                  DeviceParameterMapping::linear) {
        DeviceParameterDescriptor value;
        value.id.value = std::move(id);
        value.name = std::move(name);
        value.short_label = value.name;
        value.minimum = minimum;
        value.maximum = maximum;
        value.default_value = initial;
        value.step = kind == DeviceParameterKind::continuous
                         ? (mapping == DeviceParameterMapping::logarithmic
                                ? 1.0F
                                : (maximum - minimum) / 100.0F)
                         : 1.0F;
        value.kind = kind;
        value.mapping = mapping;
        value.automatable = true;
        value.modulatable = kind == DeviceParameterKind::continuous;
        value.lockable = true;
        value.group = "Main";
        value.group_id = "main";
        return value;
    };
    DeviceDescriptor instrument;
    instrument.type.value = proof_instrument_type;
    instrument.display_name = "Architecture Proof Instrument";
    instrument.vendor = "NEUROGENIC";
    instrument.description = "Internal deterministic lifecycle proof";
    instrument.category = DeviceCategory::instrument;
    instrument.factory = DeviceFactoryBoundary::source_factory_reserved;
    instrument.state_format = {2};
    instrument.capabilities = DeviceCapability::audio_output |
                              DeviceCapability::note_input |
                              DeviceCapability::parameters |
                              DeviceCapability::state;
    instrument.ports = {0, 0, 2, 2, true, false};
    instrument.parameters = {parameter("gain", "Gain", 0, 1, 0.25F)};
    instrument.state_supported = true;
    instrument.source_factory = proof_instrument_factory;
    instrument.state_migration = proof_state_migration;
    if (!registry.register_device(std::move(instrument), {}, error)) return;
    DeviceDescriptor effect;
    effect.type.value = proof_effect_type;
    effect.display_name = "Architecture Proof Gain";
    effect.vendor = "NEUROGENIC";
    effect.description = "Internal deterministic lifecycle proof";
    effect.category = DeviceCategory::audio_effect;
    effect.factory = DeviceFactoryBoundary::source_factory_reserved;
    effect.state_format = {2};
    effect.capabilities = DeviceCapability::audio_input |
                          DeviceCapability::audio_output |
                          DeviceCapability::parameters |
                          DeviceCapability::state;
    effect.ports = {2, 2, 2, 2, false, false};
    effect.parameters = {parameter("gain", "Gain", 0, 2, 1)};
    effect.state_supported = true;
    effect.source_factory = proof_effect_factory;
    effect.state_migration = proof_state_migration;
    if (!registry.register_device(std::move(effect), {}, error)) return;

    DeviceDescriptor rich;
    rich.type.value = proof_rich_instrument_type;
    rich.display_name = "Descriptor-rich Proof Instrument";
    rich.vendor = "NEUROGENIC";
    rich.description = "Experimental descriptor-driven acceptance device";
    rich.category = DeviceCategory::instrument;
    rich.factory = DeviceFactoryBoundary::source_factory_reserved;
    rich.state_format = {2};
    rich.capabilities = instrument.capabilities;
    rich.ports = {0, 0, 2, 2, true, false};
    rich.parameters = {
        parameter("gain", "Gain", 0, 1, 0.25F),
        parameter("cutoff", "Cutoff", 20, 20000, 1000,
                  DeviceParameterKind::continuous,
                  DeviceParameterMapping::logarithmic),
        parameter("pan", "Pan", -1, 1, 0),
        parameter("voices", "Voices", 1, 16, 8,
                  DeviceParameterKind::integer),
        parameter("enabled", "Enabled", 0, 1, 1,
                  DeviceParameterKind::boolean),
        parameter("mode", "Mode", 0, 2, 0,
                  DeviceParameterKind::enumeration),
        parameter("attack", "Attack", 0.001F, 10, 0.01F,
                  DeviceParameterKind::continuous,
                  DeviceParameterMapping::logarithmic),
        parameter("release", "Release", 0.001F, 20, 0.2F,
                  DeviceParameterKind::continuous,
                  DeviceParameterMapping::logarithmic),
        parameter("drive", "Drive", 1, 20, 1),
        parameter("quality", "Quality", 0, 3, 2,
                  DeviceParameterKind::integer)};
    rich.parameters[5].enumeration_labels = {"Clean", "Warm", "Bright"};
    rich.parameters[8].automatable = false;
    rich.parameters[8].modulatable = false;
    rich.parameters[8].lockable = false;
    for (std::size_t index = 0; index < rich.parameters.size(); ++index) {
        rich.parameters[index].preferred_page = index < 8 ? 0 : 1;
        rich.parameters[index].preferred_order =
            static_cast<std::uint16_t>(index);
    }
    rich.state_supported = true;
    rich.source_factory = proof_instrument_factory;
    rich.state_migration = proof_state_migration;
    (void)registry.register_device(std::move(rich), {}, error);
}

} // namespace neurogenic
