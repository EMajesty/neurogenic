#include "granular_reference.hpp"
#include "neurogenic/dsp/granular.hpp"
#include <algorithm>
#include <array>

namespace {
using namespace neurogenic;

float state_value(const DeviceInstanceState &state, std::string_view id,
                  float fallback) {
    const auto found = std::find_if(state.parameter_values.begin(),
        state.parameter_values.end(), [&](const auto &entry) { return entry.id.value == id; });
    return found == state.parameter_values.end() ? fallback : found->value;
}

class GranularReference final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (!spec.prepared_assets || state.assets.empty()) {
            error = "granular reference requires one prepared sample asset";
            return false;
        }
        assets_ = *spec.prepared_assets;
        const auto *asset = assets_.find(state.assets.front());
        if (!asset || !asset->sample() || asset->sample()->frames() == 0) {
            error = "granular reference asset is unavailable";
            return false;
        }
        state_ = state;
        kernel_ = granular::Kernel(spec.sample_rate, seed_);
        const auto *sample = asset->sample();
        kernel_.set_source({asset->asset, asset->version,
            sample->interleaved.data(), sample->frames(), sample->channels,
            sample->sample_rate, 0, sample->frames()});
        granular::Parameters parameters;
        parameters.position = state_value(state, "position", 0.25F);
        parameters.position_spray = state_value(state, "spray", 0.1F);
        parameters.duration_ms = state_value(state, "duration-ms", 80.0F);
        parameters.density = state_value(state, "density", 12.0F);
        parameters.pitch_semitones = state_value(state, "pitch", 0.0F);
        parameters.pitch_variation = state_value(state, "pitch-random", 0.0F);
        parameters.reverse_probability = state_value(state, "reverse", 0.0F);
        parameters.amplitude = state_value(state, "grain-level", 0.25F);
        parameters.stereo_spread = state_value(state, "stereo-spread", 0.5F);
        parameters.output_gain = state_value(state, "output", 1.0F);
        kernel_.set_parameters(parameters);
        error.clear();
        return true;
    }
    void activate() noexcept override {}
    void process(DeviceProcessContext &context) noexcept override {
        auto parameters = kernel_.parameters();
        std::size_t event_index{};
        for (std::size_t frame = 0; frame < context.output_left.size(); ++frame) {
            while (event_index < context.events.size() &&
                   context.events[event_index].frame_offset == frame) {
                const auto &event = context.events[event_index++];
                if (event.type == DeviceEventType::note_on) start(event.note, event.pitch);
                else if (event.type == DeviceEventType::note_off) stop(event.note);
                else if (event.type == DeviceEventType::parameter) {
                    apply_parameter(parameters, event.runtime_parameter, event.value);
                    kernel_.set_parameters(parameters);
                }
            }
            std::span<float> left{context.output_left.data() + frame, 1};
            std::span<float> right{context.output_right.data() + frame, 1};
            kernel_.process(left, right);
        }
    }
    void reset() noexcept override { kernel_.reset(); owners_ = {}; }
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state, std::string &error) const override {
        state = state_;
        const auto &p = kernel_.parameters();
        state.parameter_values = {
            {{{"position"}}, p.position}, {{{"spray"}}, p.position_spray},
            {{{"duration-ms"}}, p.duration_ms}, {{{"density"}}, p.density},
            {{{"pitch"}}, p.pitch_semitones}, {{{"pitch-random"}}, p.pitch_variation},
            {{{"reverse"}}, p.reverse_probability}, {{{"grain-level"}}, p.amplitude},
            {{{"stereo-spread"}}, p.stereo_spread}, {{{"output"}}, p.output_gain}};
        error.clear(); return true;
    }
  private:
    void start(NoteIdentity owner, std::uint8_t pitch) noexcept {
        std::size_t index{};
        for (; index < owners_.size(); ++index)
            if (!owners_[index].active) break;
        if (index == owners_.size()) index = next_voice_++ % owners_.size();
        if (owners_[index].active) kernel_.note_off(static_cast<std::uint32_t>(index));
        owners_[index] = {owner, true};
        (void)kernel_.note_on(static_cast<std::uint32_t>(index),
                             static_cast<float>(static_cast<int>(pitch) - 60));
    }
    void stop(NoteIdentity owner) noexcept {
        for (std::size_t index = 0; index < owners_.size(); ++index)
            if (owners_[index].active && owners_[index].owner == owner) {
                kernel_.note_off(static_cast<std::uint32_t>(index));
                owners_[index].active = false;
            }
    }
    static void apply_parameter(granular::Parameters &p, std::uint32_t index,
                                float value) noexcept {
        switch (index) {
        case 0: p.position = value; break; case 1: p.position_spray = value; break;
        case 2: p.duration_ms = value; break; case 3: p.density = value; break;
        case 4: p.pitch_semitones = value; break; case 5: p.pitch_variation = value; break;
        case 6: p.reverse_probability = value; break; case 7: p.amplitude = value; break;
        case 8: p.stereo_spread = value; break; case 9: p.output_gain = value; break;
        default: break;
        }
    }
    struct Owner { NoteIdentity owner{}; bool active{}; };
    DeviceInstanceState state_{};
    PreparedDeviceAssets assets_{};
    granular::Kernel kernel_{};
    std::array<Owner, granular::Kernel::maximum_voices> owners_{};
    std::size_t next_voice_{};
    static constexpr std::uint64_t seed_ = 0x103103103ULL;
};

