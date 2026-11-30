#include "example_devices.hpp"
#include "granular_reference.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
using namespace neurogenic;

float value(const DeviceInstanceState &state, std::string_view id, float fallback) {
    const auto found = std::find_if(state.parameter_values.begin(),
        state.parameter_values.end(), [&](const auto &entry) {
            return entry.id.value == id;
        });
    return found == state.parameter_values.end() ? fallback : found->value;
}

class Gain final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &, const DeviceInstanceState &state,
                 std::string &error) override {
        state_ = state; gain_ = value(state, "gain", 1.0F);
        balance_ = value(state, "balance", 0.0F); error.clear(); return true;
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        for (const auto &event : context.events)
            if (event.type == DeviceEventType::parameter) {
                if (event.runtime_parameter == 0) gain_ = event.value;
                if (event.runtime_parameter == 1) balance_ = event.value;
            }
        const float left = gain_ * std::min(1.0F, 1.0F - balance_);
        const float right = gain_ * std::min(1.0F, 1.0F + balance_);
        for (std::size_t i = 0; i < context.output_left.size(); ++i) {
            context.output_left[i] = context.input_left[i] * left;
            context.output_right[i] = context.input_right[i] * right;
        }
    }
    void reset() noexcept override { gain_ = 1.0F; balance_ = 0.0F; }
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state, std::string &error) const override {
        state = state_; state.parameter_values = {{{"gain"}, gain_},
                                                  {{"balance"}, balance_}};
        error.clear(); return true;
    }
  private: DeviceInstanceState state_; float gain_{1.0F}, balance_{};
};

class Oscillator final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        sample_rate_ = spec.sample_rate; state_ = state;
        level_ = value(state, "level", 0.2F); error.clear(); return sample_rate_ != 0;
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        std::size_t cursor{};
        for (std::size_t frame = 0; frame < context.output_left.size(); ++frame) {
            while (cursor < context.events.size() &&
                   context.events[cursor].frame_offset == frame) {
                const auto &event = context.events[cursor++];
                if (event.type == DeviceEventType::note_on) start(event);
                else if (event.type == DeviceEventType::note_off) stop(event.note);
                else if (event.type == DeviceEventType::parameter) level_ = event.value;
            }
            float sample{};
            for (auto &voice : voices_) if (voice.active) {
                sample += std::sin(voice.phase) * level_;
                voice.phase += 6.28318530718F * voice.frequency / sample_rate_;
                if (voice.phase >= 6.28318530718F) voice.phase -= 6.28318530718F;
            }
            context.output_left[frame] = context.output_right[frame] = sample;
        }
    }
    void reset() noexcept override { voices_ = {}; }
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state, std::string &error) const override {
        state = state_; state.parameter_values = {{{"level"}, level_}};
        error.clear(); return true;
    }
  private:
    struct Voice { NoteIdentity owner{}; float phase{}, frequency{}; bool active{}; };
    void start(const DeviceEvent &event) noexcept {
        auto *voice = &voices_[0];
        for (auto &candidate : voices_) if (!candidate.active) { voice = &candidate; break; }
        *voice = {event.note, 0.0F,
                  440.0F * std::pow(2.0F, (static_cast<int>(event.pitch) - 69) / 12.0F), true};
    }
    void stop(NoteIdentity owner) noexcept {
        for (auto &voice : voices_) if (voice.owner == owner) voice.active = false;
    }
    DeviceInstanceState state_; std::array<Voice, 8> voices_{};
    std::uint32_t sample_rate_{48000}; float level_{0.2F};
};

