#include "neurogenic/device/registry.hpp"
#include "neurogenic/dsp/effect_chain.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/timeline/model.hpp"
#include <algorithm>
#include <cctype>
#include <limits>
#include <set>

namespace neurogenic {
namespace {
bool valid_identity(std::string_view value) {
    if (value.empty() || value.size() > 127 || value.front() == '.' ||
        value.back() == '.') return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '-' || c == '_';
    });
}
DeviceParameterDescriptor make_parameter(std::string_view id, std::string name,
                                    std::string unit, float minimum,
                                    float maximum, float initial,
                                    DeviceParameterMapping mapping =
                                        DeviceParameterMapping::linear) {
    DeviceParameterDescriptor result;
    result.id.value = id;
    result.name = std::move(name);
    result.short_label = result.name;
    result.unit = std::move(unit);
    result.minimum = minimum;
    result.maximum = maximum;
    result.default_value = initial;
    result.step = (maximum - minimum) / 100.0F;
    result.mapping = mapping;
    result.automatable = true;
    result.modulatable = true;
    result.lockable = true;
    return result;
}

DeviceDescriptor instrument(std::string_view id, std::string name,
                            DeviceCapability extra = DeviceCapability::none) {
    DeviceDescriptor descriptor;
    descriptor.type.value = id;
    descriptor.display_name = std::move(name);
    descriptor.vendor = "NEUROGENIC";
    descriptor.description = "Built-in native device adapted from the legacy processing path";
    descriptor.category = DeviceCategory::instrument;
    descriptor.backend = DeviceBackend::native;
    descriptor.factory = DeviceFactoryBoundary::legacy_adapter;
    descriptor.capabilities = DeviceCapability::audio_output |
                              DeviceCapability::note_input |
                              DeviceCapability::state | extra;
    descriptor.ports = {0, 0, 2, 2, true, false};
    descriptor.state_supported = true;
    return descriptor;
}

DeviceDescriptor effect(EffectProcessorType type, std::string name) {
    DeviceDescriptor descriptor;
    descriptor.type.value = effect_processor_type_id(type);
    descriptor.display_name = std::move(name);
    descriptor.vendor = "NEUROGENIC";
    descriptor.description = "Built-in native effect adapted from NativeEffectRack";
    descriptor.category = DeviceCategory::audio_effect;
    descriptor.backend = DeviceBackend::native;
    descriptor.factory = DeviceFactoryBoundary::source_factory_reserved;
    descriptor.capabilities = DeviceCapability::audio_input |
                              DeviceCapability::audio_output |
                              DeviceCapability::parameters |
                              DeviceCapability::state;
    descriptor.ports = {1, 2, 1, 2, false, false};
    descriptor.state_supported = true;
    for (const auto &parameter : effect_parameter_descriptors(type))
        descriptor.parameters.push_back(make_parameter(
            parameter.stable_id, std::string(parameter.name),
            std::string(parameter.unit),
            parameter.minimum, parameter.maximum, parameter.default_value,
            parameter.stable_id == "cutoff" || parameter.stable_id == "time"
                ? DeviceParameterMapping::logarithmic
                : DeviceParameterMapping::linear));
    descriptor.parameters.push_back(make_parameter(
        "wet", "Wet / Dry", "%", 0.0F, 1.0F, 1.0F));
    switch (type) {
    case EffectProcessorType::gain:
        descriptor.source_factory = &native_gain_device_factory;
        break;
    case EffectProcessorType::stereo_delay:
        descriptor.source_factory = &native_delay_device_factory;
        descriptor.capabilities = descriptor.capabilities |
                                  DeviceCapability::tail;
        descriptor.finite_tail = true;
        break;
    case EffectProcessorType::low_pass_filter:
        descriptor.source_factory = &native_low_pass_device_factory;
        break;
    case EffectProcessorType::saturation:
        descriptor.source_factory = &native_saturation_device_factory;
        break;
    }
    return descriptor;
}
} // namespace

