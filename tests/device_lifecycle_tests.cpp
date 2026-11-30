#include "neurogenic/audio/engine.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/dsp/effect_chain.hpp"
#include "neurogenic/project/project.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <filesystem>

using namespace neurogenic;
namespace {
void require(bool condition, const std::string &message) {
    if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
Timeline timeline() { return {}; }
MixerConfiguration mixer(std::uint64_t revision) {
    MixerConfiguration value; value.revision = revision; return value;
}
DeviceInstanceState state(std::string_view type, std::uint64_t instance,
                          float parameter) {
    DeviceInstanceState result;
    result.type.value = type; result.instance.value = instance;
    result.implementation_version = {1, 0, 0};
    result.state_format.value = 1; result.parameters = {parameter};
    return result;
}
MusicalEvent note(EventId id, MusicalTick tick, std::uint8_t pitch,
                  float velocity, MusicalTick duration) {
    MusicalEvent value;
    value.id = id;
    value.tick = tick;
    value.pitch = pitch;
    value.velocity = velocity;
    value.duration = duration;
    return value;
}
}

int main() {
    DeviceRegistry registry;
    std::string error;
    register_proof_device_factories(registry, error);
    require(register_builtin_devices(registry, error), error);
    require(error.empty() && registry.resolve(proof_instrument_type) &&
                registry.resolve(proof_effect_type),
            "proof factories were not discoverable");

    // The legacy rack is the immutable Task-101D reference oracle.  Each
    // production source factory must remain sample-equivalent before the old
    // runtime path can be retired.
    for (const auto type : {EffectProcessorType::gain,
                            EffectProcessorType::low_pass_filter,
                            EffectProcessorType::saturation,
                            EffectProcessorType::stereo_delay}) {
        EffectRackConfiguration legacy_configuration;
        legacy_configuration.instance_count = 1;
        auto &legacy_instance = legacy_configuration.instances[0];
        legacy_instance.id = 700 + static_cast<unsigned>(type);
        legacy_instance.type = type;
        legacy_instance.wet = 0.625F;
        const auto legacy_descriptors = effect_parameter_descriptors(type);
        legacy_instance.parameter_count = legacy_descriptors.size();
        for (std::size_t index = 0; index < legacy_descriptors.size(); ++index) {
            legacy_instance.parameters[index].id = legacy_descriptors[index].id;
            legacy_instance.parameters[index].value =
                legacy_descriptors[index].minimum +
                (legacy_descriptors[index].maximum -
                 legacy_descriptors[index].minimum) * 0.37F;
        }
        legacy_configuration.tracks[0].instances[0] = legacy_instance.id;
        legacy_configuration.tracks[0].count = 1;
        NativeEffectRack legacy(48000);
        legacy.activate(legacy_configuration);

        DeviceGraphConfiguration native_configuration;
        DeviceInstanceConfiguration native;
        native.category = DeviceCategory::audio_effect;
        native.track = 91;
        native.state.type.value = effect_processor_type_id(type);
        native.state.instance.value = 800 + static_cast<unsigned>(type);
        native.state.implementation_version = {1, 0, 0};
        native.state.state_format.value = 1;
        native.state.audio_inputs = native.state.audio_outputs = 2;
        for (std::size_t index = 0; index < legacy_descriptors.size(); ++index)
            native.state.parameter_values.push_back(
                {{std::string(legacy_descriptors[index].stable_id)},
                 legacy_instance.parameters[index].value});
        native.state.parameter_values.push_back({{"wet"}, legacy_instance.wet});
        native_configuration.instances.push_back(std::move(native));
        PreparedDeviceGraph common;
        DevicePrepareSpecification native_spec;
        native_spec.maximum_block_size = 64;
        require(common.prepare(native_configuration, registry, native_spec, error),
                "production native factory preparation failed: " + error);
        common.activate();
        Mixer common_mixer;
        MixerConfiguration common_mixer_configuration;
        common_mixer_configuration.revision = 1;
        common_mixer_configuration.track_count = 1;
        common_mixer_configuration.tracks[0].track = 91;
        require(common_mixer.prepare(common_mixer_configuration, error), error);
        common_mixer.activate_prepared(common_mixer_configuration);
        for (const auto frames : {std::size_t{1}, std::size_t{7},
                                  std::size_t{31}, std::size_t{64}}) {
            std::array<float, 64> legacy_left{}, legacy_right{};
            std::array<float, 64> ignored_left{}, ignored_right{};
            common_mixer.begin_prepared_block(frames);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const auto input = frame == 0 ? 0.75F
                    : std::sin(static_cast<float>(frame) * 0.17F) * 0.3F;
                legacy_left[frame] = input;
                legacy_right[frame] = -input * 0.5F;
                require(common_mixer.add_track(91, frame, legacy_left[frame],
                                               legacy_right[frame]),
                        "native factory reference input was rejected");
            }
            legacy.process(legacy_configuration.tracks[0],
                           {legacy_left.data(), frames},
                           {legacy_right.data(), frames});
            common.process({ignored_left.data(), frames},
                           {ignored_right.data(), frames}, {}, {}, &common_mixer);
            const auto common_left = common_mixer.track_left(0);
            const auto common_right = common_mixer.track_right(0);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                if (std::fabs(common_left[frame] - legacy_left[frame]) >= 1e-6F ||
                    std::fabs(common_right[frame] - legacy_right[frame]) >= 1e-6F)
                    std::cerr << "native effect type " << static_cast<int>(type)
                              << " block " << frames << " frame " << frame
                              << " common=" << common_left[frame] << ','
                              << common_right[frame] << " legacy="
                              << legacy_left[frame] << ',' << legacy_right[frame]
                              << '\n';
                require(std::fabs(common_left[frame] - legacy_left[frame]) < 1e-6F &&
                            std::fabs(common_right[frame] - legacy_right[frame]) < 1e-6F,
                        "production native factory diverged from legacy PCM");
            }
        }
        common.reset();
        common.deactivate();
    }

    DeviceGraphConfiguration routed_effects;
    for (std::size_t index = 0; index < 4; ++index) {
        DeviceInstanceConfiguration effect;
        effect.category = DeviceCategory::audio_effect;
        effect.routing_scope = static_cast<DeviceRoutingScope>(index);
        effect.routing.value = index == 0 ? 44 : index == 1 ? 77 :
                               index == 2 ? 1 : 0;
        effect.track = index == 0 ? 44 : 0;
        effect.state.type.value = effect_processor_type_id(EffectProcessorType::gain);
        effect.state.instance.value = 900 + index;
        effect.state.implementation_version = {1, 0, 0};
        effect.state.state_format.value = 1;
        effect.state.audio_inputs = effect.state.audio_outputs = 2;
        effect.state.parameter_values = {{{"gain"}, 2.0F}, {{"wet"}, 1.0F}};
        routed_effects.instances.push_back(std::move(effect));
    }
    PreparedDeviceGraph routed_graph;
    DevicePrepareSpecification routed_spec;
    require(routed_graph.prepare(routed_effects, registry, routed_spec, error), error);
    routed_graph.activate();
    for (std::size_t index = 0; index < 4; ++index) {
        std::array<float, 4> routed_left{0.25F, 0.25F, 0.25F, 0.25F};
        std::array<float, 4> routed_right = routed_left;
        const auto scope = static_cast<DeviceRoutingScope>(index);
        const DeviceRoutingId routing{index == 0 ? 44U : index == 1 ? 77U :
                                      index == 2 ? 1U : 0U};
        routed_graph.process_effects(scope, routing, routed_left, routed_right,
                                     {}, {});
        require(std::all_of(routed_left.begin(), routed_left.end(),
                            [](float sample) {
                                return std::fabs(sample - 0.5F) < 1e-6F;
                            }),
                "stable routed production effect scope was not processed");
    }
    routed_graph.deactivate();

    DeviceGraphConfiguration duplicate;
    duplicate.instances = {
        {state(proof_instrument_type, 77, 0.25F), true,
         DeviceCategory::instrument},
        {state(proof_effect_type, 77, 1.0F), true,
         DeviceCategory::audio_effect}};
    PreparedDeviceGraph duplicate_graph;
    DevicePrepareSpecification duplicate_spec;
    require(!duplicate_graph.prepare(duplicate, registry, duplicate_spec, error),
            "duplicate prepared instance identity was accepted");

    DeviceGraphConfiguration configuration;
    configuration.instances = {
        {state(proof_instrument_type, 101, 0.25F), true,
         DeviceCategory::instrument},
        {state(proof_effect_type, 102, 2.0F), true,
         DeviceCategory::audio_effect}};
    AudioEngine engine;
    std::uint8_t graph{};
    require(engine.prepare_device_graph(configuration, registry, 1, graph, error),
            error);
    std::uint64_t transaction{};
    ModulationConfiguration modulation;
    require(engine.publish_prepared_transaction(
                timeline(), mixer(1), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    const NoteIdentity owner{1, 2, 3};
    require(engine.queue_device_event(
                {DeviceEventType::note_on, 4, 0, {101}, owner, 0.5F, 60}) &&
                engine.queue_device_event(
                {DeviceEventType::parameter, 8, 0, {102}, {}, 1.0F, 0}) &&
                engine.queue_device_event(
                {DeviceEventType::note_off, 12, 0, {101}, owner, 0.0F, 60}),
            "device event queue rejected bounded fixture");
    std::array<float, 16> left{}, right{};
    engine.process(left, right);
    require(engine.active_device_instance_count() == 2,
            "prepared graph did not activate through ordinary engine callback");
    for (std::size_t i = 0; i < left.size(); ++i) {
        // The ordinary master path applies its default 0.8 gain after the
        // generic graph: 0.5 velocity * 0.25 instrument * effect gain.
        const float expected = i < 4 || i >= 12 ? 0.0F : (i < 8 ? 0.20F : 0.10F);
        if (std::fabs(left[i] - expected) >= 1e-6F ||
            std::fabs(right[i] - expected) >= 1e-6F) {
            std::cerr << "frame " << i << " expected " << expected
                      << " got " << left[i] << ", " << right[i] << '\n';
            require(false, "generic instrument/effect PCM or sample-offset timing mismatch");
        }
    }
    require(engine.finalize_prepared_transaction(transaction),
            "graph transaction acknowledgement was not consumable");

    DeviceGraphConfiguration direct_graph;
    direct_graph.instances = configuration.instances;
    PreparedDeviceGraph migrated;
    DevicePrepareSpecification specification;
    require(migrated.prepare(direct_graph, registry, specification, error),
            error);
    std::vector<DeviceInstanceState> migrated_states;
    require(migrated.capture_states(migrated_states, error) &&
                migrated_states.size() == 2 &&
                migrated_states[0].state_format.value == 2 &&
                migrated_states[1].state_format.value == 2,
            "version-1 proof state did not migrate to format 2");
    migrated.activate();
    require(!migrated.capture_states(migrated_states, error),
            "active mutable processor state was captured without quiescence");
    migrated.deactivate();
    require(migrated.capture_states(migrated_states, error),
            "quiescent host-owned state capture failed");
    auto incompatible = direct_graph;
    incompatible.instances[0].state.state_format.value = 99;
    require(!migrated.prepare(incompatible, registry, specification, error),
            "incompatible device state format was accepted");

    auto encoded = serialize_device_state(configuration.instances[0].state);
    DeviceInstanceState decoded;
    require(!encoded.empty() && deserialize_device_state(encoded, decoded, error) &&
                decoded.type == configuration.instances[0].state.type &&
                decoded.instance == configuration.instances[0].state.instance &&
                decoded.parameters == configuration.instances[0].state.parameters,
            "versioned device state did not round-trip");
    encoded.pop_back();
    require(!deserialize_device_state(encoded, decoded, error),
            "truncated device state was accepted");

    DeviceGraphConfiguration bypassed = direct_graph;
    bypassed.instances[1].state.bypass = true;
    PreparedDeviceGraph bypass_graph;
    require(bypass_graph.prepare(bypassed, registry, specification, error), error);
    bypass_graph.activate();
    std::array<float, 8> bypass_left{}, bypass_right{};
    const std::array<DeviceEvent, 2> bypass_events{
        DeviceEvent{DeviceEventType::note_on, 0, 0, {101}, owner, 0.5F, 60},
        DeviceEvent{DeviceEventType::parameter, 0, 0, {102}, {}, 0.5F, 0}};
    bypass_graph.process(bypass_left, bypass_right, bypass_events, {});
    require(std::all_of(bypass_left.begin(), bypass_left.end(), [](float value) {
                return std::fabs(value - 0.125F) < 1e-6F;
            }), "bypassed effect did not preserve dry audio");
    bypass_graph.deactivate();
    require(bypass_graph.capture_states(migrated_states, error) &&
                migrated_states[1].parameter_values[0].value == 0.5F,
            "bypassed effect lost an accepted parameter change");

    // A generic effect may consume the ordinary mixer buffer produced by a
    // legacy source; it must not require or duplicate a generic instrument.
    DeviceGraphConfiguration legacy_bridge;
    auto legacy_effect = state(proof_effect_type, 150, 2.0F);
    legacy_bridge.instances = {
        {legacy_effect, true, DeviceCategory::audio_effect, 9}};
    PreparedDeviceGraph bridge_graph;
    require(bridge_graph.prepare(legacy_bridge, registry, specification, error),
            error);
    Mixer bridge_mixer;
    MixerConfiguration bridge_configuration;
    bridge_configuration.revision = 1;
    bridge_configuration.track_count = 1;
    bridge_configuration.tracks[0].track = 9;
    require(bridge_mixer.prepare(bridge_configuration, error), error);
    bridge_mixer.activate_prepared(bridge_configuration);
    bridge_mixer.begin_prepared_block(8);
    for (std::size_t frame = 0; frame < 8; ++frame)
        require(bridge_mixer.add_track(9, frame, 0.25F, -0.25F),
                "legacy bridge mixer input was rejected");
    bridge_graph.activate();
    std::array<float, 8> bridge_left{}, bridge_right{};
    bridge_graph.process(bridge_left, bridge_right, {}, {}, &bridge_mixer);
    require(std::all_of(bridge_mixer.track_left(0).begin(),
                        bridge_mixer.track_left(0).end(), [](float value) {
                            return std::fabs(value - 0.5F) < 1e-6F;
                        }) &&
                std::all_of(bridge_mixer.track_right(0).begin(),
                            bridge_mixer.track_right(0).end(), [](float value) {
                            return std::fabs(value + 0.5F) < 1e-6F;
                        }),
            "generic effect did not process the existing legacy track buffer");
    bridge_graph.deactivate();

    // Unadmitted prepared resources have explicit bounded reclamation.
    AudioEngine pressure_engine;
    std::array<std::uint8_t, 4> pressure_slots{};
    for (auto &slot : pressure_slots)
        require(pressure_engine.prepare_device_graph(legacy_bridge, registry, 1,
                                                     slot, error), error);
    std::uint8_t overflow_slot{};
    require(!pressure_engine.prepare_device_graph(legacy_bridge, registry, 1,
                                                  overflow_slot, error),
            "prepared graph capacity did not reject pressure");
    for (const auto slot : pressure_slots)
        require(pressure_engine.release_prepared_device_graph(slot),
                "unadmitted prepared graph could not be released");
    require(pressure_engine.prepare_device_graph(legacy_bridge, registry, 1,
                                                 overflow_slot, error),
            "prepared graph capacity did not recover after release");
    require(pressure_engine.release_prepared_device_graph(overflow_slot),
            "recovered prepared graph could not be released");

    DeviceGraphConfiguration missing;
    missing.instances = {
        {state("org.example.missing.instrument", 201, 0.5F), true}};
    require(engine.prepare_device_graph(missing, registry, 1, graph, error), error);
    require(engine.publish_prepared_transaction(
                timeline(), mixer(2), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    left.fill(0); right.fill(0); engine.process(left, right);
    require(engine.finalize_prepared_transaction(transaction),
            "replacement graph acknowledgement failed");
    require(engine.queue_device_event(
                {DeviceEventType::note_on, 0, 0, {201}, owner, 1.0F, 60}),
            "missing-device event fixture was rejected");
    left.fill(0); right.fill(0); engine.process(left, right);
    require(std::all_of(left.begin(), left.end(),
                        [](float value) { return value == 0.0F; }),
            "missing instrument was not safely silent");
    engine.reclaim_retired_device_graphs();

    DeviceGraphConfiguration missing_effect;
    missing_effect.instances = {
        {state(proof_instrument_type, 301, 0.25F), true,
         DeviceCategory::instrument},
        {state("org.example.missing.effect", 302, 1.0F), true,
         DeviceCategory::audio_effect}};
    require(engine.prepare_device_graph(missing_effect, registry, 1, graph,
                                        error), error);
    require(engine.publish_prepared_transaction(
                timeline(), mixer(3), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    left.fill(0); right.fill(0); engine.process(left, right);
    require(engine.finalize_prepared_transaction(transaction),
            "missing-effect graph acknowledgement failed");
    require(engine.queue_device_event(
                {DeviceEventType::note_on, 0, 0, {301}, owner, 0.5F, 60}),
            "missing-effect event fixture was rejected");
    left.fill(0); right.fill(0); engine.process(left, right);
    require(std::all_of(left.begin(), left.end(), [](float value) {
                return std::fabs(value - 0.1F) < 1e-6F;
            }),
            "missing effect did not bypass its input");
    engine.panic(); engine.process(left, right);
    left.fill(0); right.fill(0); engine.process(left, right);
    require(std::all_of(left.begin(), left.end(),
                        [](float value) { return value == 0.0F; }),
            "PANIC did not reset generic device ownership");

    // Ordinary timeline -> scheduler -> track-local generic chains -> mixer.
    AudioEngine musical_engine;
    DeviceGraphConfiguration musical_graph;
    musical_graph.instances = {
        {state(proof_instrument_type, 401, 0.25F), true,
         DeviceCategory::instrument, 11},
        {state(proof_effect_type, 402, 1.0F), true,
         DeviceCategory::audio_effect, 11},
        {state(proof_instrument_type, 403, 0.5F), true,
         DeviceCategory::instrument, 12}};
    require(musical_engine.prepare_device_graph(musical_graph, registry, 1,
                                                graph, error), error);
    Timeline musical_timeline;
    Track first;
    first.id = 11;
    first.instrument_id = std::string(proof_instrument_type);
    first.instrument_instance_id = 401;
    first.pattern.length = ticks_per_quarter;
    first.pattern.events = {note(1, 0, 60, 0.5F, ticks_per_quarter / 4)};
    MusicalEvent generic_automation;
    generic_automation.id = 3;
    generic_automation.tick = 1;
    generic_automation.type = MusicalEventType::parameter;
    generic_automation.parameter_destination = "device.402.gain";
    generic_automation.value = 0.5F;
    first.pattern.events.push_back(generic_automation);
    Track second = first;
    second.id = 12;
    second.instrument_instance_id = 403;
    second.pattern.events = {note(2, 0, 67, 0.5F, ticks_per_quarter / 4)};
    musical_timeline.tracks = {first, second};
    MixerConfiguration musical_mixer;
    musical_mixer.revision = 9;
    musical_mixer.track_count = 2;
    musical_mixer.tracks[0].track = 11;
    musical_mixer.tracks[1].track = 12;
    require(musical_engine.publish_prepared_transaction(
                musical_timeline, musical_mixer, modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    std::array<float, 64> scheduled_left{}, scheduled_right{};
    musical_engine.process(scheduled_left, scheduled_right);
    require(musical_engine.finalize_prepared_transaction(transaction),
            "ordinary generic timeline transaction was not acknowledged");
    const auto expected = 0.8F * (0.5F * 0.25F + 0.5F * 0.5F);
    if (std::fabs(scheduled_left[0] - expected) >= 1e-5F)
        std::cerr << "ordinary expected " << expected << " got "
                  << scheduled_left[0] << '\n';
    require(std::fabs(scheduled_left[0] - expected) < 1e-5F &&
                std::fabs(scheduled_right[0] - expected) < 1e-5F,
            "ordinary scheduler/mixer generic-device PCM was not exact");
    const auto automated_expected =
        0.8F * (0.5F * 0.25F * 0.5F + 0.5F * 0.5F);
    require(std::fabs(scheduled_left[25] - automated_expected) < 1e-5F,
            "stable generic automation destination missed its exact frame");
    Project persisted;
    persisted.name = "Generic graph PCM";
    persisted.timeline = musical_timeline;
    persisted.mixer = musical_mixer;
    persisted.devices = musical_graph;
    const auto path = std::filesystem::temp_directory_path() /
                      "neurogenic-generic-graph-pcm";
    std::filesystem::remove_all(path);
    save_project(persisted, path);
    const auto restored = load_project(path);
    AudioEngine fresh_engine;
    std::uint8_t fresh_graph{};
    require(fresh_engine.prepare_device_graph(restored.devices, registry, 1,
                                              fresh_graph, error), error);
    std::uint64_t fresh_transaction{};
    require(fresh_engine.publish_prepared_transaction(
                restored.timeline, restored.mixer, modulation, 1, 0,
                VoiceTransitionPolicy::preserve, fresh_transaction, error, {},
                fresh_graph), error);
    std::array<float, 64> fresh_left{}, fresh_right{};
    fresh_engine.process(fresh_left, fresh_right);
    require(fresh_engine.finalize_prepared_transaction(fresh_transaction) &&
                fresh_left == scheduled_left && fresh_right == scheduled_right,
            "fresh-engine project reopen changed generic-device PCM");
    std::filesystem::remove_all(path);
    std::cout << "device lifecycle tests passed\n";
}