std::unique_ptr<DeviceProcessor> factory() { return std::make_unique<GranularReference>(); }

DeviceParameterDescriptor parameter(std::string id, std::string name, float lo,
                                    float hi, float initial, std::uint16_t page,
                                    std::string unit = {}) {
    DeviceParameterDescriptor result;
    result.id.value = std::move(id); result.name = result.short_label = std::move(name);
    result.minimum = lo; result.maximum = hi; result.default_value = initial;
    result.step = (hi - lo) / 200.0F; result.unit = std::move(unit);
    result.group = result.group_id = page == 0 ? "Cloud" : "Pitch & Output";
    result.page = result.page_id = page == 0 ? "cloud" : "pitch-output";
    result.preferred_page = page; result.modulatable = result.lockable = true;
    return result;
}
} // namespace

bool register_neurogenic_granular_reference(neurogenic::DeviceRegistry &registry,
                                             std::string &error) {
    neurogenic::DeviceDescriptor descriptor;
    descriptor.type.value = std::string(neurogenic_granular_reference_type);
    descriptor.display_name = "Experimental Granular Reference";
    descriptor.vendor = "NEUROGENIC SDK";
    descriptor.description = "Bounded shared granular-kernel reference consumer";
    descriptor.category = neurogenic::DeviceCategory::instrument;
    descriptor.factory = neurogenic::DeviceFactoryBoundary::source_factory_reserved;
    descriptor.source_factory = factory;
    descriptor.ports = {0, 0, 2, 2, true, false};
    descriptor.capabilities = neurogenic::DeviceCapability::audio_output |
        neurogenic::DeviceCapability::note_input |
        neurogenic::DeviceCapability::parameters |
        neurogenic::DeviceCapability::assets |
        neurogenic::DeviceCapability::state;
    descriptor.asset_requirements = {"one prepared immutable mono/stereo sample"};
    descriptor.state_supported = true;
    descriptor.parameters = {
        parameter("position", "Position", 0, 1, 0.25F, 0),
        parameter("spray", "Spray", 0, 1, 0.1F, 0),
        parameter("duration-ms", "Duration", 5, 1000, 80, 0, "ms"),
        parameter("density", "Density", 0, 1000, 12, 0, "gr/s"),
        parameter("grain-level", "Grain level", 0, 1, 0.25F, 0),
        parameter("stereo-spread", "Spread", 0, 1, 0.5F, 0),
        parameter("pitch", "Pitch", -48, 48, 0, 1, "st"),
        parameter("pitch-random", "Pitch random", 0, 24, 0, 1, "st"),
        parameter("reverse", "Reverse", 0, 1, 0, 1),
        parameter("output", "Output", 0, 4, 1, 1)};
    return registry.register_device(std::move(descriptor), {}, error);
}
