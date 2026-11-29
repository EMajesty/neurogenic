#include "neurogenic/application/control.hpp"
#include "neurogenic/application/controller_session.hpp"
#include "neurogenic/application/reference_controller.hpp"
#include "neurogenic/audio/engine.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/timeline/edit.hpp"
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace neurogenic;
namespace {
void require(bool value, const std::string &message) {
    if (!value) throw std::runtime_error(message);
}
CommandResult run(ApplicationService &application, std::string action,
                  std::map<std::string, ApplicationValue> arguments = {}) {
    const auto label = action;
    auto result = application.execute(
        {std::move(action), std::move(arguments), "checkpoint-test", 0});
    require(result.accepted, label + ": " + result.error);
    return result;
}
double render_energy(AudioEngine &engine, std::size_t blocks = 24) {
    std::array<float, 64> left{}, right{};
    double energy{};
    for (std::size_t block = 0; block < blocks; ++block) {
        engine.process(left, right);
        for (std::size_t frame = 0; frame < left.size(); ++frame)
            energy += std::abs(left[frame]) + std::abs(right[frame]);
    }
    return energy;
}
double timeline_energy(const Timeline &timeline) {
    AudioEngine rendered(48'000, 64);
    rendered.set_sample(
        Sample{48'000, 1, std::vector<float>(256, 0.35F)});
    std::string error;
    require(rendered.queue_timeline(timeline, error), error);
    return render_energy(rendered);
}
ControllerInput button(std::string id, bool pressed, std::uint64_t sequence) {
    return {std::move(id), pressed ? 1.0 : 0.0, 0.0, pressed, sequence, 1};
}
}

int main() try {
    Timeline initial;
    Track first{11, "Checkpoint sample"};
    first.pattern.length = ticks_per_quarter * 4;
    first.pattern.events.push_back(
        MusicalEvent{1, 0, MusicalEventType::note, 36, 1.0F,
                     ticks_per_quarter});
    Track second{22, "Checkpoint synth"};
    second.instrument_id = std::string(subtractive_instrument_id);
    second.instrument_instance_id = 2;
    second.pattern.length = ticks_per_quarter * 4;
    second.pattern.events.push_back(
        MusicalEvent{2, ticks_per_quarter, MusicalEventType::note, 60, 0.8F,
                     ticks_per_quarter});
    initial.tracks = {first, second};
    initial.arrangement.patterns.push_back(
        {101, "Checkpoint A", ticks_per_quarter * 4, 4, 4,
         {{11, first.pattern}, {22, second.pattern}}, {}});
    auto alternate = first.pattern;
    alternate.events[0].pitch = 48;
    initial.arrangement.patterns.push_back(
        {202, "Checkpoint B", ticks_per_quarter * 4, 4, 4,
         {{11, alternate}, {22, second.pattern}}, {}});
    initial.arrangement.active_pattern = 101;
    initial.arrangement.playback_mode = TimelinePlaybackMode::live_pattern;
    initial.arrangement.launch_quantization = LaunchQuantization::quarter;

    AudioEngine engine(48'000, 64);
    engine.set_sample(Sample{48'000, 1, std::vector<float>(256, 0.35F)});
    TimelineService timeline([&](const Timeline &value, std::string &error) {
        return engine.queue_timeline(value, error);
    }, initial);
    SampleManager samples(engine);
    ApplicationService application(engine, timeline, samples);
    MidiOutputScheduler midi;
    engine.set_midi_output_scheduler(&midi);
    std::array<float, 64> empty{};
    engine.process(empty, empty);
    engine.process(empty, empty);

    auto result = application.execute({"performance.checkpoint-restore.v1", {}});
    require(!result.accepted && result.error.find("empty") != std::string::npos,
            "empty checkpoint restore was not rejected");
    require(!application.snapshot().project_dirty,
            "initial checkpoint fixture was unexpectedly dirty");
    run(application, "transport.stop.v1");
    run(application, "performance.checkpoint-capture.v1");
    run(application, "performance.checkpoint-restore.v1");
    require(!application.snapshot().project_dirty,
            "no-op checkpoint restore dirtied a clean project");
    if (application.snapshot().performance_checkpoint.pending)
        run(application, "pattern.launch.v1",
            {{"id", std::int64_t{101}}, {"queued", false}});
    engine.process(empty, empty);
    engine.process(empty, empty);
    run(application, "performance.checkpoint-clear.v1");

    run(application, "performance.bank-create.v1",
        {{"bank", std::int64_t{990}}, {"name", std::string("Checkpoint test")}});
    run(application, "performance.bank-select.v1", {{"bank", std::int64_t{990}}});
    const auto performance_bank =
        application.snapshot().performance_banks.active_bank;
    run(application, "performance.action-assign.v1",
        {{"bank", static_cast<std::int64_t>(performance_bank)},
         {"assignment", std::int64_t{9901}}, {"position", std::int64_t{4}},
         {"secondary", false},
         {"action_id", std::string("performance.checkpoint-capture.v1")},
         {"behavior", std::string("one-shot")},
         {"label", std::string("Checkpoint capture")}});
    run(application, "performance.action-assign.v1",
        {{"bank", static_cast<std::int64_t>(performance_bank)},
         {"assignment", std::int64_t{9902}}, {"position", std::int64_t{6}},
         {"secondary", false},
         {"action_id", std::string("performance.checkpoint-clear.v1")},
         {"behavior", std::string("one-shot")},
         {"label", std::string("Checkpoint clear")}});
    engine.process(empty, empty);
    (void)application.snapshot();

    ControllerSession controller(application, reference_controller_v2_descriptor(),
                                 reference_controller_v2_profile(), "checkpoint-v2");
    std::string controller_error;
    std::uint64_t input_sequence{1};
    require(controller.input(button("page.1", true, input_sequence++),
                             controller_error), controller_error);
    require(controller.input(button("page.1", false, input_sequence++),
                             controller_error), controller_error);
    controller.observe(application.snapshot(), true);
    const auto checkpoint_context = resolve_controller_context(
        application.snapshot(), controller.state().context,
        controller.state().modifiers);
    require(checkpoint_context[12].action_id ==
                "performance.checkpoint-capture.v1",
            "Performance F5 did not resolve the checkpoint action in context " +
                controller.state().context);
    require(checkpoint_context[12].active,
            "Performance F5 checkpoint action resolved unavailable");
    require(controller.input(button("function.5", true, input_sequence++),
                             controller_error), controller_error);
    for (const auto &queued : application.dispatch_pending())
        require(queued.accepted, queued.error);
    require(application.snapshot().performance_checkpoint.captured,
            "reference controller Performance F5 press did not capture a checkpoint");
    require(controller.input(button("function.5", false, input_sequence++),
                             controller_error), controller_error);
    require(application.snapshot().performance_checkpoint.captured,
            "reference controller Performance F5 did not capture a checkpoint");
    require(controller.input(button("function.7", true, input_sequence++),
                             controller_error), controller_error);
    require(controller.input(button("function.7", false, input_sequence++),
                             controller_error), controller_error);
    for (const auto &queued : application.dispatch_pending())
        require(queued.accepted, queued.error);
    require(!application.snapshot().performance_checkpoint.captured,
            "reference controller Performance F7 did not clear the checkpoint");

    run(application, "macro.create.v1",
        {{"name", std::string("Checkpoint macro")},
         {"owner", std::string("project")}, {"value", 0.2}});
    const auto macro_id = application.snapshot().performance_macros.macros.front().id;
    run(application, "macro.assignment-set.v1",
        {{"macro_id", static_cast<std::int64_t>(macro_id)},
         {"destination", std::string("synth.gain")},
         {"minimum", 0.1}, {"maximum", 0.9},
         {"curve", std::string("linear")},
         {"polarity", std::string("unipolar")}, {"steps", std::int64_t{2}}});
    engine.process(empty, empty);
    run(application, "macro.scene-capture.v1",
        {{"name", std::string("Checkpoint scene")}});
    const auto scene_id = application.snapshot().performance_macros.scenes.front().id;
    run(application, "macro.scene-select.v1",
        {{"id", static_cast<std::int64_t>(scene_id)}});
    run(application, "track.solo-set.v1",
        {{"track_id", std::int64_t{11}}, {"enabled", true}});

    const auto history_before_capture = application.snapshot().undo_depth;
    const auto dirty_before_capture = application.snapshot().project_dirty;
    run(application, "performance.checkpoint-capture.v1");
    auto state = application.snapshot();
    require(state.performance_checkpoint.captured &&
                state.performance_checkpoint.compatible &&
                state.performance_checkpoint.track_count == 2 &&
                state.performance_checkpoint.macro_count == 1 &&
                state.performance_checkpoint.selected_scene == scene_id,
            "checkpoint did not expose its bounded captured state");
    require(state.undo_depth == history_before_capture,
            "checkpoint capture entered musical history");
    require(state.project_dirty == dirty_before_capture,
            "checkpoint capture changed project dirty state");

    run(application, "track.mute-toggle.v1", {{"track_id", std::int64_t{11}}});
    run(application, "track.solo-clear.v1");
    run(application, "macro.value-set.v1",
        {{"id", static_cast<std::int64_t>(macro_id)}, {"value", 0.9}});
    run(application, "step.toggle.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{22}},
         {"step", std::int64_t{2}}, {"velocity", 0.5}});
    engine.process(empty, empty);
    const auto events_after_edit =
        timeline.snapshot().timeline.tracks[1].pattern.events.size();
    const auto history_before_restore = application.snapshot().undo_depth;
    const auto midi_before = midi.sent();
    run(application, "performance.checkpoint-restore.v1");
    engine.process(empty, empty);
    state = application.snapshot();
    require(!state.tracks[0].muted && state.tracks[0].solo &&
                !state.tracks[1].solo,
            "checkpoint did not restore mute and additive solo state");
    require(std::abs(state.performance_macros.macros.front().value - 0.2F) < 1e-6F,
            "checkpoint did not restore the macro value");
    require(state.selected_performance_scene == scene_id,
            "checkpoint did not restore stable scene selection");
    require(timeline.snapshot().timeline.tracks[1].pattern.events.size() ==
                events_after_edit,
            "checkpoint incorrectly reverted musical event content");
    require(state.undo_depth == history_before_restore,
            "checkpoint restore created a second history operation");
    require(midi.sent() == midi_before,
            "checkpoint restore replayed stale external MIDI ownership");

    run(application, "edit.undo.v1");
    engine.process(empty, empty);
    state = application.snapshot();
    require(!state.tracks[0].muted && state.tracks[0].solo &&
                std::abs(state.performance_macros.macros.front().value - 0.2F) <
                    1e-6F,
            "Undo after checkpoint restore resurrected obsolete performance state");
    require(timeline.snapshot().timeline.tracks[1].pattern.events.size() + 1 ==
                events_after_edit,
            "Undo after checkpoint restore did not retain musical history semantics");
    run(application, "edit.redo.v1");
    engine.process(empty, empty);
    state = application.snapshot();
    require(!state.tracks[0].muted && state.tracks[0].solo &&
                std::abs(state.performance_macros.macros.front().value - 0.2F) <
                    1e-6F &&
                timeline.snapshot().timeline.tracks[1].pattern.events.size() ==
                    events_after_edit,
            "Redo after checkpoint restore overwrote performance state or musical content");

    run(application, "pattern.launch.v1",
        {{"id", std::int64_t{202}}, {"queued", false}});
    engine.process(empty, empty);
    (void)application.snapshot();
    run(application, "transport.play.v1");
    engine.process(empty, empty);
    const auto transport_before_restore = engine.frame_position();
    run(application, "performance.checkpoint-restore.v1");
    state = application.snapshot();
    require(state.performance_checkpoint.pending &&
                timeline.snapshot().timeline.arrangement.queued_pattern == 101,
            "playing restore did not use the existing quantized launch authority");
    for (int block = 0; block < 400; ++block)
        engine.process(empty, empty);
    state = application.snapshot();
    require(!state.performance_checkpoint.pending &&
                timeline.snapshot().timeline.arrangement.active_pattern == 101 &&
                engine.frame_position() > transport_before_restore,
            "quantized restore did not converge without rewinding transport");

    const auto restored_energy = timeline_energy(timeline.snapshot().timeline);
    require(restored_energy > 0.01, "restored checkpoint produced no audible PCM: " +
                                      std::to_string(restored_energy));
    run(application, "track.mute-toggle.v1", {{"track_id", std::int64_t{11}}});
    run(application, "track.mute-toggle.v1", {{"track_id", std::int64_t{22}}});
    engine.process(empty, empty);
    const auto muted_energy = timeline_energy(timeline.snapshot().timeline);
    require(muted_energy < restored_energy * 0.05,
            "mute experiment did not produce a distinguishable PCM state");
    run(application, "performance.checkpoint-restore.v1");
    engine.process(empty, empty);
    const auto repeated_energy = timeline_energy(timeline.snapshot().timeline);
    require(repeated_energy > restored_energy * 0.8,
            "repeated restore did not deterministically recover audible state");

    run(application, "track.solo-clear.v1");
    run(application, "macro.value-set.v1",
        {{"id", static_cast<std::int64_t>(macro_id)}, {"value", 0.9}});
    std::size_t admitted{};
    std::string pressure_error;
    const auto pressure_timeline = timeline.snapshot().timeline;
    while (engine.queue_timeline(pressure_timeline, pressure_error)) ++admitted;
    require(admitted != 0 && pressure_error.find("full") != std::string::npos,
            "test did not create deterministic timeline publication pressure");
    result = application.execute({"performance.checkpoint-restore.v1", {}});
    require(!result.accepted,
            "checkpoint restore unexpectedly succeeded under publication pressure");
    for (int block = 0; block < 8; ++block) engine.process(empty, empty);
    state = application.snapshot();
    const auto mixer_after_recovery = engine.mixer_state().configuration;
    const auto first_channel = std::find_if(
        mixer_after_recovery.tracks.begin(),
        mixer_after_recovery.tracks.begin() + mixer_after_recovery.track_count,
        [](const auto &channel) { return channel.track == 11; });
    require(!state.tracks[0].solo &&
                std::abs(state.performance_macros.macros.front().value - 0.9F) <
                    1e-6F &&
                first_channel != mixer_after_recovery.tracks.begin() +
                                     mixer_after_recovery.track_count &&
                !first_channel->solo,
            "failed multi-domain restore diverged application and engine state");
    run(application, "performance.checkpoint-restore.v1");
    engine.process(empty, empty);

    run(application, "event-recording.mode-set.v1",
        {{"mode", std::string("musical-events")}});
    run(application, "event-recording.arm.v1",
        {{"pattern_id", std::int64_t{101}}, {"track_id", std::int64_t{11}}});
    require(!application.snapshot().performance_checkpoint.restore_available,
            "recording conflict was not projected as checkpoint unavailable");
    result = application.execute({"performance.checkpoint-restore.v1", {}});
    require(!result.accepted && result.error.find("recording") != std::string::npos,
            "active recording ownership did not reject checkpoint restore");
    run(application, "event-recording.cancel.v1");

    run(application, "performance.checkpoint-capture.v1");
    const auto assignment_id = application.snapshot()
                                   .performance_macros.macros.front()
                                   .assignments.front().id;
    run(application, "macro.assignment-update.v1",
        {{"macro_id", static_cast<std::int64_t>(macro_id)},
         {"assignment_id", static_cast<std::int64_t>(assignment_id)},
         {"destination", std::string("synth.gain")},
         {"minimum", 0.2}, {"maximum", 0.8},
         {"curve", std::string("s-curve")},
         {"polarity", std::string("unipolar")},
         {"steps", std::int64_t{2}}});
    result = application.execute({"performance.checkpoint-restore.v1", {}});
    require(!result.accepted &&
                result.error.find("assignment changed") != std::string::npos,
            "changed macro range/curve remained checkpoint-compatible");
    run(application, "macro.delete.v1",
        {{"id", static_cast<std::int64_t>(macro_id)}});
    const auto before_rejected = application.snapshot();
    result = application.execute({"performance.checkpoint-restore.v1", {}});
    require(!result.accepted && result.error.find("macro structure") !=
                                    std::string::npos,
            "stale stable macro target was not rejected atomically");
    const auto after_rejected = application.snapshot();
    require(after_rejected.tracks.size() == before_rejected.tracks.size() &&
                after_rejected.tracks.front().muted ==
                    before_rejected.tracks.front().muted,
            "incompatible restore partially mutated performance state");

    run(application, "performance.checkpoint-clear.v1");
    require(!application.snapshot().performance_checkpoint.captured,
            "checkpoint clear retained transient contents");
    result = application.execute({"performance.checkpoint-restore.v1", {}});
    require(!result.accepted, "restore after clear unexpectedly succeeded");
    run(application, "performance.checkpoint-capture.v1");

    const auto saved_path = std::filesystem::temp_directory_path() /
                            "neurogenic-task-099-checkpoint.ngp";
    std::error_code filesystem_error;
    std::filesystem::remove_all(saved_path, filesystem_error);
    run(application, "project.save-as.v1",
        {{"path", saved_path.string()}, {"name", std::string("Checkpoint")}});
    require(!application.snapshot().project_dirty,
            "save fixture did not establish a clean project");
    AudioEngine reopened_engine(48'000, 64);
    TimelineService reopened_timeline(
        [&](const Timeline &value, std::string &message) {
            return reopened_engine.queue_timeline(value, message);
        });
    SampleManager reopened_samples(reopened_engine);
    ApplicationService reopened(reopened_engine, reopened_timeline,
                                reopened_samples);
    run(reopened, "project.open.v1",
        {{"path", saved_path.string()}, {"discard", true}});
    require(!reopened.snapshot().performance_checkpoint.captured,
            "project persistence recreated a transient checkpoint");
    require(reopened_timeline.snapshot().timeline.tracks[1].pattern.events.size() ==
                events_after_edit,
            "checkpoint workflow lost preserved musical content on reopen");
    std::filesystem::remove_all(saved_path, filesystem_error);
    reopened_samples.shutdown();

    run(application, "pattern.launch.v1",
        {{"id", std::int64_t{202}}, {"queued", false}});
    engine.process(empty, empty);
    run(application, "performance.checkpoint-restore.v1");
    require(application.snapshot().performance_checkpoint.pending,
            "project replacement fixture did not own a pending restore");
    run(application, "pattern.launch.v1",
        {{"id", std::int64_t{202}}, {"queued", false}});
    require(!application.snapshot().performance_checkpoint.pending &&
                application.snapshot().performance_checkpoint.status ==
                    "restore-superseded" &&
                (timeline.snapshot().timeline.arrangement.queued_pattern == 202 ||
                 timeline.snapshot().timeline.arrangement.active_pattern == 202),
            "explicit launch did not supersede pending checkpoint restoration");
    run(application, "performance.checkpoint-restore.v1");
    require(application.snapshot().performance_checkpoint.pending,
            "repeated restoration did not re-establish captured launch target");
    engine.process(empty, empty);
    engine.process(empty, empty);
    run(application, "project.new.v1",
        {{"name", std::string("Replacement")}, {"discard", true}});
    require(!application.snapshot().performance_checkpoint.captured &&
                application.snapshot().performance_checkpoint.status == "invalidated",
            "project replacement did not invalidate the transient checkpoint");

    engine.set_midi_output_scheduler(nullptr);
    std::cout << "performance checkpoint tests passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << "performance checkpoint test failure: " << error.what() << '\n';
    return 1;
}
