#include "neurogenic/audio/engine.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>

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
}

int main() {
    DeviceRegistry registry;
    std::string error;
    register_proof_device_factories(registry, error);
    require(error.empty() && registry.resolve(proof_instrument_type) &&
                registry.resolve(proof_effect_type),
            "proof factories were not discoverable");

    DeviceGraphConfiguration configuration;
    configuration.instances = {
        {state(proof_instrument_type, 101, 0.25F), true},
        {state(proof_effect_type, 102, 2.0F), true}};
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

    DeviceGraphConfiguration missing;
    missing.instances = {
        {state("org.example.missing.instrument", 201, 0.5F), true}};
    require(engine.prepare_device_graph(missing, registry, 1, graph, error), error);
    require(engine.publish_prepared_transaction(
                timeline(), mixer(2), modulation, 1, 0,
                VoiceTransitionPolicy::preserve, transaction, error, {}, graph),
            error);
    require(engine.queue_device_event(
                {DeviceEventType::note_on, 0, 0, {201}, owner, 1.0F, 60}),
            "missing-device event fixture was rejected");
    left.fill(0); right.fill(0); engine.process(left, right);
    require(std::all_of(left.begin(), left.end(),
                        [](float value) { return value == 0.0F; }),
            "missing instrument was not safely silent");
    require(engine.finalize_prepared_transaction(transaction),
            "replacement graph acknowledgement failed");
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
    require(engine.queue_device_event(
                {DeviceEventType::note_on, 0, 0, {301}, owner, 0.5F, 60}),
            "missing-effect event fixture was rejected");
    left.fill(0); right.fill(0); engine.process(left, right);
    require(std::all_of(left.begin(), left.end(), [](float value) {
                return std::fabs(value - 0.1F) < 1e-6F;
            }),
            "missing effect did not bypass its input");
    require(engine.finalize_prepared_transaction(transaction),
            "missing-effect graph acknowledgement failed");

    engine.panic(); engine.process(left, right);
    left.fill(0); right.fill(0); engine.process(left, right);
    require(std::all_of(left.begin(), left.end(),
                        [](float value) { return value == 0.0F; }),
            "PANIC did not reset generic device ownership");
    std::cout << "device lifecycle tests passed\n";
}
