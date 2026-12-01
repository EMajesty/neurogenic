#include "support/scenario_harness.hpp"
#include "support/virtual_peripherals.hpp"
#include "support/declarative_workflow.hpp"
#include <algorithm>
#include <iostream>
#include <sstream>

using namespace neurogenic;
using namespace neurogenic::testing;
namespace {
std::string result_json_escape(std::string_view input) {
    std::ostringstream out;
    for (const unsigned char value : input) switch (value) {
    case '"': out << "\\\""; break; case '\\': out << "\\\\"; break;
    case '\b': out << "\\b"; break; case '\f': out << "\\f"; break;
    case '\n': out << "\\n"; break; case '\r': out << "\\r"; break;
    case '\t': out << "\\t"; break;
    default: if (value < 0x20) { const char *digits = "0123456789abcdef";
        out << "\\u00" << digits[value >> 4] << digits[value & 15]; } else out << char(value);
    }
    return out.str();
}
void accepted(ScenarioContext &scenario, const CommandResult &result,
              std::string action) {
    scenario.require(result.accepted, std::move(action), "accepted", result.error);
}
void new_project(ScenarioContext &scenario, ApplicationFixture &fixture,
                 std::string name = "Scenario") {
    accepted(scenario, fixture.command("project.new.v1", {{"name", name}}), "new project");
    (void)fixture.advance_frames(128);
}
void create_track(ScenarioContext &scenario, ApplicationFixture &fixture,
                  TrackId id, std::string instrument = std::string(sample_instrument_id),
                  InstrumentInstanceId instance = default_synth_instance_id) {
    accepted(scenario, fixture.command("track.create.v1",
        {{"track_id", std::int64_t(id)}, {"name", std::string("Scenario track")},
         {"length", std::int64_t(ticks_per_quarter * 4)},
         {"instrument_id", std::move(instrument)},
         {"instance_id", std::int64_t(instance)}}), "create track");
    (void)fixture.advance_frames(128);
}

void empty_project(ScenarioContext &scenario) {
    scenario.step("construct isolated application");
    ApplicationFixture fixture({.seed = scenario.seed});
    new_project(scenario, fixture, "Empty lifecycle");
    scenario.step("advance stopped transport and save");
    const auto stopped_tick = fixture.application().snapshot().transport_tick;
    (void)fixture.advance_duration(std::chrono::milliseconds(25));
    scenario.require(fixture.application().snapshot().transport_tick == stopped_tick,
                     "stopped transport remains stopped");
    const auto project = fixture.root() / "empty.ngp"; std::string error;
    scenario.require(fixture.save_as(project, "Empty lifecycle", error), "save project", {}, error);
    scenario.step("reopen in independent fixture");
    ApplicationFixture restored({.seed = scenario.seed + 1});
    scenario.require(restored.open(project, error), "open project", {}, error);
    const auto state = restored.application().snapshot();
    scenario.require(!state.project_loading && !state.project_saving &&
                     !state.history_pending && state.project_name == "Empty lifecycle",
                     "clean reopened ownership");
}

void sample_playback(ScenarioContext &scenario) {
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    create_track(scenario, fixture, 1);
    std::filesystem::path wav; std::string error;
    scenario.step("generate and import deterministic sample through SampleManager authority");
    scenario.require(fixture.generate_sample("sample.wav", 4096, 1, 220, wav, error),
                     "generate sample", {}, error);
    scenario.require(fixture.import_sample({0}, wav, error), "import sample", {}, error);
    accepted(scenario, fixture.command("track.select.v1", {{"track_id", std::int64_t(1)}}),
             "select sample track");
    scenario.step("trigger and release through production instrument actions");
    accepted(scenario, fixture.command("instrument.note-on.v1",
        {{"note", std::int64_t(60)}, {"velocity", 1.0},
         {"instance_id", std::int64_t(default_synth_instance_id)}}), "note on");
    auto pcm = fixture.advance_frames(2048);
    accepted(scenario, fixture.command("instrument.note-off.v1",
        {{"note", std::int64_t(60)},
         {"instance_id", std::int64_t(default_synth_instance_id)}}), "note off");
    auto tail = fixture.advance_frames(8192);
    scenario.require(pcm.frames() == 2048 && pcm.finite() && pcm.rms() > 1e-5,
                     "audible finite sample PCM");
    scenario.require(tail.finite(), "finite sample retirement");
}

PcmCapture timed_render(std::uint64_t seed, std::vector<std::size_t> partitions) {
    ApplicationFixture fixture({.callback_partitions = std::move(partitions), .seed = seed});
    ScenarioContext internal{"timed-render", seed, {}}; new_project(internal, fixture);
    create_track(internal, fixture, 1, std::string(subtractive_instrument_id), 1);
    accepted(internal, fixture.command("track.select.v1", {{"track_id", std::int64_t(1)}}), "select");
    accepted(internal, fixture.command("track.note-target-set.v1", {{"note", std::int64_t(60)}}), "target");
    accepted(internal, fixture.command("step.toggle.v1",
        {{"step", std::int64_t(2)}, {"velocity", 1.0},
         {"duration_ticks", std::int64_t(ticks_per_quarter / 4)}}), "step");
    accepted(internal, fixture.command("transport.restart.v1"), "restart");
    return fixture.advance_beats(2.0);
}
void sequencer_timing(ScenarioContext &scenario) {
    scenario.step("render identical sequence with regular and irregular callbacks");
    const auto regular = timed_render(scenario.seed, {64});
    const auto irregular = timed_render(scenario.seed, {31, 127, 5, 89});
    scenario.require(regular.frames() == 48'000 && regular.finite(), "exact two-beat frame count");
    scenario.require(regular.first_non_silent().has_value(), "sequencer PCM onset exists");
    scenario.require(regular.equals(irregular, 1e-6F),
                     "callback partition independent musical PCM");
}

void controller_navigation(ScenarioContext &scenario) {
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    std::string error; scenario.step("navigate and hold SHIFT through ControllerSession");
    scenario.require(fixture.controller_input("page.2", 1, true, error), "page press", {}, error);
    scenario.require(fixture.controller_input("page.2", 0, false, error), "page release", {}, error);
    scenario.require(fixture.application().snapshot().interaction.destination == "sequencer",
                     "shared page destination");
    scenario.require(fixture.controller_input("edit.shift", 1, true, error), "shift press", {}, error);
    scenario.require(fixture.controller_state().modifiers.shift, "held SHIFT ownership");
    scenario.require(fixture.controller_input("pad.1", 1, true, error), "pad press", {}, error);
    scenario.require(fixture.controller_input("pad.1", 0, false, error), "pad release", {}, error);
    scenario.require(fixture.controller_input("edit.shift", 0, false, error), "shift release", {}, error);
    const auto pcm = fixture.advance_frames(256);
    scenario.require(pcm.rms() == 0.0, "selection gesture did not trigger a musical note");
}

void undo_persistence(ScenarioContext &scenario) {
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture, "History");
    create_track(scenario, fixture, 7, std::string(subtractive_instrument_id), 7);
    const auto authored = fixture.application().snapshot();
    scenario.require(authored.tracks.size() == 1 && authored.can_undo, "authoring created history");
    accepted(scenario, fixture.command("edit.undo.v1"), "undo"); (void)fixture.advance_frames(128);
    scenario.require(fixture.application().snapshot().tracks.empty(), "undo track creation");
    accepted(scenario, fixture.command("edit.redo.v1"), "redo"); (void)fixture.advance_frames(128);
    scenario.require(fixture.application().snapshot().tracks.size() == 1, "redo track creation");
    const auto project = fixture.root() / "history.ngp"; std::string error;
    scenario.require(fixture.save_as(project, "History", error), "save history project", {}, error);
    ApplicationFixture restored({.seed = scenario.seed + 1});
    scenario.require(restored.open(project, error), "fresh reopen", {}, error);
    scenario.require(restored.application().snapshot().tracks.size() == 1,
                     "persisted authored track");
}

void granular_smoke(ScenarioContext &scenario) {
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    create_track(scenario, fixture, 9, std::string(subtractive_instrument_id), 9);
    scenario.step("assign production granular device through acknowledged graph authoring");
    accepted(scenario, fixture.command("device.instrument-set.v1",
        {{"track_id", std::int64_t(9)}, {"type_id", std::string("synth.granular.v1")},
         {"instance_id", std::int64_t(900)}}), "assign granular instrument");
    (void)fixture.advance_frames(256); std::string diagnostic;
    scenario.require(fixture.wait_for_idle(diagnostic), "granular graph acknowledgement", {}, diagnostic);
    accepted(scenario, fixture.command("instrument.note-on.v1",
        {{"note", std::int64_t(60)}, {"velocity", 1.0}, {"instance_id", std::int64_t(900)}}),
        "granular note on");
    accepted(scenario, fixture.command("instrument.note-on.v1",
        {{"note", std::int64_t(64)}, {"velocity", 0.8}, {"instance_id", std::int64_t(900)}}),
        "overlapping granular note on");
    const auto pcm = fixture.advance_frames(1024);
    scenario.require(pcm.finite() && pcm.rms() == 0.0,
        "missing-assets granular placeholder is finite silence");
    accepted(scenario, fixture.command("transport.panic.v1"), "granular PANIC");
    scenario.require(fixture.advance_frames(256).rms() == 0.0, "granular PANIC retirement");
    // TEST-001 deliberately records the production gap: ApplicationService has
    // no stable device-asset binding action, so two-cloud audible authoring
    // cannot be proven without bypassing the application authority.
}

void controller_baseline(ScenarioContext &scenario) {
    scenario.step("negotiate baseline Reference Controller V2 over production framing");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture); std::string error;
    scenario.require(controller.connect(error), "protocol 1.3 negotiation", {}, error);
    scenario.require(controller.protocol_state().protocol_minor == 3 &&
        controller.protocol_state().inventory_valid && controller.protocol_state().input_state_valid,
        "baseline inventory and state synchronization");
}
void controller_optional(ScenarioContext &scenario) {
    scenario.step("negotiate independent protocol 1.4 optional capabilities");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture, ReferenceV2Personality::push_and_rgb);
    std::string error; scenario.require(controller.connect(error), "protocol 1.4 negotiation", {}, error);
    const auto state = controller.protocol_state();
    scenario.require(state.protocol_minor == 4 && state.optional_push_inventory_valid &&
        state.optional_rgb_inventory_valid, "optional capability negotiation");
    scenario.require(controller.push_encoder(1, error), "optional encoder push", {}, error);
}
void controller_parameter(ScenarioContext &scenario) {
    scenario.step("adjust an authored parameter and observe protocol feedback");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture, ReferenceV2Personality::push_and_rgb);
    std::string error; scenario.require(controller.connect(error), "controller connect", {}, error);
    scenario.require(controller.tap("page.4", error), "Sound page", {}, error);
    (void)fixture.process_control_cycle();
    const auto before = std::get<double>(fixture.application().parameters().get("synth.cutoff")->current_value);
    scenario.require(controller.rotate("parameter.1", 2, error), "P1 protocol rotate", {}, error);
    (void)fixture.process_control_cycle();
    const auto after = std::get<double>(fixture.application().parameters().get("synth.cutoff")->current_value);
    controller.publish_feedback();
    scenario.require(before != after && controller.last_led(NG_V2_PARAMETER_1).has_value(),
                     "authoritative parameter and LED feedback");
}
void controller_modifier(ScenarioContext &scenario) {
    scenario.step("exercise ordered modifier and pad ownership");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture); std::string error;
    scenario.require(controller.connect(error), "controller connect", {}, error);
    scenario.require(controller.press("edit.shift", error) && controller.press("pad.1", error) &&
        controller.release("pad.1", error) && controller.release("edit.shift", error),
        "SHIFT pad ordering", {}, error);
    (void)fixture.process_control_cycle();
    scenario.require(!controller.session_state().modifiers.shift && fixture.advance_frames(128).rms() == 0,
                     "modifier release and selection silence");
}
void controller_disconnect_note(ScenarioContext &scenario) {
    scenario.step("disconnect while a production pad-owned note is held");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    create_track(scenario, fixture, 1, std::string(subtractive_instrument_id), 1);
    accepted(scenario, fixture.command("track.select.v1", {{"track_id", std::int64_t(1)}}), "select track");
    VirtualReferenceController controller(fixture); std::string error;
    accepted(scenario, fixture.command("pad.mode-select.v1", {{"mode", std::string("pad")}}), "pad mode");
    scenario.require(controller.connect(error) && controller.tap("page.4", error),
        "protocol Sound navigation", {}, error);
    (void)fixture.process_control_cycle();
    scenario.require(controller.press("pad.1", error), "protocol pad note-on", {}, error);
    (void)fixture.process_control_cycle(); const auto active = fixture.advance_frames(256);
    controller.disconnect(); (void)fixture.process_control_cycle();
    scenario.require(controller.reconnect(error), "controller reconnect", {}, error);
    const auto tail = fixture.advance_frames(48'000);
    const auto retired = fixture.advance_frames(1024);
    scenario.require(active.finite() && tail.finite() && retired.rms() < 1e-7 &&
        !controller.session_state().modifiers.shift,
                     "disconnect ownership reconciliation");
}
void controller_recovery(ScenarioContext &scenario) {
    scenario.step("inject fragmented corrupt protocol data and recover");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture); std::string error;
    scenario.require(controller.connect(error), "controller connect", {}, error);
    const auto invalid = controller.invalid_frames();
    scenario.require(controller.deliver({ControllerMessageType::heartbeat, 99,
        std::vector<std::uint8_t>(8)}, {.fragments = {1, 2}, .corrupt_crc = true}, error),
        "corrupt-frame delivery", {}, error);
    scenario.observe(fixture, ScenarioInputBoundary::protocol_controller,
        "controller.corrupt-heartbeat", "deliver fragmented corrupt frame",
        {{"fragments", "1,2"}, {"corrupt_crc", "true"},
         {"delivered_bytes", std::to_string(controller.delivered_bytes().size())}},
        "decoder-rejected");
    scenario.require(controller.invalid_frames() > invalid && controller.synchronize(error) &&
        controller.tap("page.2", error), "protocol rejection and recovery", {}, error);
}
void controller_pressure(ScenarioContext &scenario) {
    scenario.step("reject bounded transport pressure and preserve PANIC");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture, ReferenceV2Personality::baseline_1_3, 16);
    std::string error;
    scenario.require(controller.connect(error), "controller connect", {}, error);
    controller.publish_feedback(false);
    const bool backpressured = controller.protocol_state().feedback_revision !=
        fixture.application().snapshot().revision;
    for (std::size_t pass = 0; pass < 256 &&
         controller.protocol_state().feedback_revision != fixture.application().snapshot().revision;
         ++pass) {
        (void)controller.drain_feedback(); controller.publish_feedback(false);
    }
    (void)controller.drain_feedback(); controller.publish_feedback(false);
    scenario.require(backpressured &&
        controller.protocol_state().feedback_revision == fixture.application().snapshot().revision,
        "bounded feedback queue convergence");
    scenario.require(!controller.deliver({ControllerMessageType::heartbeat, 3,
        std::vector<std::uint8_t>(8)}, {.fragments = {1}, .maximum_delivered_bytes = 4}, error),
        "bounded transport pressure rejection");
    accepted(scenario, fixture.command("transport.panic.v1"), "PANIC after pressure");
    scenario.require(controller.synchronize(error), "post-pressure synchronization", {}, error);
}
void midi_note_lifecycle(ScenarioContext &scenario) {
    scenario.step("play and release the production synth through MidiMapper");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    create_track(scenario, fixture, 1, std::string(subtractive_instrument_id), default_synth_instance_id);
    accepted(scenario, fixture.command("track.select.v1", {{"track_id", std::int64_t(1)}}), "select track");
    VirtualMidiEndpoint midi(fixture, 1, "keyboard"); std::string error;
    scenario.require(midi.connect(error) && midi.note_on(0, 60, 110, 1, error), "MIDI note-on", {}, error);
    const auto audio = fixture.advance_frames(512);
    scenario.require(midi.note_on(0, 60, 0, 2, error), "zero-velocity note-off", {}, error);
    scenario.require(audio.finite() && audio.rms() > 0, "audible production MIDI note");
}
void midi_multiple_endpoints(ScenarioContext &scenario) {
    scenario.step("retain overlapping equal-pitch ownership from two MIDI ports");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    create_track(scenario, fixture, 1, std::string(subtractive_instrument_id), default_synth_instance_id);
    accepted(scenario, fixture.command("track.select.v1", {{"track_id", std::int64_t(1)}}), "select track");
    VirtualMidiEndpoint a(fixture, 1, "a"), b(fixture, 2, "b"); std::string error;
    scenario.require(a.connect(error) && b.connect(error) && a.note_on(0, 60, 100, 1, error) &&
        b.note_on(0, 60, 100, 2, error), "independent MIDI note ownership", {}, error);
    scenario.require(fixture.advance_frames(256).rms() > 0, "overlapping MIDI endpoints audible");
    a.disconnect();
    const auto remaining = fixture.advance_frames(256);
    scenario.require(remaining.rms() > 0,
        "disconnect released first endpoint but retained second endpoint ownership");
    scenario.require(b.note_off(0, 60, 0, 4, error), "second endpoint release", {}, error);
}
void midi_clock(ScenarioContext &scenario) {
    scenario.step("drive production external transport and clock following");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    accepted(scenario, fixture.command("midi.clock-source-set.v1", {{"source", std::string("external")}}), "external clock");
    VirtualMidiEndpoint midi(fixture, 1, "clock"); std::string error;
    scenario.require(midi.connect(error) && midi.realtime(0xfa, 1, error), "MIDI Start", {}, error);
    for (std::uint64_t i = 0; i < 12; ++i) {
        scenario.require(midi.realtime(0xf8, 20'833'333ULL * (i + 1), error), "MIDI Clock", {}, error);
        (void)fixture.advance_frames(64);
    }
    scenario.require(fixture.engine().external_clock_state().available &&
        midi.realtime(0xfc, 300'000'000, error), "clock acquisition and Stop", {}, error);
}
void mixed_inputs(ScenarioContext &scenario) {
    scenario.step("combine protocol controller and MIDI ownership");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    VirtualReferenceController controller(fixture); VirtualMidiEndpoint midi(fixture, 1, "keyboard");
    std::string error; scenario.require(controller.connect(error) && midi.connect(error), "mixed peripherals", {}, error);
    scenario.require(controller.press("edit.shift", error) && midi.note_on(0, 64, 100, 1, error) &&
        controller.release("edit.shift", error) && midi.note_off(0, 64, 0, 2, error),
        "independent controller and MIDI release", {}, error);
    (void)fixture.advance_frames(128);
    scenario.require(!controller.session_state().modifiers.shift, "controller modifier not stuck");
}
void midi_output(ScenarioContext &scenario) {
    scenario.step("observe sequenced output from the production MIDI scheduler");
    ApplicationFixture fixture({.seed = scenario.seed}); new_project(scenario, fixture);
    create_track(scenario, fixture, 3, std::string(external_midi_instrument_id), 3);
    accepted(scenario, fixture.command("track.select.v1", {{"track_id", std::int64_t(3)}}), "select MIDI track");
    accepted(scenario, fixture.command("track.midi-destination-set.v1",
        {{"port", std::int64_t(2)}, {"channel", std::int64_t(3)}}), "MIDI destination");
    accepted(scenario, fixture.command("track.note-target-set.v1", {{"note", std::int64_t(60)}}), "note target");
    accepted(scenario, fixture.command("step.toggle.v1", {{"step", std::int64_t(0)},
        {"duration_ticks", std::int64_t(120)}}), "MIDI step");
    accepted(scenario, fixture.command("transport.restart.v1"), "transport restart");
    (void)fixture.advance_frames(8'000);
    VirtualMidiEndpoint observer(fixture, 1, "output-observer"); std::string error;
    scenario.require(observer.connect(error), "output observer", {}, error);
    const auto output = observer.drain_output();
    scenario.require(std::any_of(output.begin(), output.end(), [](const auto &packet) {
        return packet.port == 2 && (packet.bytes[0] & 0xf0) == 0x90 && (packet.bytes[0] & 0x0f) == 2;
    }), "sequenced MIDI output identity");
}

ScenarioRegistry scenarios() {
    ScenarioRegistry registry;
    registry.add({"empty-project-lifecycle", "commit", empty_project});
    registry.add({"sample-playback", "commit", sample_playback});
    registry.add({"sequencer-timing", "commit", sequencer_timing});
    registry.add({"controller-navigation", "commit", controller_navigation});
    registry.add({"undo-redo-persistence", "commit", undo_persistence});
    registry.add({"native-granular-smoke", "commit", granular_smoke});
    registry.add({"controller-baseline-negotiation", "peripheral", controller_baseline});
    registry.add({"controller-optional-capabilities", "peripheral", controller_optional});
    registry.add({"controller-page-parameter", "peripheral", controller_parameter});
    registry.add({"controller-modifier-pad", "peripheral", controller_modifier});
    registry.add({"controller-disconnect-note", "peripheral", controller_disconnect_note});
    registry.add({"controller-protocol-recovery", "peripheral", controller_recovery});
    registry.add({"controller-queue-pressure", "peripheral", controller_pressure});
    registry.add({"midi-note-lifecycle", "peripheral", midi_note_lifecycle});
    registry.add({"midi-overlapping-endpoints", "peripheral", midi_multiple_endpoints});
    registry.add({"midi-transport-clock", "peripheral", midi_clock});
    registry.add({"controller-midi-interaction", "peripheral", mixed_inputs});
    registry.add({"midi-output", "peripheral", midi_output});
    return registry;
}
}

