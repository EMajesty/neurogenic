#include "support/scenario_harness.hpp"
#include <algorithm>
#include <iostream>

using namespace neurogenic;
using namespace neurogenic::testing;
namespace {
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

ScenarioRegistry scenarios() {
    ScenarioRegistry registry;
    registry.add({"empty-project-lifecycle", "commit", empty_project});
    registry.add({"sample-playback", "commit", sample_playback});
    registry.add({"sequencer-timing", "commit", sequencer_timing});
    registry.add({"controller-navigation", "commit", controller_navigation});
    registry.add({"undo-redo-persistence", "commit", undo_persistence});
    registry.add({"native-granular-smoke", "commit", granular_smoke});
    return registry;
}
}

int main(int argc, char **argv) {
    std::string selection = "all"; bool group{}, list{}, machine{true};
    std::uint64_t seed = 1;
    auto output = std::filesystem::temp_directory_path() / "neurogenic-scenario-artifacts";
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--list") list = true;
        else if (argument == "--scenario" && i + 1 < argc) selection = argv[++i];
        else if (argument == "--group" && i + 1 < argc) { selection = argv[++i]; group = true; }
        else if (argument == "--seed" && i + 1 < argc) seed = std::stoull(argv[++i]);
        else if (argument == "--output" && i + 1 < argc) output = argv[++i];
        else if (argument == "--human") machine = false;
        else { std::cerr << "unknown scenario option: " << argument << '\n'; return 2; }
    }
    const auto registry = scenarios();
    if (list) {
        for (const auto &scenario : registry.all())
            std::cout << scenario.name << '\t' << scenario.group << '\n';
        return 0;
    }
    return registry.run(selection, group, seed, output, machine);
}
