#include "neurogenic/device/lifecycle.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <type_traits>

namespace neurogenic {
namespace {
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

class ProofInstrument final : public DeviceProcessor {
  public:
    bool prepare(const DevicePrepareSpecification &spec,
                 const DeviceInstanceState &state, std::string &error) override {
        if (spec.audio_outputs != 2 || spec.maximum_block_size == 0) {
            error = "proof instrument requires stereo output"; return false;
        }
        state_ = state;
        gain_ = state.parameters.empty() ? 0.25F : state.parameters[0];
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
            } else if (event.type == DeviceEventType::parameter &&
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
        state = state_; state.parameters = {gain_}; error.clear(); return true;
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
        gain_ = state.parameters.empty() ? 1.0F : state.parameters[0];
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
            if (event.type == DeviceEventType::parameter &&
                event.runtime_parameter == 0)
                gain_ = std::clamp(event.value, 0.0F, 2.0F);
        }
        render(context.output_left.size());
    }
    void reset() noexcept override {}
    void deactivate() noexcept override {}
    bool capture_state(DeviceInstanceState &state,
                       std::string &error) const override {
        state = state_; state.parameters = {gain_}; error.clear(); return true;
    }
  private:
    DeviceInstanceState state_;
    float gain_{1.0F};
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

struct PreparedDeviceGraph::Runtime {
    struct Entry {
        DeviceInstanceState state;
        DeviceCategory category{DeviceCategory::instrument};
        std::unique_ptr<DeviceProcessor> processor;
    };
    DevicePrepareSpecification specification;
    std::vector<Entry> entries;
    std::vector<float> a_left, a_right, b_left, b_right;
    std::array<DeviceEvent, maximum_events_per_block> filtered{};
};

PreparedDeviceGraph::~PreparedDeviceGraph() = default;
PreparedDeviceGraph::PreparedDeviceGraph() = default;

bool PreparedDeviceGraph::prepare(const DeviceGraphConfiguration &configuration,
                                  const DeviceRegistry &registry,
                                  const DevicePrepareSpecification &spec,
                                  std::string &error) {
    if (!spec.maximum_block_size || !spec.maximum_events ||
        spec.maximum_events > maximum_events_per_block ||
        configuration.instances.empty() ||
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
    bool has_source{};
    for (const auto &configuration_entry : configuration.instances) {
        auto prepared_state = configuration_entry.state;
        if (!validate_device_state(prepared_state, error)) return false;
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
            if (!descriptor->source_factory) {
                error = "device has no prepared source factory"; return false;
            }
            entry.processor = descriptor->source_factory();
            if (!entry.processor) { error = "device factory failed"; return false; }
        }
        entry.state = std::move(prepared_state);
        DevicePrepareSpecification instance_spec = spec;
        instance_spec.audio_inputs = has_source ? 2 : 0;
        if (entry.category == DeviceCategory::instrument) {
            if (has_source) { error = "device graph has multiple instruments"; return false; }
            has_source = true;
        } else if (entry.category == DeviceCategory::audio_effect) {
            if (!has_source) { error = "device effect precedes its source"; return false; }
        } else { error = "unsupported device category in graph"; return false; }
        if (!entry.processor->prepare(instance_spec, entry.state, error)) return false;
        candidate->entries.push_back(std::move(entry));
    }
    runtime_ = std::move(candidate); error.clear(); return true;
}

void PreparedDeviceGraph::activate() noexcept {
    if (!runtime_) return;
    for (auto &entry : runtime_->entries) entry.processor->activate();
}

void PreparedDeviceGraph::process(std::span<float> left,
                                  std::span<float> right,
                                  std::span<const DeviceEvent> events,
                                  const DeviceTransportView &transport) noexcept {
    if (!runtime_ || left.size() > runtime_->specification.maximum_block_size ||
        right.size() != left.size()) return;
    auto input_left = std::span<const float>{};
    auto input_right = std::span<const float>{};
    auto output_left = std::span<float>(runtime_->a_left).first(left.size());
    auto output_right = std::span<float>(runtime_->a_right).first(right.size());
    bool use_a{true};
    for (auto &entry : runtime_->entries) {
        std::size_t count{};
        for (const auto &event : events)
            if ((!event.target.value || event.target == entry.state.instance) &&
                count < runtime_->filtered.size())
                runtime_->filtered[count++] = event;
        DeviceProcessContext context{input_left, input_right, output_left,
                                     output_right,
                                     {runtime_->filtered.data(), count},
                                     transport, entry.state.instance,
                                     runtime_->specification.sample_rate};
        if (entry.state.bypass && entry.category == DeviceCategory::audio_effect) {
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
    for (std::size_t frame = 0; frame < left.size(); ++frame) {
        left[frame] += input_left[frame];
        right[frame] += input_right[frame];
    }
}

void PreparedDeviceGraph::reset() noexcept {
    if (runtime_) for (auto &entry : runtime_->entries) entry.processor->reset();
}
void PreparedDeviceGraph::deactivate() noexcept {
    if (runtime_) for (auto &entry : runtime_->entries) entry.processor->deactivate();
}
std::size_t PreparedDeviceGraph::instance_count() const noexcept {
    return runtime_ ? runtime_->entries.size() : 0;
}
bool PreparedDeviceGraph::capture_states(std::vector<DeviceInstanceState> &out,
                                         std::string &error) const {
    if (!runtime_) { error = "device graph is not prepared"; return false; }
    std::vector<DeviceInstanceState> candidate;
    candidate.reserve(runtime_->entries.size());
    for (const auto &entry : runtime_->entries) {
        auto state = entry.state;
        if (!entry.processor->capture_state(state, error)) return false;
        candidate.push_back(std::move(state));
    }
    out = std::move(candidate); error.clear(); return true;
}

bool validate_device_state(const DeviceInstanceState &state, std::string &error) {
    if (state.type.value.empty() || state.type.value.size() > 255 ||
        !state.instance.value ||
        !state.state_format.value || state.parameters.size() > state.maximum_parameters ||
        state.assets.size() > state.maximum_assets ||
        state.opaque.size() > state.maximum_opaque_bytes ||
        state.audio_inputs > 2 || state.audio_outputs > 2 ||
        std::any_of(state.parameters.begin(), state.parameters.end(),
                    [](float value) { return !std::isfinite(value); })) {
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
    append_integer(out, std::uint32_t{0x3153444e});
    append_integer(out, std::uint16_t(state.type.value.size()));
    out.insert(out.end(), state.type.value.begin(), state.type.value.end());
    append_integer(out, state.instance.value);
    append_integer(out, state.implementation_version.major);
    append_integer(out, state.implementation_version.minor);
    append_integer(out, state.implementation_version.patch);
    append_integer(out, state.state_format.value);
    append_integer(out, std::uint16_t(state.parameters.size()));
    for (float value : state.parameters) append_float(out, value);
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
    if (!read_integer(input, cursor, magic) || magic != 0x3153444e ||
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
    candidate.parameters.resize(parameter_count);
    for (auto &value : candidate.parameters)
        if (!read_float(input, cursor, value)) { error = "truncated device parameters"; return false; }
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
    instrument.parameters = {{"gain"}};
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
    effect.parameters = {{"gain"}};
    effect.state_supported = true;
    effect.source_factory = proof_effect_factory;
    effect.state_migration = proof_state_migration;
    (void)registry.register_device(std::move(effect), {}, error);
}

} // namespace neurogenic
