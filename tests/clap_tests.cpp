#include "neurogenic/device/clap.hpp"
#include <cassert>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <new>
#include <thread>
#include <sys/stat.h>

using namespace neurogenic;
namespace fs = std::filesystem;

static thread_local bool track_allocations{};
static std::atomic<std::size_t> callback_allocations{};
void *operator new(std::size_t size) {
    if (auto *memory = std::malloc(size)) {
        if (track_allocations) callback_allocations.fetch_add(1, std::memory_order_relaxed);
        return memory;
    }
    throw std::bad_alloc();
}
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t) noexcept { std::free(memory); }

#ifndef CLAP_SCANNER_PATH
#define CLAP_SCANNER_PATH ""
#endif
#ifndef CLAP_FIXTURE_PATH
#define CLAP_FIXTURE_PATH ""
#endif
#ifndef CLAP_CRASH_PATH
#define CLAP_CRASH_PATH ""
#endif
#ifndef CLAP_HANG_PATH
#define CLAP_HANG_PATH ""
#endif
#ifndef CLAP_BAD_PATH
#define CLAP_BAD_PATH ""
#endif
#ifndef CLAP_EOF_HANG_PATH
#define CLAP_EOF_HANG_PATH ""
#endif
#ifndef CLAP_INCOMPATIBLE_PATH
#define CLAP_INCOMPATIBLE_PATH ""
#endif
#ifndef CLAP_CALLBACK_PATH
#define CLAP_CALLBACK_PATH ""
#endif
#ifndef CLAP_INSTRUMENT_PATH
#define CLAP_INSTRUMENT_PATH ""
#endif