class AssetPlayer final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        state_ = state; sample_rate_ = spec.sample_rate;
        if (!spec.prepared_assets) {
            error = "asset player requires prepared immutable assets";
            return false;
        }
        assets_ = *spec.prepared_assets;
        if (state_.assets.empty() || !assets_.find(state_.assets[0])) {
            error = "asset player state references a missing prepared asset";
            return false;
        }
        error.clear(); return true;
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        for (const auto &event : context.events)
            if (event.type == DeviceEventType::note_on) { position_ = 0; playing_ = true; }
            else if (event.type == DeviceEventType::note_off) playing_ = false;
        const auto *asset = state_.assets.empty() ? nullptr : assets_.find(state_.assets[0]);
        for (std::size_t frame = 0; frame < context.output_left.size(); ++frame) {
            float sample{};
            if (playing_ && asset && position_ < asset->sample()->frames()) {
                sample = asset->sample()->interleaved[position_ * asset->sample()->channels];
                ++position_;
            }
            context.output_left[frame] = context.output_right[frame] = sample;
        }
    }
    void reset() noexcept override { playing_ = false; position_ = 0; }
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state, std::string &error) const override {
        state = state_; error.clear(); return true;
    }
  private: DeviceInstanceState state_; PreparedDeviceAssets assets_;
    std::uint32_t sample_rate_{48000}; std::size_t position_{}; bool playing_{};
};

std::unique_ptr<DeviceProcessor> gain() { return std::make_unique<Gain>(); }
std::unique_ptr<DeviceProcessor> oscillator() { return std::make_unique<Oscillator>(); }
std::unique_ptr<DeviceProcessor> asset_player() { return std::make_unique<AssetPlayer>(); }

DeviceParameterDescriptor parameter(std::string id, std::string name,
                                    float minimum, float maximum, float initial) {
    DeviceParameterDescriptor p;
    p.id.value = std::move(id); p.name = p.short_label = std::move(name);
    p.minimum = minimum; p.maximum = maximum; p.default_value = initial;
    p.step = 0.01F; p.group = p.group_id = "main"; p.page = p.page_id = "main";
    p.modulatable = p.lockable = true; return p;
}
} // namespace

bool register_neurogenic_sdk_examples(neurogenic::DeviceRegistry &registry,
                                      std::string &error) {
    using namespace neurogenic;
    DeviceDescriptor effect;
    effect.type.value = "org.neurogenic.sdk-example.balance";
    effect.display_name = "SDK Balance"; effect.vendor = "NEUROGENIC SDK";
    effect.description = "Source-linked stereo gain and balance example";
    effect.category = DeviceCategory::audio_effect;
    effect.factory = DeviceFactoryBoundary::source_factory_reserved;
    effect.source_factory = gain; effect.ports = {2, 2, 2, 2, false, false};
    effect.capabilities = DeviceCapability::audio_input | DeviceCapability::audio_output |
                          DeviceCapability::parameters | DeviceCapability::state;
    effect.state_supported = true;
    effect.parameters = {parameter("gain", "Gain", 0.0F, 2.0F, 1.0F),
                         parameter("balance", "Balance", -1.0F, 1.0F, 0.0F)};
    if (!registry.register_device(effect, {}, error)) return false;

    DeviceDescriptor instrument;
    instrument.type.value = "org.neurogenic.sdk-example.oscillator";
    instrument.display_name = "SDK Oscillator"; instrument.vendor = "NEUROGENIC SDK";
    instrument.category = DeviceCategory::instrument;
    instrument.factory = DeviceFactoryBoundary::source_factory_reserved;
    instrument.source_factory = oscillator; instrument.ports = {0, 0, 2, 2, true, false};
    instrument.capabilities = DeviceCapability::audio_output | DeviceCapability::note_input |
                              DeviceCapability::parameters | DeviceCapability::state;
    instrument.state_supported = true;
    instrument.parameters = {parameter("level", "Level", 0.0F, 1.0F, 0.2F)};
    if (!registry.register_device(instrument, {}, error)) return false;

    DeviceDescriptor asset;
    asset.type.value = "org.neurogenic.sdk-example.asset-player";
    asset.display_name = "SDK Asset Player"; asset.vendor = "NEUROGENIC SDK";
    asset.category = DeviceCategory::instrument;
    asset.factory = DeviceFactoryBoundary::source_factory_reserved;
    asset.source_factory = asset_player; asset.ports = {0, 0, 2, 2, true, false};
    asset.capabilities = DeviceCapability::audio_output | DeviceCapability::note_input |
                         DeviceCapability::assets | DeviceCapability::state;
    asset.asset_requirements = {"prepared immutable sample"}; asset.state_supported = true;
    if (!registry.register_device(asset, {}, error)) return false;
    return register_neurogenic_granular_reference(registry, error);
}