bool DeviceRegistry::register_device(DeviceDescriptor descriptor,
                                     std::vector<DeviceTypeId> aliases,
                                     std::string &error) {
    if (!valid_identity(descriptor.type.value) || descriptor.display_name.empty() ||
        descriptor.vendor.empty() || descriptor.state_format.value == 0 ||
        descriptor.ports.minimum_audio_inputs > descriptor.ports.maximum_audio_inputs ||
        descriptor.ports.minimum_audio_outputs > descriptor.ports.maximum_audio_outputs ||
        descriptor.parameters.size() > maximum_parameters_per_device ||
        descriptor.asset_requirements.size() > maximum_asset_requirements ||
        descriptor.performance_slots.size() > maximum_performance_slots) {
        error = "invalid device descriptor";
        return false;
    }
    if ((descriptor.factory == DeviceFactoryBoundary::source_factory_reserved) !=
        (descriptor.source_factory != nullptr)) {
        error = "device factory boundary and callback disagree";
        return false;
    }
    if (has_capability(descriptor.capabilities, DeviceCapability::audio_input) !=
            (descriptor.ports.maximum_audio_inputs != 0) ||
        has_capability(descriptor.capabilities, DeviceCapability::audio_output) !=
            (descriptor.ports.maximum_audio_outputs != 0) ||
        has_capability(descriptor.capabilities, DeviceCapability::note_input) !=
            descriptor.ports.note_input ||
        has_capability(descriptor.capabilities, DeviceCapability::note_output) !=
            descriptor.ports.note_output ||
        has_capability(descriptor.capabilities, DeviceCapability::parameters) !=
            !descriptor.parameters.empty() ||
        has_capability(descriptor.capabilities, DeviceCapability::state) !=
            descriptor.state_supported) {
        error = "device capability and descriptor inventory disagree";
        return false;
    }
    if (devices_.size() >= maximum_devices) {
        error = "device registry capacity exceeded";
        return false;
    }
    if (devices_.contains(descriptor.type.value) ||
        aliases_.contains(descriptor.type.value)) {
        error = "duplicate or aliased device type identity";
        return false;
    }
    std::set<std::string> parameter_ids;
    for (const auto &parameter : descriptor.parameters)
        if (!valid_identity(parameter.id.value) ||
            !parameter_ids.insert(parameter.id.value).second ||
            !validate_device_parameter_descriptor(parameter, error)) {
            error = "invalid or duplicate device parameter identity";
            return false;
        }
    std::set<std::string> performance_slot_ids;
    std::set<std::uint16_t> performance_slot_indices;
    for (const auto &slot : descriptor.performance_slots)
        if (!valid_identity(slot.id) || slot.label.empty() ||
            !valid_identity(slot.parameter_context) ||
            slot.parameter_prefix.empty() || slot.parameter_prefix.size() > 127 ||
            slot.index >= maximum_performance_slots ||
            std::none_of(descriptor.parameters.begin(),
                         descriptor.parameters.end(), [&](const auto &parameter) {
                             return parameter.page_id == slot.parameter_context &&
                                    parameter.id.value.starts_with(
                                        slot.parameter_prefix);
                         }) ||
            !performance_slot_ids.insert(slot.id).second ||
            !performance_slot_indices.insert(slot.index).second) {
            error = "invalid or duplicate device performance slot";
            return false;
        }
    if (aliases_.size() + aliases.size() > maximum_aliases) {
        error = "device alias capacity exceeded";
        return false;
    }
    std::set<std::string> proposed;
    for (const auto &alias : aliases)
        if (!valid_identity(alias.value) || alias.value == descriptor.type.value ||
            devices_.contains(alias.value) || aliases_.contains(alias.value) ||
            !proposed.insert(alias.value).second) {
            error = "invalid or conflicting device compatibility alias";
            return false;
        }
    const auto canonical = descriptor.type.value;
    devices_.emplace(canonical, std::move(descriptor));
    for (auto &alias : aliases)
        aliases_.emplace(std::move(alias.value), canonical);
    if (revision_ != std::numeric_limits<std::uint64_t>::max()) ++revision_;
    error.clear();
    return true;
}

const DeviceDescriptor *DeviceRegistry::find(const DeviceTypeId &id) const {
    const auto found = devices_.find(id.value);
    return found == devices_.end() ? nullptr : &found->second;
}

const DeviceDescriptor *DeviceRegistry::resolve(std::string_view id) const {
    const auto direct = devices_.find(id);
    if (direct != devices_.end()) return &direct->second;
    const auto alias = aliases_.find(id);
    if (alias == aliases_.end()) return nullptr;
    return &devices_.find(alias->second)->second;
}

DeviceRegistrySnapshot DeviceRegistry::snapshot() const {
    DeviceRegistrySnapshot result;
    result.revision = revision_;
    result.devices.reserve(devices_.size());
    for (const auto &[identity, descriptor] : devices_) {
        (void)identity;
        result.devices.push_back(descriptor);
    }
    return result;
}