int main(int argc, char **argv) {
    std::string selection = "all"; bool group{}, list{}, machine{true};
    std::uint64_t seed = 1;
    std::optional<std::uint64_t> workflow_seed;
    std::optional<std::vector<std::size_t>> workflow_partitions;
    std::filesystem::path workflow_path;
    bool validate_workflows{}, list_workflows{};
    auto output = std::filesystem::temp_directory_path() / "neurogenic-scenario-artifacts";
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--list") list = true;
        else if (argument == "--scenario" && i + 1 < argc) selection = argv[++i];
        else if (argument == "--group" && i + 1 < argc) { selection = argv[++i]; group = true; }
        else if (argument == "--seed" && i + 1 < argc) { seed = std::stoull(argv[++i]); workflow_seed = seed; }
        else if (argument == "--output" && i + 1 < argc) output = argv[++i];
        else if ((argument == "--workflow" || argument == "--workflow-directory") && i + 1 < argc)
            workflow_path = argv[++i];
        else if (argument == "--validate-workflows") validate_workflows = true;
        else if (argument == "--list-workflows") list_workflows = true;
        else if (argument == "--id" && i + 1 < argc) { selection = argv[++i]; group = false; }
        else if (argument == "--partitions" && i + 1 < argc) {
            std::vector<std::size_t> values; std::stringstream input(argv[++i]); std::string value;
            while (std::getline(input, value, ',')) values.push_back(std::stoull(value));
            if (values.empty() || std::any_of(values.begin(), values.end(), [](auto value) { return value == 0; })) {
                std::cerr << "callback partitions must be nonzero\n"; return 2;
            }
            workflow_partitions = std::move(values);
        }
        else if (argument == "--human") machine = false;
        else { std::cerr << "unknown scenario option: " << argument << '\n'; return 2; }
    }
    if (!workflow_path.empty()) {
        std::string discovery_error; const auto files = discover_workflows(workflow_path, discovery_error);
        if (!discovery_error.empty()) { std::cerr << discovery_error << '\n'; return 2; }
        std::vector<DeclarativeWorkflow> workflows; bool valid = true;
        for (const auto &file : files) {
            DeclarativeWorkflow workflow; WorkflowDiagnostic diagnostic;
            if (!load_workflow(file, workflow, diagnostic)) {
                valid = false; std::cerr << diagnostic.message() << '\n'; continue;
            }
            if (std::any_of(workflows.begin(), workflows.end(), [&](const auto &existing) {
                    return existing.identity == workflow.identity;
                })) {
                valid = false; std::cerr << file << ": $.id: duplicate workflow identity\n";
                continue;
            }
            if (list_workflows) std::cout << workflow.identity << '\t' << workflow.group << '\t'
                                          << workflow.source.string() << '\n';
            workflows.push_back(std::move(workflow));
        }
        if (!valid || files.empty()) return valid ? 2 : 1;
        if (validate_workflows || list_workflows) {
            std::cout << "neurogenic.workflow.validation.v1 valid=" << workflows.size() << '\n';
            return 0;
        }
        std::size_t selected{}, passed{}, operations{}, assertions{};
        for (const auto &workflow : workflows) {
            if (selection != "all" && (group ? workflow.group != selection : workflow.identity != selection)) continue;
            ++selected; const auto result = run_workflow(workflow, output, workflow_seed, workflow_partitions);
            operations += result.operations; assertions += result.assertions;
            if (result.passed) ++passed;
            std::cout << "{\"schema\":\"neurogenic.workflow-result.v1\",\"workflow\":\""
                      << workflow.identity << "\",\"status\":\""
                      << (result.passed ? "passed" : "failed") << "\",\"operations\":"
                      << result.operations << ",\"assertions\":" << result.assertions;
            if (!result.diagnostic.empty()) std::cout << ",\"diagnostic\":\""
                                                       << result_json_escape(result.diagnostic) << '"';
            std::cout << "}\n";
        }
        if (!selected) { std::cerr << "no declarative workflow matched selection\n"; return 2; }
        std::cout << "neurogenic.workflow.summary.v1 passed=" << passed << " selected=" << selected
                  << " operations=" << operations << " assertions=" << assertions << '\n';
        return passed == selected ? 0 : 1;
    }
    const auto registry = scenarios();
    if (list) {
        for (const auto &scenario : registry.all())
            std::cout << scenario.name << '\t' << scenario.group << '\n';
        return 0;
    }
    return registry.run(selection, group, seed, output, machine);
}
