#include "neurogenic/audio/engine.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/assets.hpp"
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

    // Preparing over a live graph must not destroy processors that still own
    // callback state. Once quiescent, a failed replacement remains
    // transactional and leaves the previous prepared runtime usable.
    PreparedDeviceGraph replacement_guard;
    require(replacement_guard.prepare(routed_effects, registry, routed_spec,
                                      error), error);
    const auto original_generation = replacement_guard.generation();
    const auto original_instances = replacement_guard.instance_count();
    replacement_guard.activate();
    DeviceGraphConfiguration invalid_replacement = routed_effects;
    invalid_replacement.instances[1].state.instance =
        invalid_replacement.instances[0].state.instance;
    require(!replacement_guard.prepare(invalid_replacement, registry,
                                       routed_spec, error) &&
                error == "cannot prepare an active device graph; deactivate it first",
            "active graph replacement was not rejected before runtime destruction");
    require(replacement_guard.generation() == original_generation &&
                replacement_guard.instance_count() == original_instances,
            "active graph replacement changed the live runtime");
    replacement_guard.deactivate();
    require(!replacement_guard.prepare(invalid_replacement, registry,
                                       routed_spec, error),
            "invalid graph replacement unexpectedly succeeded");
    require(replacement_guard.generation() == original_generation &&
                replacement_guard.instance_count() == original_instances,
            "failed graph replacement was not transactional");

    // The production granular insert consumes the ordinary effect input. A
    // fully dry prepared state is exact; a wet state fills and reads the
    // bounded live history without assets or a parallel routing path.
    const auto *granular_effect = registry.resolve("fx.granular.v1");
    require(granular_effect && granular_effect->source_factory,
            "granular effect factory missing");
    const auto granular_effect_state = [&](std::uint64_t instance, float wet) {
        DeviceInstanceState value;
        value.type = granular_effect->type;
        value.instance = {instance};
        value.implementation_version = granular_effect->implementation_version;
        value.state_format = granular_effect->state_format;
        value.audio_inputs = value.audio_outputs = 2;
        for (const auto &parameter : granular_effect->parameters)
            value.parameter_values.push_back({parameter.id,
                                               parameter.default_value});
        for (auto &parameter : value.parameter_values) {
            if (parameter.id.value == "wet") parameter.value = wet;
            if (parameter.id.value == "cloud-b-enabled") parameter.value = 0;
            if (parameter.id.value == "cloud-a-density") parameter.value = 80;
            if (parameter.id.value == "cloud-a-duration") parameter.value = 40;
            if (parameter.id.value == "cloud-a-position") parameter.value = 0;
            if (parameter.id.value == "output") parameter.value = 1;
        }
        return value;
    };
    DevicePrepareSpecification granular_effect_spec;
    granular_effect_spec.audio_inputs = granular_effect_spec.audio_outputs = 2;
    granular_effect_spec.maximum_block_size = 256;
    auto dry_effect = granular_effect->source_factory();
    require(dry_effect->prepare(granular_effect_spec,
                granular_effect_state(8801, 0), error), error);
    dry_effect->activate();
    std::array<float, 256> effect_input_left{}, effect_input_right{};
    std::array<float, 256> effect_output_left{}, effect_output_right{};
    for (std::size_t frame = 0; frame < effect_input_left.size(); ++frame) {
        effect_input_left[frame] = std::sin(frame * 0.13F) * 0.4F;
        effect_input_right[frame] = std::cos(frame * 0.09F) * 0.3F;
    }
    DeviceProcessContext dry_context{effect_input_left, effect_input_right,
        effect_output_left, effect_output_right, {}, {}, {8801}, 48000};
    dry_effect->process(dry_context);
    require(effect_output_left == effect_input_left &&
                effect_output_right == effect_input_right,
            "fully dry granular effect is not exact");
    dry_effect->deactivate();

    auto wet_effect = granular_effect->source_factory();
    require(wet_effect->prepare(granular_effect_spec,
                granular_effect_state(8802, 1), error), error);
    wet_effect->activate();
    double wet_energy{};
    std::uint64_t absolute{};
    for (std::size_t block = 0; block < 220; ++block) {
        for (std::size_t frame = 0; frame < effect_input_left.size(); ++frame) {
            const auto time = static_cast<float>(absolute + frame);
            effect_input_left[frame] = std::sin(time * 0.031F) * 0.3F;
            effect_input_right[frame] = std::sin(time * 0.047F) * 0.2F;
        }
        effect_output_left.fill(0); effect_output_right.fill(0);
        DeviceProcessContext wet_context{effect_input_left, effect_input_right,
            effect_output_left, effect_output_right, {},
            {absolute, absolute / 25, 120.0, true}, {8802}, 48000};
        wet_effect->process(wet_context);
        if (block > 80)
            for (std::size_t frame = 0; frame < effect_output_left.size(); ++frame)
                wet_energy += effect_output_left[frame] * effect_output_left[frame] +
                              effect_output_right[frame] * effect_output_right[frame];
        absolute += effect_input_left.size();
    }
    require(wet_energy > 0.01 && std::isfinite(wet_energy),
            "fully wet granular effect did not process live history");
    effect_input_left.fill(0); effect_input_right.fill(0);
    const std::array<DeviceEvent, 2> freeze_events{{
        {DeviceEventType::parameter, 0, 1, {8802}, {}, 1.0F},
        {DeviceEventType::parameter, 0, 5, {8802}, {}, 0.85F}}};
    double frozen_energy{};
    for (std::size_t block = 0; block < 40; ++block) {
        effect_output_left.fill(0); effect_output_right.fill(0);
        DeviceProcessContext frozen_context{effect_input_left, effect_input_right,
            effect_output_left, effect_output_right,
            block ? std::span<const DeviceEvent>{} : freeze_events,
            {absolute, absolute / 25, 120.0, true}, {8802}, 48000};
        wet_effect->process(frozen_context);
        for (std::size_t frame = 0; frame < effect_output_left.size(); ++frame) {
            require(std::isfinite(effect_output_left[frame]) &&
                        std::isfinite(effect_output_right[frame]),
                    "granular effect feedback produced non-finite output");
            frozen_energy += effect_output_left[frame] * effect_output_left[frame] +
                             effect_output_right[frame] * effect_output_right[frame];
        }
        absolute += effect_input_left.size();
    }
    require(frozen_energy > 0.001,
            "frozen granular history stopped producing texture");
    DeviceInstanceState captured_effect;
    require(wet_effect->capture_state(captured_effect, error),
            "capture authored granular effect state");
    require(std::find_if(captured_effect.parameter_values.begin(),
                captured_effect.parameter_values.end(), [](const auto &parameter) {
                    return parameter.id.value == "freeze" &&
                           parameter.value == 1.0F;
                }) != captured_effect.parameter_values.end() &&
            std::find_if(captured_effect.parameter_values.begin(),
                captured_effect.parameter_values.end(), [](const auto &parameter) {
                    return parameter.id.value == "feedback" &&
                           parameter.value == 0.85F;
                }) != captured_effect.parameter_values.end(),
            "granular effect capture returns accepted authored parameters");
    wet_effect->reset();
    effect_input_left.fill(0); effect_input_right.fill(0);
    effect_output_left.fill(1); effect_output_right.fill(1);
    DeviceProcessContext reset_context{effect_input_left, effect_input_right,
        effect_output_left, effect_output_right, {}, {}, {8802}, 48000};
    wet_effect->process(reset_context);
    require(std::all_of(effect_output_left.begin(), effect_output_left.end(),
                [](float sample) { return sample == 0.0F; }),
            "granular effect reset retained stale history");
    wet_effect->deactivate();

    // Traversal and timed manual position edits are sample-domain operations,
    // so rendering must not depend on the host's callback partitioning.
    const auto render_traversal = [&](std::span<const std::size_t> partitions) {
        auto processor = granular_effect->source_factory();
        auto state = granular_effect_state(8810, 1);
        std::uint32_t position_parameter{};
        for (std::size_t index = 0; index < state.parameter_values.size(); ++index) {
            auto &parameter = state.parameter_values[index];
            if (parameter.id.value == "cloud-a-scan-speed") parameter.value = 1.25F;
            if (parameter.id.value == "cloud-a-position") {
                parameter.value = 0.1F;
                position_parameter = static_cast<std::uint32_t>(index);
            }
            if (parameter.id.value == "cloud-a-density") parameter.value = 60.0F;
            if (parameter.id.value == "cloud-a-duration") parameter.value = 75.0F;
        }
        require(processor->prepare(granular_effect_spec, state, error),
                "prepare traversal partition fixture");
        processor->activate();
        constexpr std::size_t total_frames = 24576;
        constexpr std::size_t edit_frame = 13007;
        std::vector<float> rendered_left, rendered_right;
        rendered_left.reserve(total_frames);
        rendered_right.reserve(total_frames);
        std::size_t absolute{}, partition{};
        while (absolute < total_frames) {
            const auto count = std::min(partitions[partition++ % partitions.size()],
                                        total_frames - absolute);
            std::vector<float> input_left(count), input_right(count);
            std::vector<float> output_left(count), output_right(count);
            for (std::size_t frame = 0; frame < count; ++frame) {
                input_left[frame] = std::sin((absolute + frame) * 0.017F) * 0.3F;
                input_right[frame] = std::cos((absolute + frame) * 0.011F) * 0.2F;
            }
            std::array<DeviceEvent, 1> event{{
                {DeviceEventType::parameter,
                 static_cast<std::uint32_t>(edit_frame - absolute),
                 position_parameter, {8810}, {}, 0.72F}}};
            const auto has_event = edit_frame >= absolute &&
                                   edit_frame < absolute + count;
            DeviceProcessContext context{input_left, input_right,
                output_left, output_right,
                has_event ? std::span<const DeviceEvent>{event}
                          : std::span<const DeviceEvent>{},
                {absolute, absolute / 25, 120.0, true}, {8810}, 48000};
            processor->process(context);
            rendered_left.insert(rendered_left.end(), output_left.begin(), output_left.end());
            rendered_right.insert(rendered_right.end(), output_right.begin(), output_right.end());
            absolute += count;
        }
        DeviceInstanceState captured;
        require(processor->capture_state(captured, error),
                "capture manual history position");
        require(std::find_if(captured.parameter_values.begin(),
                    captured.parameter_values.end(), [](const auto &parameter) {
                        return parameter.id.value == "cloud-a-position" &&
                               parameter.value == 0.72F;
                    }) != captured.parameter_values.end(),
                "manual position edit is authored while traversal remains runtime-only");
        processor->deactivate();
        rendered_left.insert(rendered_left.end(), rendered_right.begin(), rendered_right.end());
        return rendered_left;
    };
    const std::array<std::size_t, 1> regular_effect_blocks{64};
    const std::array<std::size_t, 4> irregular_effect_blocks{17, 113, 29, 97};
    require(render_traversal(regular_effect_blocks) ==
                render_traversal(irregular_effect_blocks),
            "granular effect traversal changed with callback partitioning");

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
    auto engine = std::make_unique<AudioEngine>();
    std::uint8_t graph{};
    require(engine->prepare_device_graph(configuration, registry, 1, graph, error),
            error);
    std::uint64_t transaction{};
    ModulationConfiguration modulation;
    require(engine->publish_prepared_transaction(
                timeline(), mixer(1), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    const NoteIdentity owner{1, 2, 3};
    require(engine->queue_device_event(
                {DeviceEventType::note_on, 4, 0, {101}, owner, 0.5F, 60}) &&
                engine->queue_device_event(
                {DeviceEventType::parameter, 8, 0, {102}, {}, 1.0F, 0}) &&
                engine->queue_device_event(
                {DeviceEventType::note_off, 12, 0, {101}, owner, 0.0F, 60}),
            "device event queue rejected bounded fixture");
    std::array<float, 16> left{}, right{};
    engine->process(left, right);
    require(engine->active_device_instance_count() == 2,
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
    require(engine->finalize_prepared_transaction(transaction),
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

    // Device-facing asset preparation retains immutable versions without
    // callback discovery or PCM copies. Replacing the control-thread owner
    // cannot invalidate an already prepared version.
    auto asset_sample = std::make_shared<Sample>();
    asset_sample->sample_rate = 48000;
    asset_sample->channels = 1;
    asset_sample->interleaved = {0.25F, -0.25F};
    PreparedDeviceAssets prepared_assets;
    const PreparedSampleAsset prepared_asset{{77}, 9, asset_sample};
    require(prepared_assets.prepare({&prepared_asset, 1}, 48000, error), error);
    asset_sample.reset();
    require(prepared_assets.find({77}) &&
                prepared_assets.find({77})->version == 9 &&
                prepared_assets.find({77})->sample()->interleaved[0] == 0.25F,
            "prepared immutable device asset did not retain its version");

    // The sampler lifecycle adapter consumes the existing engine-rendered
    // track buffer. It does not create a second sampler voice pool.
    DeviceInstanceState sampler_state;
    sampler_state.type.value = sample_instrument_id;
    sampler_state.instance.value = 77;
    sampler_state.implementation_version = {1, 0, 0};
    sampler_state.state_format.value = 1;
    sampler_state.audio_outputs = 2;
    sampler_state.parameter_values = {{{"gain"}, 1.0F}, {{"pitch"}, 0.0F},
                                      {{"start"}, 0.0F}, {{"end"}, 1.0F}};
    DeviceGraphConfiguration sampler_bridge;
    sampler_bridge.instances.push_back(
        {sampler_state, false, DeviceCategory::instrument, 77});
    PreparedDeviceGraph sampler_graph;
    require(sampler_graph.prepare(sampler_bridge, registry, specification,
                                  error), error);
    Mixer sampler_mixer;
    auto sampler_mixer_configuration = mixer(77);
    sampler_mixer_configuration.track_count = 1;
    sampler_mixer_configuration.tracks[0].track = 77;
    require(sampler_mixer.prepare(sampler_mixer_configuration, error), error);
    sampler_mixer.activate_prepared(sampler_mixer_configuration);
    sampler_mixer.begin_prepared_block(8);
    for (std::size_t frame = 0; frame < 8; ++frame)
        require(sampler_mixer.add_track(77, frame, 0.3F, -0.2F),
                "sampler adapter source fixture was rejected");
    sampler_graph.activate();
    std::array<float, 8> sampler_left{}, sampler_right{};
    sampler_graph.process(sampler_left, sampler_right, {}, {}, &sampler_mixer);
    require(std::all_of(sampler_mixer.track_left(0).begin(),
                        sampler_mixer.track_left(0).end(), [](float value) {
                            return std::fabs(value - 0.3F) < 1e-6F;
                        }) &&
                std::all_of(sampler_mixer.track_right(0).begin(),
                            sampler_mixer.track_right(0).end(), [](float value) {
                            return std::fabs(value + 0.2F) < 1e-6F;
                        }),
            "host-rendered sampler adapter duplicated or lost track PCM");
    sampler_graph.deactivate();

    // Unadmitted prepared resources have explicit bounded reclamation.
    auto pressure_engine = std::make_unique<AudioEngine>();
    std::array<std::uint8_t, 4> pressure_slots{};
    for (auto &slot : pressure_slots)
        require(pressure_engine->prepare_device_graph(legacy_bridge, registry, 1,
                                                     slot, error), error);
    std::uint8_t overflow_slot{};
    require(!pressure_engine->prepare_device_graph(legacy_bridge, registry, 1,
                                                  overflow_slot, error),
            "prepared graph capacity did not reject pressure");
    for (const auto slot : pressure_slots)
        require(pressure_engine->release_prepared_device_graph(slot),
                "unadmitted prepared graph could not be released");
    require(pressure_engine->prepare_device_graph(legacy_bridge, registry, 1,
                                                 overflow_slot, error),
            "prepared graph capacity did not recover after release");
    require(pressure_engine->release_prepared_device_graph(overflow_slot),
            "recovered prepared graph could not be released");

    DeviceGraphConfiguration missing;
    missing.instances = {
        {state("org.example.missing.instrument", 201, 0.5F), true}};
    require(engine->prepare_device_graph(missing, registry, 1, graph, error), error);
    require(engine->publish_prepared_transaction(
                timeline(), mixer(2), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    left.fill(0); right.fill(0); engine->process(left, right);
    require(engine->finalize_prepared_transaction(transaction),
            "replacement graph acknowledgement failed");
    require(engine->queue_device_event(
                {DeviceEventType::note_on, 0, 0, {201}, owner, 1.0F, 60}),
            "missing-device event fixture was rejected");
    left.fill(0); right.fill(0); engine->process(left, right);
    require(std::all_of(left.begin(), left.end(),
                        [](float value) { return value == 0.0F; }),
            "missing instrument was not safely silent");
    engine->reclaim_retired_device_graphs();

    DeviceGraphConfiguration missing_effect;
    missing_effect.instances = {
        {state(proof_instrument_type, 301, 0.25F), true,
         DeviceCategory::instrument},
        {state("org.example.missing.effect", 302, 1.0F), true,
         DeviceCategory::audio_effect}};
    require(engine->prepare_device_graph(missing_effect, registry, 1, graph,
                                        error), error);
    require(engine->publish_prepared_transaction(
                timeline(), mixer(3), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    left.fill(0); right.fill(0); engine->process(left, right);
    require(engine->finalize_prepared_transaction(transaction),
            "missing-effect graph acknowledgement failed");
    require(engine->queue_device_event(
                {DeviceEventType::note_on, 0, 0, {301}, owner, 0.5F, 60}),
            "missing-effect event fixture was rejected");
    left.fill(0); right.fill(0); engine->process(left, right);
    require(std::all_of(left.begin(), left.end(), [](float value) {
                return std::fabs(value - 0.1F) < 1e-6F;
            }),
            "missing effect did not bypass its input");
    engine->panic(); engine->process(left, right);
    left.fill(0); right.fill(0); engine->process(left, right);
    require(std::all_of(left.begin(), left.end(),
                        [](float value) { return value == 0.0F; }),
            "PANIC did not reset generic device ownership");

    // Ordinary timeline -> scheduler -> track-local generic chains -> mixer.
    auto musical_engine = std::make_unique<AudioEngine>();
    DeviceGraphConfiguration musical_graph;
    musical_graph.instances = {
        {state(proof_instrument_type, 401, 0.25F), true,
         DeviceCategory::instrument, 11},
        {state(proof_effect_type, 402, 1.0F), true,
         DeviceCategory::audio_effect, 11},
        {state(proof_instrument_type, 403, 0.5F), true,
         DeviceCategory::instrument, 12}};
    require(musical_engine->prepare_device_graph(musical_graph, registry, 1,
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
    require(musical_engine->publish_prepared_transaction(
                musical_timeline, musical_mixer, modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    std::array<float, 64> scheduled_left{}, scheduled_right{};
    musical_engine->process(scheduled_left, scheduled_right);
    require(musical_engine->finalize_prepared_transaction(transaction),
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
    auto fresh_engine = std::make_unique<AudioEngine>();
    std::uint8_t fresh_graph{};
    require(fresh_engine->prepare_device_graph(restored.devices, registry, 1,
                                              fresh_graph, error), error);
    std::uint64_t fresh_transaction{};
    require(fresh_engine->publish_prepared_transaction(
                restored.timeline, restored.mixer, modulation, 1, 0,
                VoiceTransitionPolicy::preserve, fresh_transaction, error, {},
                fresh_graph), error);
    std::array<float, 64> fresh_left{}, fresh_right{};
    fresh_engine->process(fresh_left, fresh_right);
    require(fresh_engine->finalize_prepared_transaction(fresh_transaction) &&
                fresh_left == scheduled_left && fresh_right == scheduled_right,
            "fresh-engine project reopen changed generic-device PCM");
    std::filesystem::remove_all(path);

    // The production synth factory retains the legacy oscillator, envelope,
    // filter, smoothing, voice allocation, and NoteIdentity implementation.
    const auto *synth_descriptor = registry.resolve(subtractive_instrument_id);
    require(synth_descriptor && synth_descriptor->source_factory,
            "production synth factory is unavailable");
    for (std::uint32_t waveform = 0; waveform != 4; ++waveform) {
        DeviceInstanceState synth_state;
        synth_state.type.value = subtractive_instrument_id;
        synth_state.instance.value = 901 + waveform;
        synth_state.implementation_version = {1, 0, 0};
        synth_state.state_format.value = 1;
        synth_state.audio_outputs = 2;
        for (const auto &parameter : synth_descriptor->parameters)
            synth_state.parameter_values.push_back(
                {parameter.id, parameter.id.value == "waveform"
                                   ? static_cast<float>(waveform)
                                   : parameter.default_value});
        DeviceGraphConfiguration synth_graph_configuration;
        synth_graph_configuration.instances.push_back(
            {synth_state, false, DeviceCategory::instrument, 71});
        PreparedDeviceGraph synth_graph;
        require(synth_graph.prepare(synth_graph_configuration, registry,
                                    specification, error), error);
        synth_graph.activate();
        SubtractiveSynth legacy_synth(48000, 16);
        for (std::size_t index = 0; index < synth_descriptor->parameters.size();
             ++index)
            require(legacy_synth.set_parameter(
                        static_cast<std::uint32_t>(index + 1),
                        synth_state.parameter_values[index].value),
                    "legacy synth reference parameter was rejected");
        const NoteIdentity synth_owner{71, 51, 3};
        std::array<DeviceEvent, 2> synth_events{
            DeviceEvent{DeviceEventType::note_on, 4, 0, synth_state.instance,
                        synth_owner, 0.73F, 64},
            DeviceEvent{DeviceEventType::note_off, 47, 0, synth_state.instance,
                        synth_owner, 0.0F, 64}};
        std::array<float, 64> generic_left{}, generic_right{}, legacy_left{},
            legacy_right{};
        synth_graph.process(generic_left, generic_right, synth_events, {});
        legacy_synth.process(std::span<float>(legacy_left).first(4),
                             std::span<float>(legacy_right).first(4));
        legacy_synth.note_on(64, 0.73F, synth_owner);
        legacy_synth.process(std::span<float>(legacy_left).subspan(4, 43),
                             std::span<float>(legacy_right).subspan(4, 43));
        legacy_synth.note_off(64, synth_owner);
        legacy_synth.process(std::span<float>(legacy_left).subspan(47),
                             std::span<float>(legacy_right).subspan(47));
        require(generic_left == legacy_left && generic_right == legacy_right,
                "production synth factory changed legacy PCM or event timing");
    }

    // The canonical production identity must select the prepared instrument,
    // rather than falling through to (and double-rendering) the legacy synth
    // pool merely because the compatibility identity is unchanged.
    DeviceInstanceState scheduled_synth_state;
    scheduled_synth_state.type.value = subtractive_instrument_id;
    scheduled_synth_state.instance.value = 9;
    scheduled_synth_state.implementation_version = {1, 0, 0};
    scheduled_synth_state.state_format.value = 1;
    scheduled_synth_state.audio_outputs = 2;
    for (const auto &parameter : synth_descriptor->parameters)
        scheduled_synth_state.parameter_values.push_back(
            {parameter.id, parameter.default_value});
    DeviceGraphConfiguration scheduled_synth_configuration;
    scheduled_synth_configuration.instances.push_back(
        {scheduled_synth_state, false, DeviceCategory::instrument, 71});
    auto scheduled_synth_engine = std::make_unique<AudioEngine>();
    require(scheduled_synth_engine->prepare_device_graph(
                scheduled_synth_configuration, registry, 1, graph, error), error);
    Timeline scheduled_synth_timeline;
    Track scheduled_synth_track;
    scheduled_synth_track.id = 71;
    scheduled_synth_track.instrument_id = std::string(subtractive_instrument_id);
    scheduled_synth_track.instrument_instance_id = 9;
    scheduled_synth_track.pattern.length = ticks_per_quarter;
    scheduled_synth_track.pattern.events = {
        note(9501, 0, 64, 0.73F, ticks_per_quarter / 4)};
    scheduled_synth_timeline.tracks.push_back(scheduled_synth_track);
    MixerConfiguration scheduled_synth_mixer;
    scheduled_synth_mixer.revision = 1;
    scheduled_synth_mixer.track_count = 1;
    scheduled_synth_mixer.tracks[0].track = 71;
    require(scheduled_synth_engine->publish_prepared_transaction(
                scheduled_synth_timeline, scheduled_synth_mixer, modulation, 1,
                0, VoiceTransitionPolicy::preserve, transaction, error, {},
                graph), error);
    std::array<float, 64> scheduled_synth_left{}, scheduled_synth_right{};
    scheduled_synth_engine->process(scheduled_synth_left,
                                   scheduled_synth_right);
    require(scheduled_synth_engine->finalize_prepared_transaction(transaction),
            "scheduled production synth graph was not acknowledged");
    PreparedDeviceGraph scheduled_synth_reference;
    require(scheduled_synth_reference.prepare(scheduled_synth_configuration,
                                              registry, specification, error),
            error);
    scheduled_synth_reference.activate();
    std::array<float, 64> scheduled_reference_left{}, scheduled_reference_right{};
    const DeviceEvent scheduled_note{DeviceEventType::note_on, 0, 0, {9},
                                     {71, 9501, 0}, 0.73F, 64};
    scheduled_synth_reference.process(scheduled_reference_left,
                                      scheduled_reference_right,
                                      {&scheduled_note, 1}, {});
    for (std::size_t frame = 0; frame < scheduled_synth_left.size(); ++frame)
        require(std::fabs(scheduled_synth_left[frame] -
                          scheduled_reference_left[frame] * 0.8F) < 1e-6F &&
                    std::fabs(scheduled_synth_right[frame] -
                              scheduled_reference_right[frame] * 0.8F) < 1e-6F,
                "ordinary scheduler did not exclusively route the production "
                "synth through its prepared device instance");
    Project scheduled_synth_project;
    scheduled_synth_project.name = "Prepared production synth";
    scheduled_synth_project.timeline = scheduled_synth_timeline;
    scheduled_synth_project.mixer = scheduled_synth_mixer;
    scheduled_synth_project.devices = scheduled_synth_configuration;
    const auto synth_project_path = std::filesystem::temp_directory_path() /
                                    "neurogenic-native-synth-migration";
    std::filesystem::remove_all(synth_project_path);
    save_project(scheduled_synth_project, synth_project_path);
    const auto reopened_synth_project = load_project(synth_project_path);
    auto reopened_synth_engine = std::make_unique<AudioEngine>();
    std::uint8_t reopened_synth_graph{};
    require(reopened_synth_engine->prepare_device_graph(
                reopened_synth_project.devices, registry, 1,
                reopened_synth_graph, error), error);
    std::uint64_t reopened_synth_transaction{};
    require(reopened_synth_engine->publish_prepared_transaction(
                reopened_synth_project.timeline, reopened_synth_project.mixer,
                modulation, 1, 0, VoiceTransitionPolicy::preserve,
                reopened_synth_transaction, error, {}, reopened_synth_graph),
            error);
    std::array<float, 64> reopened_synth_left{}, reopened_synth_right{};
    reopened_synth_engine->process(reopened_synth_left, reopened_synth_right);
    require(reopened_synth_engine->finalize_prepared_transaction(
                reopened_synth_transaction) &&
                reopened_synth_left == scheduled_synth_left &&
                reopened_synth_right == scheduled_synth_right,
            "fresh-engine synth project reopen changed deterministic PCM");
    std::filesystem::remove_all(synth_project_path);

    // Ownership transfer swaps the live delay processor into the prepared
    // graph. The freshly prepared replacement moves to the retiring graph, so
    // callback activation neither copies the delay line nor destroys it.
    DeviceInstanceConfiguration delay_entry;
    delay_entry.category = DeviceCategory::audio_effect;
    delay_entry.routing_scope = DeviceRoutingScope::master;
    delay_entry.state.type.value =
        effect_processor_type_id(EffectProcessorType::stereo_delay);
    delay_entry.state.instance.value = 990;
    delay_entry.state.implementation_version = {1, 0, 0};
    delay_entry.state.state_format.value = 1;
    delay_entry.state.audio_inputs = delay_entry.state.audio_outputs = 2;
    delay_entry.state.parameter_values = {
        {{"time"}, 0.001F}, {{"feedback"}, 0.7F}, {{"mix"}, 1.0F},
        {{"wet"}, 1.0F}};
    DeviceGraphConfiguration delay_configuration;
    delay_configuration.instances = {delay_entry};
    PreparedDeviceGraph uninterrupted, active_delay, replacement;
    require(uninterrupted.prepare(delay_configuration, registry, specification,
                                  error) &&
                active_delay.prepare(delay_configuration, registry, specification,
                                     error),
            error);
    auto replacement_configuration = delay_configuration;
    auto unrelated = state(proof_effect_type, 991, 1.0F);
    replacement_configuration.instances.push_back(
        {unrelated, false, DeviceCategory::audio_effect, 88});
    require(replacement.prepare(replacement_configuration, registry,
                                specification, error), error);
    uninterrupted.activate();
    active_delay.activate();
    std::array<float, 64> reference_first{}, reference_right{}, active_first{},
        active_right{};
    reference_first[0] = active_first[0] = 1.0F;
    const DeviceEvent live_feedback{DeviceEventType::parameter, 9, 1, {990}, {},
                                    0.55F, 0};
    uninterrupted.process_effects(DeviceRoutingScope::master, {}, reference_first,
                                  reference_right, {&live_feedback, 1}, {});
    active_delay.process_effects(DeviceRoutingScope::master, {}, active_first,
                                 active_right, {&live_feedback, 1}, {});
    replacement.prepare_processor_transfers_from(active_delay);
    require(replacement.transfer_compatible_processors_from(active_delay) == 1,
            "compatible delay runtime ownership was not transferred");
    replacement.activate();
    active_delay.deactivate();
    std::array<float, 64> reference_tail{}, reference_tail_right{},
        transferred_tail{}, transferred_tail_right{};
    uninterrupted.process_effects(DeviceRoutingScope::master, {}, reference_tail,
                                  reference_tail_right, {}, {});
    replacement.process_effects(DeviceRoutingScope::master, {}, transferred_tail,
                                transferred_tail_right, {}, {});
    require(reference_tail == transferred_tail &&
                reference_tail_right == transferred_tail_right &&
                (std::any_of(reference_tail.begin(), reference_tail.end(),
                             [](float value) { return value != 0.0F; }) ||
                 std::any_of(reference_tail_right.begin(),
                             reference_tail_right.end(),
                             [](float value) { return value != 0.0F; })),
            "compatible graph edit reset or changed the active delay tail");

    // The same ownership operation retains the production synth's oscillator
    // phase, envelope/filter history, voice age, and stable note ownership.
    DeviceGraphConfiguration live_synth_configuration;
    live_synth_configuration.instances.push_back(
        {scheduled_synth_state, false, DeviceCategory::instrument, 71});
    auto edited_synth_configuration = live_synth_configuration;
    edited_synth_configuration.instances.push_back(
        {state(proof_effect_type, 992, 0.75F), false,
         DeviceCategory::audio_effect, 88});
    PreparedDeviceGraph synth_uninterrupted, synth_active, synth_replacement;
    require(synth_uninterrupted.prepare(live_synth_configuration, registry,
                                        specification, error) &&
                synth_active.prepare(live_synth_configuration, registry,
                                     specification, error) &&
                synth_replacement.prepare(edited_synth_configuration, registry,
                                          specification, error),
            error);
    synth_uninterrupted.activate();
    synth_active.activate();
    const DeviceEvent sustained_note{DeviceEventType::note_on, 0, 0, {9},
                                     {71, 7001, 1}, 0.81F, 55};
    const DeviceEvent live_cutoff{DeviceEventType::parameter, 17, 5, {9}, {},
                                  2400.0F, 0};
    const std::array live_synth_events{sustained_note, live_cutoff};
    std::array<float, 64> synth_reference_first{}, synth_reference_first_r{},
        synth_active_first{}, synth_active_first_r{};
    synth_uninterrupted.process(synth_reference_first, synth_reference_first_r,
                                live_synth_events, {});
    synth_active.process(synth_active_first, synth_active_first_r,
                         live_synth_events, {});
    synth_replacement.prepare_processor_transfers_from(synth_active);
    require(synth_replacement.transfer_compatible_processors_from(synth_active) ==
                1,
            "compatible synth runtime ownership was not transferred");
    synth_replacement.activate();
    synth_active.deactivate();
    std::array<float, 64> synth_reference_second{}, synth_reference_second_r{},
        synth_transferred_second{}, synth_transferred_second_r{};
    synth_uninterrupted.process(synth_reference_second, synth_reference_second_r,
                                {}, {});
    synth_replacement.process(synth_transferred_second,
                              synth_transferred_second_r, {}, {});
    require(synth_reference_second == synth_transferred_second &&
                synth_reference_second_r == synth_transferred_second_r,
            "compatible graph edit reset or changed active synth voices");
    std::cout << "device lifecycle tests passed\n";
}