int main() {
    std::error_code cleanup_error;
    const fs::path scanner = CLAP_SCANNER_PATH, fixture = CLAP_FIXTURE_PATH;
    assert(fs::exists(scanner) && fs::exists(fixture));
    const auto result = clap::discover({fixture.parent_path()}, scanner, {true}, {.maximum_depth = 0, .maximum_files = 32, .timeout_ms = 250});
    assert(result.plugins.size() == 1);
    assert(result.plugins.front().descriptor_id == "org.neurogenic.fixture.gain");
    assert(result.plugins.front().format == "clap");

    const auto crash = clap::discover({fs::path(CLAP_CRASH_PATH).parent_path()}, scanner, {true}, {.maximum_depth = 1, .maximum_files = 32, .timeout_ms = 100});
    assert(!crash.diagnostics.empty());
    const auto hang = clap::discover({fs::path(CLAP_HANG_PATH).parent_path()}, scanner, {true}, {.maximum_depth = 1, .maximum_files = 32, .timeout_ms = 100});
    assert(!hang.diagnostics.empty());
    const auto eof_hang = clap::discover({fs::path(CLAP_EOF_HANG_PATH).parent_path()}, scanner, {true}, {.maximum_depth = 1, .maximum_files = 32, .timeout_ms = 100});
    assert(std::any_of(eof_hang.diagnostics.begin(), eof_hang.diagnostics.end(),
                       [](const auto &d) { return d.path.filename() == "fixture-eof-hang.clap" && d.detail == "scanner timeout"; }));
    const auto bad = clap::discover({fs::path(CLAP_BAD_PATH).parent_path()}, scanner, {true});
    assert(!bad.diagnostics.empty());
    const auto malformed_root = fs::temp_directory_path() / "neurogenic-clap-malformed";
    fs::remove_all(malformed_root, cleanup_error);
    fs::create_directory(malformed_root);
    fs::copy_file(fixture, malformed_root / "malformed.clap");
    const auto malformed_scanner = malformed_root / "scanner.sh";
    { std::ofstream script(malformed_scanner); script << "#!/bin/sh\nprintf 'CLAP1\\ttoo\\tfew\\tfields\\t1.0.0\\textra\\tfield\\n'\\n"; }
    chmod(malformed_scanner.c_str(), 0755);
    const auto malformed = clap::discover({malformed_root}, malformed_scanner, {true});
    assert(std::any_of(malformed.diagnostics.begin(), malformed.diagnostics.end(),
                       [](const auto &d) { return d.detail == "wrong scanner field count"; }));
    { std::ofstream script(malformed_scanner);
      script << "#!/bin/sh\nprintf 'CLAP1\\tbad\\tbad\\tbad\\t1.0.0\\t1.2.3\\n'; "
                "printf 'CLAP1\\tbad\\tbad\\tbad\\t1.0.0\\t1.2.4294967296\\n'; "
                "printf 'CLAP1\\tbad\\tbad\\tbad\\t1.0.0\\t1.2.3.\\n'; "
                "printf 'CLAP1\\tbad\\tbad\\t'; printf '\\001'; printf 'bad\\t1.0.0\\t1.2.3\\n'\n"; }
    const auto malformed_values = clap::discover({malformed_root}, malformed_scanner, {true});
    assert(std::any_of(malformed_values.diagnostics.begin(), malformed_values.diagnostics.end(),
                       [](const auto &d) { return d.detail == "invalid CLAP version"; }));
    assert(std::any_of(malformed_values.diagnostics.begin(), malformed_values.diagnostics.end(),
                       [](const auto &d) { return d.detail == "control character in scanner metadata"; }));
    fs::remove_all(malformed_root, cleanup_error);
    const auto incompatible = clap::discover({fs::path(CLAP_INCOMPATIBLE_PATH).parent_path()}, scanner, {true});
    assert(!incompatible.diagnostics.empty());

    const auto duplicate_root = fs::temp_directory_path() / "neurogenic-clap-duplicate";
    fs::remove_all(duplicate_root, cleanup_error);
    fs::create_directory(duplicate_root);
    fs::copy_file(fixture, duplicate_root / "duplicate.clap");
    fs::copy_file(fixture, duplicate_root / "duplicate-2.clap");
    fs::copy_file(fixture, duplicate_root / "duplicate-3.clap");
    const auto duplicate = clap::discover({duplicate_root}, scanner, {true});
    assert(duplicate.plugins.empty() && duplicate.diagnostics.size() >= 2);
    const auto unauthorized = clap::discover({duplicate_root}, scanner, {false});
    assert(unauthorized.plugins.empty() && unauthorized.diagnostics.front().code == "scan-unauthorized");
    fs::remove_all(duplicate_root, cleanup_error);

    clap::PreparedPlugin adapter;
    DevicePrepareSpecification spec; spec.maximum_block_size = 64; spec.audio_inputs = 1; spec.audio_outputs = 2;
    DeviceInstanceState state; state.type.value = "clap.org.neurogenic.fixture.gain";
    std::string error;
    assert(!adapter.prepare_clap({"clap", "org.neurogenic.fixture.gain", fixture, "1.0.0", 1, 2, 6, "Fixture", "NEUROGENIC", false}, {}, spec, state, error));
    assert(adapter.prepare_clap({"clap", "org.neurogenic.fixture.gain", CLAP_CALLBACK_PATH, "1.0.0", 1, 2, 6, "Fixture", "NEUROGENIC", true}, {true, true}, spec, state, error));
    assert(adapter.parameters().size() == 1);
    assert(adapter.parameters()[0].id == 42 && adapter.parameters()[0].name == "Gain");
    assert(std::fabs(adapter.normalized_to_plain(0, 0.0) + 1.0) < 0.0001);
    assert(std::fabs(adapter.normalized_to_plain(0, 1.0) - 1.0) < 0.0001);
    error.reserve(64);
    std::atomic<bool> adapter_owner_ready{};
    std::atomic<bool> adapter_owner_release{};
    std::thread adapter_audio([&] {
        adapter.activate();
        adapter_owner_ready.store(true, std::memory_order_release);
        while (!adapter_owner_release.load(std::memory_order_acquire))
            std::this_thread::yield();
        adapter.stop_processing();
    });
    while (!adapter_owner_ready.load(std::memory_order_acquire))
        std::this_thread::yield();
    assert(adapter.ready());
    std::thread wrong_thread([&adapter] { adapter.stop_processing(); });
    wrong_thread.join();
    assert(adapter.ready());
    std::thread wrong_start([&adapter, &error] {
        assert(!adapter.start_processing(error));
    });
    wrong_start.join();
    std::array<float, 64> left{}, right{}, out_left{}, out_right{};
    left.fill(1.0F); right.fill(-1.0F);
    DeviceProcessContext context{left, right, out_left, out_right, {}, {}, {}, 48000};
    // The aggregate above is intentionally avoided by the explicit fields below
    // to keep this test tied to the public context contract.
    context.input_left = left; context.input_right = right; context.output_left = out_left; context.output_right = out_right;
    adapter.process(context);
    assert(std::fabs(out_left[0] - 0.5F) < 0.0001F && std::fabs(out_right[0] + 0.5F) < 0.0001F);
    assert(adapter.rejected_output_events() == 1);
    std::array<DeviceEvent, 2> parameter_events{
        DeviceEvent{DeviceEventType::parameter, 4, 0, {}, {}, 0.75F},
        DeviceEvent{DeviceEventType::parameter, 4, 0, {}, {}, 0.25F}};
    context.events = parameter_events;
    context.output_left = out_left; context.output_right = out_right;
    context.events = {};
    adapter.process(context);
    context.events = parameter_events;
    track_allocations = true;
    callback_allocations.store(0, std::memory_order_relaxed);
    adapter.process(context);
    track_allocations = false;
    assert(callback_allocations.load(std::memory_order_relaxed) == 0);
    assert(std::all_of(out_left.begin(), out_left.begin() + 4,
                       [](float value) { return std::fabs(value - 0.5F) < 0.0001F; }));
    assert(std::all_of(out_left.begin() + 4, out_left.end(),
                       [](float value) { return std::fabs(value - 0.25F) < 0.0001F; }));
    clap::PreparedPlugin independent;
    assert(independent.prepare_clap({"clap", "org.neurogenic.fixture.gain", fixture, "1.0.0", 1, 2, 6, "Fixture", "NEUROGENIC", true}, {true, true}, spec, state, error));
    std::atomic<bool> independent_owner_ready{};
    std::atomic<bool> independent_owner_release{};
    std::thread independent_audio([&] {
        independent.activate();
        independent_owner_ready.store(true, std::memory_order_release);
        while (!independent_owner_release.load(std::memory_order_acquire))
            std::this_thread::yield();
        independent.stop_processing();
    });
    while (!independent_owner_ready.load(std::memory_order_acquire))
        std::this_thread::yield();
    std::array<float, 64> independent_out_left{}, independent_out_right{};
    DeviceEvent independent_parameter{DeviceEventType::parameter, 0, 0, {}, {}, 0.75F};
    DeviceProcessContext independent_context{left, right, independent_out_left, independent_out_right,
                                             std::span<const DeviceEvent>(&independent_parameter, 1), {}, {}, 48000};
    independent.process(independent_context);
    assert(std::fabs(independent_out_left[0] - 0.75F) < 0.0001F);
    independent_owner_release.store(true, std::memory_order_release);
    independent_audio.join();
    independent.deactivate();
    context.events = {};
    adapter.process(context);
    std::array<clap::HostRequest, 4> requests{};
    const auto request_count = adapter.drain_host_requests(requests);
    assert(request_count >= 3 && request_count <= requests.size());
    std::array<bool, 3> saw_request{};
    for (const auto &request : std::span<const clap::HostRequest>(requests).first(3)) {
        saw_request[static_cast<std::size_t>(request.type)] = true;
        assert(!request.supported);
    }
    assert(saw_request[0] && saw_request[1] && saw_request[2]);
    assert(adapter.rejected_host_requests() > 0);
    std::array<float, 64> partition_left{}, partition_right{};
    for (std::size_t offset = 0; offset < 64; offset += 32) {
        context.input_left = std::span<const float>(left).subspan(offset, 32);
        context.input_right = std::span<const float>(right).subspan(offset, 32);
        context.output_left = std::span<float>(partition_left).subspan(offset, 32);
        context.output_right = std::span<float>(partition_right).subspan(offset, 32);
        adapter.process(context);
    }
    assert(partition_left == out_left && partition_right == out_right);
    adapter_owner_release.store(true, std::memory_order_release);
    adapter_audio.join();
    clap::PreparedPlugin instrument;
    DevicePrepareSpecification instrument_spec = spec; instrument_spec.audio_inputs = 0;
    DeviceInstanceState instrument_state; instrument_state.type.value = "clap.org.neurogenic.fixture.instrument";
    assert(instrument.prepare_clap({"clap", "org.neurogenic.fixture.instrument", CLAP_INSTRUMENT_PATH, "1.0.0", 1, 2, 6, "Instrument", "NEUROGENIC", true}, {true, true}, instrument_spec, instrument_state, error));
    assert(instrument.topology().instrument && instrument.topology().audio_inputs == 0);
    std::thread instrument_audio([&] {
        instrument.activate();
    });
    instrument_audio.join();
    std::array<float, 8> instrument_out_left{}, instrument_out_right{};
    DeviceEvent note{DeviceEventType::note_on, 3, 0, {}, {}, 1.0F, 60, 0};
    DeviceProcessContext instrument_context{};
    instrument_context.output_left = instrument_out_left; instrument_context.output_right = instrument_out_right;
    instrument_context.events = std::span<const DeviceEvent>(&note, 1); instrument_context.sample_rate = 48000;
    instrument.process(instrument_context);
    assert(std::all_of(instrument_out_left.begin(), instrument_out_left.begin() + 3,
                       [](float value) { return value == 0.0F; }));
    assert(std::any_of(instrument_out_left.begin() + 3, instrument_out_left.end(),
                       [](float value) { return std::fabs(value) > 0.0001F; }));
    DeviceEvent note_off{DeviceEventType::note_off, 1, 0, {}, {}, 0.0F, 60, 0};
    instrument_context.output_left = instrument_out_left;
    instrument_context.output_right = instrument_out_right;
    instrument_context.events = std::span<const DeviceEvent>(&note_off, 1);
    instrument.process(instrument_context);
    assert(std::all_of(instrument_out_left.begin() + 1, instrument_out_left.end(),
                       [](float value) { return value == 0.0F; }));
    std::thread instrument_stop([&] { instrument.stop_processing(); });
    instrument_stop.join(); instrument.deactivate();
    DeviceRegistry registry;
    if (!clap::register_plugin(
            registry,
            {"clap", "org.neurogenic.fixture.instrument", CLAP_INSTRUMENT_PATH,
             "1.0.0", 1, 2, 6, "Instrument", "NEUROGENIC", true},
            {true, true}, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    const auto *registered = registry.resolve(
        "clap.org.neurogenic.fixture.instrument");
    assert(registered && registered->backend == DeviceBackend::clap_reserved &&
           registered->preparation_factory && !registered->parameters.empty());
    DeviceGraphConfiguration graph_configuration;
    DeviceInstanceConfiguration graph_instrument;
    graph_instrument.category = DeviceCategory::instrument;
    graph_instrument.track = 11;
    graph_instrument.state.type.value = registered->type.value;
    graph_instrument.state.instance.value = 101;
    graph_instrument.state.state_format = registered->state_format;
    graph_configuration.instances.push_back(graph_instrument);
    PreparedDeviceGraph graph;
    DevicePrepareSpecification graph_spec = instrument_spec;
    graph_spec.maximum_block_size = 32;
    assert(graph.prepare(graph_configuration, registry, graph_spec, error));
    std::array<float, 32> graph_left{}, graph_right{};
    DeviceEvent graph_note{DeviceEventType::note_on, 5, 0,
                           DeviceInstanceId{101}, {}, 1.0F, 60,
                           graph.generation()};
    std::thread graph_audio([&] {
        graph.activate();
        graph.process(graph_left, graph_right,
                      std::span<const DeviceEvent>(&graph_note, 1), {}, nullptr);
        graph.deactivate();
    });
    graph_audio.join();
    assert(std::all_of(graph_left.begin(), graph_left.begin() + 5,
                       [](float value) { return value == 0.0F; }));
    assert(std::any_of(graph_left.begin() + 5, graph_left.end(),
                       [](float value) { return std::fabs(value) > 0.0001F; }));
    assert(clap::register_plugin(
        registry,
        {"clap", "org.neurogenic.fixture.gain", CLAP_CALLBACK_PATH,
         "1.0.0", 1, 2, 6, "Gain", "NEUROGENIC", true},
        {true, true}, error));
    const auto *effect = registry.resolve("clap.org.neurogenic.fixture.gain");
    assert(effect && effect->category == DeviceCategory::audio_effect &&
           effect->parameters.size() == 1 &&
           effect->parameters[0].id.value == "clap.param.42" &&
           effect->parameters[0].group == "Fixture" &&
           effect->parameters[0].automatable && !effect->parameters[0].read_only);
    DeviceGraphConfiguration effect_configuration;
    DeviceInstanceConfiguration graph_effect;
    graph_effect.category = DeviceCategory::audio_effect;
    graph_effect.track = 12;
    graph_effect.state.type.value = effect->type.value;
    graph_effect.state.instance.value = 102;
    graph_effect.state.state_format = effect->state_format;
    graph_effect.state.parameter_values.push_back(
        {effect->parameters[0].id, 0.5F});
    effect_configuration.instances.push_back(graph_effect);
    PreparedDeviceGraph effect_graph;
    assert(effect_graph.prepare(effect_configuration, registry, graph_spec, error));
    std::array<float, 32> effect_left{}, effect_right{};
    effect_left.fill(1.0F); effect_right.fill(-1.0F);
    std::thread effect_audio([&] {
        effect_graph.activate();
        effect_graph.process_effects(DeviceRoutingScope::track, DeviceRoutingId{12},
                                     effect_left, effect_right, {}, {});
        effect_graph.deactivate();
    });
    effect_audio.join();
    assert(std::fabs(effect_left[0] - 0.75F) < 0.0001F &&
           std::fabs(effect_right[0] + 0.75F) < 0.0001F);
    std::vector<DeviceInstanceState> effect_states;
    assert(effect_graph.capture_states(effect_states, error) &&
           effect_states.size() == 1 &&
           effect_states[0].parameter_values.size() == 1 &&
           effect_states[0].parameter_values[0].id.value == "clap.param.42" &&
           std::fabs(effect_states[0].parameter_values[0].value - 0.5F) < 0.0001F &&
           effect_states[0].opaque.size() == sizeof(double));
    DeviceInstanceState captured;
    assert(adapter.capture_state(captured, error) && captured.opaque.size() == sizeof(double));
    adapter.deactivate();
    DeviceInstanceState oversized;
    oversized.opaque.resize(DeviceInstanceState::maximum_opaque_bytes + 1);
    assert(!adapter.restore_state(oversized, error) && error == "CLAP state exceeds bounded limit");
    std::cout << "neurogenic.clap-tests.v1 passed\n";
}