bool register_builtin_devices(DeviceRegistry &registry, std::string &error) {
    auto sample = instrument(sample_instrument_id, "Sample Instrument",
                             DeviceCapability::assets |
                                 DeviceCapability::parameters);
    sample.factory = DeviceFactoryBoundary::source_factory_reserved;
    sample.source_factory = &native_sampler_adapter_factory;
    sample.ports = {2, 2, 2, 2, true, false};
    sample.capabilities = sample.capabilities | DeviceCapability::audio_input;
    sample.parameters = {
        make_parameter("gain", "Gain", "x", 0, 2, 1),
        make_parameter("pitch", "Pitch", "st", -48, 48, 0),
        make_parameter("start", "Start", "%", 0, 1, 0),
        make_parameter("end", "End", "%", 0, 1, 1)};
    if (!registry.register_device(std::move(sample), {{"sample.instrument.v1"}}, error))
        return false;
    auto synth = instrument(subtractive_instrument_id, "Subtractive Synthesizer",
                            DeviceCapability::parameters);
    synth.factory = DeviceFactoryBoundary::source_factory_reserved;
    synth.source_factory = &native_subtractive_synth_device_factory;
    synth.parameters = {
        make_parameter("waveform", "Waveform", "", 0, 3, 2),
        make_parameter("attack", "Attack", "s", 0.001F, 5, 0.005F,
                  DeviceParameterMapping::logarithmic),
        make_parameter("decay", "Decay", "s", 0.001F, 5, 0.12F,
                  DeviceParameterMapping::logarithmic),
        make_parameter("sustain", "Sustain", "%", 0, 1, 0.75F),
        make_parameter("release", "Release", "s", 0.001F, 10, 0.25F,
                  DeviceParameterMapping::logarithmic),
        make_parameter("cutoff", "Cutoff", "Hz", 20, 20000, 8000,
                  DeviceParameterMapping::logarithmic),
        make_parameter("resonance", "Resonance", "%", 0, 0.95F, 0.15F),
        make_parameter("pulse-width", "Pulse Width", "%", 0.05F, 0.95F, 0.5F),
        make_parameter("velocity-sensitivity", "Velocity", "%", 0, 1, 1),
        make_parameter("gain", "Gain", "x", 0, 1, 0.25F),
        make_parameter("filter-enabled", "Filter", "", 0, 1, 1),
        make_parameter("pitch", "Pitch", "st", -24, 24, 0)};
    synth.parameters[0].kind = DeviceParameterKind::enumeration;
    synth.parameters[0].step = 1;
    synth.parameters[0].enumeration_labels = {"Sine", "Triangle", "Saw", "Pulse"};
    synth.parameters[10].kind = DeviceParameterKind::boolean;
    synth.parameters[10].step = 1;
    for (std::size_t index = 0; index < synth.parameters.size(); ++index) {
        auto &parameter = synth.parameters[index];
        if (index == 0 || index == 7 || index == 11) {
            parameter.group = "Oscillator";
            parameter.group_id = "oscillator";
            parameter.preferred_page = 0;
        } else if (index == 5 || index == 6 || index == 10) {
            parameter.group = "Filter";
            parameter.group_id = "filter";
            parameter.preferred_page = 1;
        } else if (index >= 1 && index <= 4) {
            parameter.group = "Amplitude Envelope";
            parameter.group_id = "amplitude-envelope";
            parameter.preferred_page = 2;
        } else {
            parameter.group = "Output";
            parameter.group_id = "output";
            parameter.preferred_page = 3;
        }
        parameter.page_id = parameter.group_id;
        parameter.preferred_order = static_cast<std::uint16_t>(index);
    }
    if (!registry.register_device(std::move(synth), {{"native.subtractive.v1"}}, error))
        return false;
    DeviceDescriptor granular = instrument("synth.granular.v1",
        "Dual-cloud Granular Synthesizer",
        DeviceCapability::parameters | DeviceCapability::assets);
    granular.description = "Production dual-cloud native granular instrument";
    granular.factory = DeviceFactoryBoundary::source_factory_reserved;
    granular.source_factory = &native_granular_synth_device_factory;
    granular.implementation_version = {1, 1, 0};
    granular.state_format = {2};
    granular.asset_requirements = {"cloud-a.sample", "cloud-b.sample"};
    const auto add = [&](std::string id, std::string name, std::string unit,
                         float minimum, float maximum, float initial,
                         std::string group, std::uint16_t page,
                         DeviceParameterKind kind = DeviceParameterKind::continuous,
                         DeviceParameterMapping mapping = DeviceParameterMapping::linear,
                         std::vector<std::string> labels = {}) {
        auto parameter = make_parameter(id, std::move(name), std::move(unit),
                                        minimum, maximum, initial, mapping);
        parameter.kind = kind;
        parameter.step = kind == DeviceParameterKind::continuous
                             ? (maximum - minimum) / 200.0F : 1.0F;
        parameter.enumeration_labels = std::move(labels);
        parameter.group = group;
        parameter.group_id = group;
        parameter.page_id = group;
        parameter.preferred_page = page;
        parameter.preferred_order = static_cast<std::uint16_t>(granular.parameters.size());
        granular.parameters.push_back(std::move(parameter));
    };
    add("continuous", "Continuous", "", 0, 1, 0, "overview", 0,
        DeviceParameterKind::boolean);
    add("polyphony", "Polyphony", "voices", 1, 15, 8, "overview", 0,
        DeviceParameterKind::integer);
    add("grain-budget", "Grain Budget", "grains", 1, 256, 64, "overview", 0,
        DeviceParameterKind::integer);
    add("attack", "Attack", "s", 0.001F, 5, 0.02F, "overview", 0,
        DeviceParameterKind::continuous, DeviceParameterMapping::logarithmic);
    add("release", "Release", "s", 0.005F, 10, 0.5F, "overview", 0,
        DeviceParameterKind::continuous, DeviceParameterMapping::logarithmic);
    add("cutoff", "Cutoff", "Hz", 20, 20000, 18000, "overview", 0,
        DeviceParameterKind::continuous, DeviceParameterMapping::logarithmic);
    add("resonance", "Resonance", "%", 0, 0.95F, 0.1F, "overview", 0);
    add("drive", "Drive", "%", 0, 1, 0, "overview", 0);
    add("output", "Output", "x", 0, 2, 0.7F, "overview", 0);
    add("cloud-balance", "Cloud Balance", "%", -1, 1, 0, "overview", 0);
    for (std::size_t cloud = 0; cloud < 2; ++cloud) {
        const auto prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
        const auto label = cloud == 0 ? "cloud-a" : "cloud-b";
        const auto source_page = static_cast<std::uint16_t>(1 + cloud * 2);
        const auto grain_page = static_cast<std::uint16_t>(2 + cloud * 2);
        add(prefix + std::string("enabled"), "Enabled", "", 0, 1, 1,
            label + std::string("-source"), source_page, DeviceParameterKind::boolean);
        add(prefix + std::string("level"), "Level", "x", 0, 2, 1,
            label + std::string("-source"), source_page);
        add(prefix + std::string("root-note"), "Root Note", "MIDI", 0, 127, 60,
            label + std::string("-source"), source_page, DeviceParameterKind::integer);
        add(prefix + std::string("region-start"), "Region Start", "%", 0, 1, 0,
            label + std::string("-source"), source_page);
        add(prefix + std::string("region-end"), "Region End", "%", 0, 1, 1,
            label + std::string("-source"), source_page);
        add(prefix + std::string("position"), "Position", "%", 0, 1, 0.5F,
            label + std::string("-source"), source_page);
        add(prefix + std::string("freeze"), "Freeze", "", 0, 1, 0,
            label + std::string("-source"), source_page, DeviceParameterKind::boolean);
        add(prefix + std::string("scan-speed"), "Scan Speed", "regions/s", -4, 4, 0,
            label + std::string("-source"), source_page);
        add(prefix + std::string("spray"), "Position Spray", "%", 0, 1, 0.1F,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("duration"), "Duration", "ms", 5, 1000, 80,
            label + std::string("-grain"), grain_page,
            DeviceParameterKind::continuous, DeviceParameterMapping::logarithmic);
        add(prefix + std::string("density"), "Density", "grains/s", 0, 1000, 12,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("timing-variation"), "Timing Variation", "%", 0, 1, 0,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("duration-variation"), "Duration Variation", "%", 0, 1, 0,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("pitch"), "Pitch", "st", -48, 48, 0,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("pitch-variation"), "Pitch Variation", "st", 0, 24, 0,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("reverse"), "Reverse Probability", "%", 0, 1, 0,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("stereo-width"), "Stereo Width", "%", 0, 1, 0.5F,
            label + std::string("-grain"), grain_page);
        add(prefix + std::string("window"), "Window", "", 0, 3, 0,
            label + std::string("-grain"), grain_page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear, {"Hann", "Triangle", "Tukey", "Rectangular"});
        add(prefix + std::string("interpolation"), "Interpolation", "", 0, 1, 1,
            label + std::string("-grain"), grain_page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear, {"Linear", "Cubic"});
        add(prefix + std::string("boundary"), "Boundary", "", 0, 2, 1,
            label + std::string("-grain"), grain_page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear, {"Stop", "Wrap", "Clamp"});
    }
    // Appended identities preserve the runtime indices of every 1.0
    // descriptor and therefore keep automation/state compatibility.
    add("decay", "Decay", "s", 0.001F, 5, 0.15F, "voice-envelope", 5,
        DeviceParameterKind::continuous, DeviceParameterMapping::logarithmic);
    add("sustain", "Sustain", "%", 0, 1, 0.8F, "voice-envelope", 5);
    add("velocity-response", "Velocity", "%", 0, 1, 1, "voice-envelope", 5);
    for (std::size_t cloud = 0; cloud < 2; ++cloud) {
        const auto prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
        const auto group = cloud == 0 ? "cloud-a-texture" : "cloud-b-texture";
        const auto page = static_cast<std::uint16_t>(6 + cloud);
        add(prefix + std::string("seed"), "Random Seed", "", 1, 65535,
            cloud == 0 ? 104 : 105, group, page, DeviceParameterKind::integer);
        add(prefix + std::string("gain-variation"), "Gain Variation", "%", 0, 1,
            0, group, page);
        add(prefix + std::string("pan-variation"), "Pan Variation", "%", 0, 1,
            0.5F, group, page);
        add(prefix + std::string("pitch-mode"), "Pitch Mode", "", 0, 3, 0,
            group, page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear,
            {"Continuous", "Chromatic", "Major Scale", "Octaves"});
        add(prefix + std::string("schedule"), "Schedule", "", 0, 1, 0,
            group, page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear, {"Periodic", "Randomized"});
        add(prefix + std::string("density-sync"), "Density Sync", "", 0, 6, 0,
            group, page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear,
            {"Free", "1/4", "1/8", "1/8 D", "1/8 T", "1/16", "1/16 T"});
        add(prefix + std::string("traversal-sync"), "Traversal Sync", "", 0, 6, 0,
            group, page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear,
            {"Free", "1 bar", "2 bars", "4 bars", "1/2", "1/4", "1/8"});
    }
    for (std::size_t cloud = 0; cloud < 2; ++cloud) {
        const auto prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
        const auto group = cloud == 0 ? "cloud-a-texture" : "cloud-b-texture";
        const auto page = static_cast<std::uint16_t>(6 + cloud);
        add(prefix + std::string("scale"), "Scale", "", 0, 2, 0,
            group, page, DeviceParameterKind::enumeration,
            DeviceParameterMapping::linear,
            {"Major", "Natural Minor", "Pentatonic"});
    }
    if (!registry.register_device(std::move(granular), {}, error)) return false;
    DeviceDescriptor granular_effect;
    granular_effect.type.value = "fx.granular.v1";
    granular_effect.display_name = "Dual-cloud Granular Effect";
    granular_effect.vendor = "NEUROGENIC";
    granular_effect.description =
        "Bounded stereo live-history granular insert effect";
    granular_effect.category = DeviceCategory::audio_effect;
    granular_effect.backend = DeviceBackend::native;
    granular_effect.factory = DeviceFactoryBoundary::source_factory_reserved;
    granular_effect.source_factory = &native_granular_effect_device_factory;
    granular_effect.implementation_version = {1, 0, 0};
    granular_effect.state_format = {1};
    granular_effect.capabilities = DeviceCapability::audio_input |
        DeviceCapability::audio_output | DeviceCapability::parameters |
        DeviceCapability::state | DeviceCapability::tail;
    granular_effect.ports = {1, 2, 2, 2, false, false};
    granular_effect.state_supported = true;
    const auto add_effect = [&](std::string id, std::string name,
                                std::string unit, float minimum, float maximum,
                                float initial, std::string group,
                                std::uint16_t page,
                                DeviceParameterKind kind =
                                    DeviceParameterKind::continuous,
                                DeviceParameterMapping mapping =
                                    DeviceParameterMapping::linear,
                                std::vector<std::string> labels = {}) {
        auto parameter = make_parameter(id, std::move(name), std::move(unit),
                                        minimum, maximum, initial, mapping);
        parameter.kind = kind;
        parameter.step = kind == DeviceParameterKind::continuous
            ? (maximum - minimum) / 200.0F : 1.0F;
        parameter.enumeration_labels = std::move(labels);
        parameter.group = group;
        parameter.group_id = group;
        parameter.page_id = group;
        parameter.preferred_page = page;
        parameter.preferred_order = static_cast<std::uint16_t>(
            granular_effect.parameters.size());
        granular_effect.parameters.push_back(std::move(parameter));
    };
    add_effect("wet", "Dry / Wet", "%", 0, 1, 0.5F, "overview", 0);
    add_effect("freeze", "Freeze", "", 0, 1, 0, "overview", 0,
               DeviceParameterKind::boolean);
    add_effect("history-length", "History", "s", 0.25F, 8, 4,
               "overview", 0, DeviceParameterKind::continuous,
               DeviceParameterMapping::logarithmic);
    add_effect("grain-budget", "Grain Budget", "grains", 1, 256, 64,
               "overview", 0, DeviceParameterKind::integer);
    add_effect("cloud-balance", "Cloud Balance", "%", -1, 1, 0,
               "overview", 0);
    add_effect("feedback", "Feedback", "%", 0, 0.85F, 0,
               "feedback-tone", 7);
    add_effect("cutoff", "Cutoff", "Hz", 20, 20000, 18000,
               "feedback-tone", 7, DeviceParameterKind::continuous,
               DeviceParameterMapping::logarithmic);
    add_effect("resonance", "Resonance", "%", 0, 0.95F, 0.1F,
               "feedback-tone", 7);
    add_effect("drive", "Drive", "%", 0, 1, 0, "feedback-tone", 7);
    add_effect("output", "Output", "x", 0, 2, 0.8F,
               "feedback-tone", 7);
    for (std::size_t cloud = 0; cloud < 2; ++cloud) {
        const auto prefix = cloud == 0 ? "cloud-a-" : "cloud-b-";
        const auto source = cloud == 0 ? "cloud-a-source" : "cloud-b-source";
        const auto grain = cloud == 0 ? "cloud-a-grain" : "cloud-b-grain";
        const auto texture = cloud == 0 ? "cloud-a-texture" : "cloud-b-texture";
        const auto source_page = static_cast<std::uint16_t>(1 + cloud * 3);
        const auto grain_page = static_cast<std::uint16_t>(2 + cloud * 3);
        const auto texture_page = static_cast<std::uint16_t>(3 + cloud * 3);
        add_effect(prefix + std::string("enabled"), "Enabled", "", 0, 1, 1,
                   source, source_page, DeviceParameterKind::boolean);
        add_effect(prefix + std::string("level"), "Level", "x", 0, 2, 1,
                   source, source_page);
        add_effect(prefix + std::string("position"), "Behind Head", "%", 0, 1,
                   0.2F, source, source_page);
        add_effect(prefix + std::string("scan-speed"), "Traversal", "regions/s",
                   -4, 4, 0, source, source_page);
        add_effect(prefix + std::string("spray"), "Position Spray", "%", 0, 1,
                   0.08F, grain, grain_page);
        add_effect(prefix + std::string("duration"), "Duration", "ms", 5, 1000,
                   100, grain, grain_page, DeviceParameterKind::continuous,
                   DeviceParameterMapping::logarithmic);
        add_effect(prefix + std::string("duration-variation"),
                   "Duration Variation", "%", 0, 1, 0, grain, grain_page);
        add_effect(prefix + std::string("density"), "Density", "grains/s", 0,
                   1000, 12, grain, grain_page);
        add_effect(prefix + std::string("timing-variation"),
                   "Timing Variation", "%", 0, 1, 0, grain, grain_page);
        add_effect(prefix + std::string("pitch"), "Pitch", "st", -48, 48, 0,
                   grain, grain_page);
        add_effect(prefix + std::string("pitch-variation"), "Pitch Variation",
                   "st", 0, 24, 0, grain, grain_page);
        add_effect(prefix + std::string("reverse"), "Reverse Probability", "%",
                   0, 1, 0, grain, grain_page);
        add_effect(prefix + std::string("stereo-width"), "Stereo Width", "%",
                   0, 1, 0.5F, texture, texture_page);
        add_effect(prefix + std::string("pan-variation"), "Pan Variation", "%",
                   0, 1, 0.35F, texture, texture_page);
        add_effect(prefix + std::string("gain-variation"), "Gain Variation", "%",
                   0, 1, 0, texture, texture_page);
        add_effect(prefix + std::string("window"), "Window", "", 0, 3, 0,
                   texture, texture_page, DeviceParameterKind::enumeration,
                   DeviceParameterMapping::linear,
                   {"Hann", "Triangle", "Tukey", "Rectangular"});
        add_effect(prefix + std::string("interpolation"), "Interpolation", "",
                   0, 1, 1, texture, texture_page,
                   DeviceParameterKind::enumeration,
                   DeviceParameterMapping::linear, {"Linear", "Cubic"});
        add_effect(prefix + std::string("seed"), "Random Seed", "", 1, 65535,
                   cloud == 0 ? 104 : 105, texture, texture_page,
                   DeviceParameterKind::integer);
        add_effect(prefix + std::string("schedule"), "Schedule", "", 0, 1, 0,
                   texture, texture_page, DeviceParameterKind::enumeration,
                   DeviceParameterMapping::linear, {"Periodic", "Randomized"});
        add_effect(prefix + std::string("density-sync"), "Density Sync", "", 0,
                   6, 0, texture, texture_page, DeviceParameterKind::enumeration,
                   DeviceParameterMapping::linear,
                   {"Free", "1/4", "1/8", "1/8 D", "1/8 T", "1/16", "1/16 T"});
        add_effect(prefix + std::string("pitch-mode"), "Pitch Mode", "", 0, 3,
                   0, texture, texture_page, DeviceParameterKind::enumeration,
                   DeviceParameterMapping::linear,
                   {"Continuous", "Chromatic", "Scale", "Octaves"});
        add_effect(prefix + std::string("scale"), "Scale", "", 0, 2, 0,
                   texture, texture_page, DeviceParameterKind::enumeration,
                   DeviceParameterMapping::linear,
                   {"Major", "Natural Minor", "Pentatonic"});
    }
    if (!registry.register_device(std::move(granular_effect), {}, error))
        return false;
    DeviceDescriptor drone = instrument(
        "synth.drone.v1", "Drone and Texture Synthesizer",
        DeviceCapability::parameters);
    drone.description =
        "Three-oscillator nonlinear drone and resonator instrument";
    drone.factory = DeviceFactoryBoundary::source_factory_reserved;
    drone.source_factory = &native_drone_synth_device_factory;
    drone.implementation_version = {1, 0, 0};
    drone.state_format = {1};
    const auto add_drone = [&](std::string id, std::string name,
                               std::string unit, float minimum, float maximum,
                               float initial, std::string group,
                               std::uint16_t page,
                               DeviceParameterKind kind =
                                   DeviceParameterKind::continuous,
                               DeviceParameterMapping mapping =
                                   DeviceParameterMapping::linear,
                               std::vector<std::string> labels = {}) {
        auto parameter = make_parameter(id, std::move(name), std::move(unit),
                                        minimum, maximum, initial, mapping);
        parameter.kind = kind;
        parameter.step = kind == DeviceParameterKind::continuous
            ? (maximum - minimum) / 200.0F : 1.0F;
        parameter.enumeration_labels = std::move(labels);
        parameter.group = group;
        parameter.group_id = group;
        parameter.page_id = group;
        parameter.preferred_page = page;
        parameter.preferred_order = static_cast<std::uint16_t>(
            drone.parameters.size());
        drone.parameters.push_back(std::move(parameter));
    };
    // The first eight stable identities are the musician-facing Overview.
    add_drone("pitch", "Pitch", "st", -36, 36, 0, "overview", 0);
    add_drone("structure", "Structure", "%", 0, 1, 0.35F, "overview", 0);
    add_drone("interaction", "Interaction", "%", 0, 1, 0.25F, "overview", 0);
    add_drone("fold", "Fold", "%", 0, 1, 0.2F, "overview", 0);
    add_drone("resonance", "Resonance", "%", 0, 1, 0.35F, "overview", 0);
    add_drone("motion", "Motion", "%", 0, 1, 0.25F, "overview", 0);
    add_drone("space", "Space", "%", 0, 1, 0.6F, "overview", 0);
    add_drone("intensity", "Intensity", "%", 0, 1, 0.35F, "overview", 0);
    add_drone("continuous", "Continuous", "", 0, 1, 0, "voice", 1,
              DeviceParameterKind::boolean);
    add_drone("continuous-note", "Continuous Note", "MIDI", 0, 127, 36,
              "voice", 1, DeviceParameterKind::integer);
    add_drone("polyphony", "Polyphony", "voices", 1, 8, 4, "voice", 1,
              DeviceParameterKind::integer);
    add_drone("attack", "Attack", "s", 0.002F, 20, 0.08F, "voice", 1,
              DeviceParameterKind::continuous,
              DeviceParameterMapping::logarithmic);
    add_drone("decay", "Decay", "s", 0.002F, 20, 0.5F, "voice", 1,
              DeviceParameterKind::continuous,
              DeviceParameterMapping::logarithmic);
    add_drone("sustain", "Sustain", "%", 0, 1, 0.8F, "voice", 1);
    add_drone("release", "Release", "s", 0.005F, 30, 2.5F, "voice", 1,
              DeviceParameterKind::continuous,
              DeviceParameterMapping::logarithmic);
    add_drone("velocity", "Velocity", "%", 0, 1, 0.7F, "voice", 1);
    add_drone("osc-a-shape", "Osc A Shape", "%", 0, 1, 0.15F,
              "oscillators", 2);
    add_drone("osc-a-level", "Osc A Level", "x", 0, 1, 0.75F,
              "oscillators", 2);
    add_drone("osc-b-ratio", "Osc B Ratio", "x", 0.125F, 8, 1.5F,
              "oscillators", 2);
    add_drone("osc-b-detune", "Osc B Detune", "cent", -100, 100, 7,
              "oscillators", 2);
    add_drone("osc-b-shape", "Osc B Shape", "%", 0, 1, 0.45F,
              "oscillators", 2);
    add_drone("osc-b-level", "Osc B Level", "x", 0, 1, 0.55F,
              "oscillators", 2);
    add_drone("osc-c-ratio", "Osc C Ratio", "x", 0.0625F, 8, 0.5F,
              "oscillators", 2);
    add_drone("osc-c-shape", "Osc C Shape", "%", 0, 1, 0,
              "oscillators", 2);
    add_drone("osc-c-level", "Osc C Level", "x", 0, 1, 0.35F,
              "oscillators", 2);
    add_drone("phase-mod", "Phase Mod", "%", 0, 1, 0.2F,
              "interaction", 3);
    add_drone("ring-mod", "Ring Mod", "%", 0, 1, 0.15F,
              "interaction", 3);
    add_drone("coupling", "Coupling", "%", 0, 1, 0.15F,
              "interaction", 3);
    add_drone("feedback", "Feedback", "%", 0, 0.85F, 0.1F,
              "interaction", 3);
    add_drone("drive", "Drive", "dB", 0, 30, 6, "shaping", 4);
    add_drone("resonator-tune", "Resonator Tune", "st", -24, 24, 0,
              "resonators", 5);
    add_drone("resonator-spread", "Resonator Spread", "%", 0, 1, 0.35F,
              "resonators", 5);
    add_drone("resonator-decay", "Resonator Decay", "%", 0, 1, 0.65F,
              "resonators", 5);
    add_drone("resonator-mix", "Resonator Mix", "%", 0, 1, 0.45F,
              "resonators", 5);
    add_drone("motion-rate", "Motion Rate", "Hz", 0.005F, 20, 0.08F,
              "modulation", 6, DeviceParameterKind::continuous,
              DeviceParameterMapping::logarithmic);
    add_drone("random-depth", "Random Motion", "%", 0, 1, 0.25F,
              "modulation", 6);
    add_drone("seed", "Random Seed", "", 1, 65535, 104, "modulation", 6,
              DeviceParameterKind::integer);
    add_drone("stereo-rate", "Stereo Rate", "Hz", 0.005F, 5, 0.05F,
              "stereo-output", 7, DeviceParameterKind::continuous,
              DeviceParameterMapping::logarithmic);
    add_drone("width", "Width", "%", 0, 1, 0.75F,
              "stereo-output", 7);
    add_drone("output", "Output", "x", 0, 1.5F, 0.5F,
              "stereo-output", 7);
    if (!registry.register_device(std::move(drone), {}, error)) return false;
    DeviceDescriptor drums = instrument(
        "synth.drums.v1", "Multi-engine Drum Synthesizer",
        DeviceCapability::parameters);
    drums.description =
        "Sixteen-slot synthesized percussion kit with eight engine types";
    drums.factory = DeviceFactoryBoundary::source_factory_reserved;
    drums.source_factory = &native_drum_synth_device_factory;
    drums.implementation_version = {1, 0, 0};
    drums.state_format = {1};
    constexpr std::array<float, 16> default_engines{
        0, 1, 2, 2, 3, 4, 4, 4, 5, 6, 7, 5, 6, 4, 2, 3};
    constexpr std::array<std::string_view, 14> slot_ids{
        "engine", "note", "tune", "decay", "body", "tone", "transient",
        "texture", "pan", "level", "mute", "choke", "velocity", "gate"};
    constexpr std::array<std::string_view, 14> slot_names{
        "Engine", "MIDI Note", "Tune", "Decay", "Body", "Tone",
        "Transient", "Texture", "Pan", "Level", "Mute", "Choke Group",
        "Velocity", "Gate"};
    for (std::size_t slot = 0; slot < 16; ++slot) {
        auto prefix = std::string("slot-");
        if (slot + 1 < 10) prefix += '0';
        prefix += std::to_string(slot + 1);
        prefix += '-';
        const auto slot_identity = std::string("slot-") +
            std::to_string(slot + 1);
        const auto overview_context = slot_identity + "-overview";
        drums.performance_slots.push_back({slot_identity,
            "Drum " + std::to_string(slot + 1), overview_context, prefix,
            static_cast<std::uint16_t>(slot)});
        constexpr std::array<std::uint16_t, 14> contextual_order{
            8, 9, 0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13};
        for (std::size_t parameter_index = 0; parameter_index < slot_ids.size();
             ++parameter_index) {
            float minimum{}, maximum{1}, initial{};
            std::string unit;
            auto kind = DeviceParameterKind::continuous;
            std::vector<std::string> labels;
            switch (parameter_index) {
            case 0:
                maximum = 7; initial = default_engines[slot];
                kind = DeviceParameterKind::enumeration;
                labels = {"Kick", "Snare", "Hi-hat", "Clap", "Tom",
                          "Metal/FM", "Noise", "Impulse"};
                break;
            case 1:
                maximum = 127; initial = 36.0F + static_cast<float>(slot);
                unit = "MIDI"; kind = DeviceParameterKind::integer; break;
            case 2:
                minimum = -36; maximum = 36; unit = "st"; break;
            case 3:
                minimum = .01F; maximum = 8; initial = slot == 3 ? .8F : .35F;
                unit = "s"; break;
            case 4: initial = .6F; break;
            case 5: initial = .5F; break;
            case 6: initial = .45F; break;
            case 7: initial = .35F; break;
            case 8:
                minimum = -1; maximum = 1;
                initial = (static_cast<float>(slot % 4) - 1.5F) * .12F;
                unit = "pan"; break;
            case 9: initial = .8F; unit = "x"; break;
            case 10:
                kind = DeviceParameterKind::boolean; break;
            case 11:
                maximum = 8; initial = (slot == 2 || slot == 3 || slot == 14)
                    ? 1.0F : 0.0F;
                kind = DeviceParameterKind::integer; break;
            case 12: initial = 1.0F; break;
            case 13:
                kind = DeviceParameterKind::boolean; break;
            }
            auto parameter = make_parameter(
                prefix + std::string(slot_ids[parameter_index]),
                std::string(slot_names[parameter_index]), std::move(unit),
                minimum, maximum, initial,
                parameter_index == 3 ? DeviceParameterMapping::logarithmic
                                     : DeviceParameterMapping::linear);
            parameter.kind = kind;
            parameter.step = kind == DeviceParameterKind::continuous
                ? (maximum - minimum) / 200.0F : 1.0F;
            parameter.enumeration_labels = std::move(labels);
            const auto overview = parameter_index >= 2 && parameter_index <= 9;
            parameter.group = "Drum " + std::to_string(slot + 1) +
                (overview ? " Overview" : " Setup");
            parameter.group_id = overview ? overview_context
                                          : slot_identity + "-setup";
            parameter.page_id = parameter.group_id;
            parameter.preferred_page = static_cast<std::uint16_t>(slot * 2 +
                                                                  !overview);
            parameter.preferred_order = contextual_order[parameter_index];
            drums.parameters.push_back(std::move(parameter));
        }
    }
    if (!registry.register_device(std::move(drums), {}, error)) return false;
    for (const auto [type, name] : {
             std::pair{EffectProcessorType::gain, "Gain"},
             std::pair{EffectProcessorType::stereo_delay, "Stereo Delay"},
             std::pair{EffectProcessorType::low_pass_filter, "Low-pass Filter"},
             std::pair{EffectProcessorType::saturation, "Saturation"}})
        if (!registry.register_device(effect(type, name), {}, error)) return false;
    error.clear();
    return true;
}

} // namespace neurogenic
