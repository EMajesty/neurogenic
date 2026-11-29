#include "neurogenic/application/control.hpp"
#include "neurogenic/application/controller_session.hpp"
#include "neurogenic/application/reference_controller.hpp"
#include "neurogenic/audio/engine.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/timeline/edit.hpp"
#include "neurogenic/timeline/arrangement.hpp"
#include "neurogenic/timeline/io.hpp"
#include "neurogenic/timeline/playback.hpp"
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace neurogenic;
namespace {
void require(bool value, const std::string &message) {
    if (!value) throw std::runtime_error(message);
}
CommandResult run(ApplicationService &application, std::string action,
                  std::map<std::string, ApplicationValue> arguments = {}) {
    auto result = application.execute(
        {std::move(action), std::move(arguments), "timing-test", 0});
    require(result.accepted, result.error);
    return result;
}
const MusicalEvent &event(const Timeline &timeline, EventId id) {
    const auto found = std::find_if(timeline.tracks[0].pattern.events.begin(),
        timeline.tracks[0].pattern.events.end(),
        [=](const auto &candidate) { return candidate.id == id; });
    require(found != timeline.tracks[0].pattern.events.end(), "event missing");
    return *found;
}
}

int main() try {
    constexpr MusicalTick length = ticks_per_quarter * 4;
    require(timing_grid_ticks(TimingGrid::eighth) == 480 &&
                timing_grid_ticks(TimingGrid::sixteenth) == 240 &&
                timing_grid_ticks(TimingGrid::thirty_second) == 120 &&
                timing_grid_ticks(TimingGrid::eighth_triplet) == 320 &&
                timing_grid_ticks(TimingGrid::sixteenth_triplet) == 160 &&
                timing_grid_ticks(TimingGrid::thirty_second_triplet) == 80,
            "canonical straight/triplet grids changed");
    require(quantized_tick(240, length, TimingGrid::sixteenth, 100) == 240 &&
                quantized_tick(257, length, TimingGrid::sixteenth, 0) == 257 &&
                quantized_tick(257, length, TimingGrid::sixteenth, 100) == 240 &&
                quantized_tick(257, length, TimingGrid::sixteenth, 50) == 248 &&
                quantized_tick(120, length, TimingGrid::sixteenth, 100) == 240 &&
                quantized_tick(80, length, TimingGrid::sixteenth_triplet, 100) == 160 &&
                quantized_tick(length - 10, length, TimingGrid::sixteenth, 100) == 0 &&
                quantized_tick(std::numeric_limits<MusicalTick>::max() - 2,
                               std::numeric_limits<MusicalTick>::max() - 1,
                               TimingGrid::sixteenth, 100) == 0,
            "integer quantization or upward tie policy changed");

    Timeline initial;
    Track track{1, "Timing"};
    track.pattern.length = length;
    MusicalEvent note{1, 257, MusicalEventType::note, 36, 0.8F, 120};
    note.trigger_probability = 0.75F;
    note.trigger_condition = TriggerCondition::every_nth_loop;
    note.condition_n = note.condition_m = 3;
    note.ratchet_count = 2;
    track.pattern.events.push_back(note);
    MusicalEvent other{2, 721, MusicalEventType::note, 40, 0.6F, 180};
    track.pattern.events.push_back(other);
    initial.tracks.push_back(track);
    Track second_track{2, "Second timing track"};
    second_track.pattern.length = length;
    initial.tracks.push_back(second_track);
    MusicalPattern reusable_a{length, {
        MusicalEvent{10, 257, MusicalEventType::note, 48, 0.7F, 120}}};
    MusicalPattern reusable_b{length, {
        MusicalEvent{11, 499, MusicalEventType::note, 52, 0.7F, 120}}};
    initial.arrangement.patterns.push_back(
        {10, "Whole pattern", length, 4, 4,
         {{1, reusable_a}, {2, reusable_b}}, {}});

    AudioEngine engine(48'000, 64);
    engine.set_sample(Sample{48'000, 1, std::vector<float>(128, 0.5F)});
    TimelineService timeline([&](const Timeline &value, std::string &error) {
        return engine.queue_timeline(value, error);
    }, initial);
    SampleManager samples(engine);
    ApplicationService application(engine, timeline, samples);
    const auto history_before = application.snapshot().undo_depth;
    run(application, "timing.quantize.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{1}},
         {"event_id", std::int64_t{1}}, {"scope", std::string("selection")},
         {"grid", std::string("1/16")}, {"strength", std::int64_t{100}}});
    engine.process({}, {});
    auto snapshot = timeline.snapshot().timeline;
    require(event(snapshot, 1).tick == 257 && event(snapshot, 1).timing.quantized &&
                effective_event_tick(event(snapshot, 1), snapshot.tracks[0].pattern) == 240 &&
                event(snapshot, 1).trigger_probability == 0.75F &&
                event(snapshot, 1).ratchet_count == 2,
            "post-recording quantization was destructive or lost metadata");
    run(application, "timing.quantize.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{1}},
         {"event_id", std::int64_t{1}}, {"scope", std::string("selection")},
         {"grid", std::string("1/8T")}, {"strength", std::int64_t{50}}});
    engine.process({}, {});
    snapshot = timeline.snapshot().timeline;
    require(event(snapshot, 1).tick == 257 &&
                effective_event_tick(event(snapshot, 1), snapshot.tracks[0].pattern) == 289,
            "grid/strength change cumulatively quantized the effective tick");
    run(application, "timing.microtiming-set.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{1}},
         {"event_id", std::int64_t{1}}, {"offset", std::int64_t{-9}}});
    engine.process({}, {});
    snapshot = timeline.snapshot().timeline;
    require(effective_event_tick(event(snapshot, 1), snapshot.tracks[0].pattern) == 280,
            "manual microtiming was not applied after quantization");
    run(application, "timing.configure.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{1}},
         {"input_enabled", true}, {"input_grid", std::string("1/16")},
         {"input_strength", std::int64_t{75}},
         {"swing_grid", std::string("1/16")},
         {"swing_amount", std::int64_t{50}}});
    engine.process({}, {});
    snapshot = timeline.snapshot().timeline;
    require(effective_event_tick(event(snapshot, 1), snapshot.tracks[0].pattern) == 340,
            "quantization, swing and microtiming order changed");
    require(application.snapshot().undo_depth == history_before + 4,
            "timing edits did not produce coherent history entries");
    run(application, "edit.undo.v1"); engine.process({}, {});
    require(timeline.snapshot().timeline.tracks[0].pattern.timing.swing_amount == 0,
            "timing undo did not restore pattern timing");
    run(application, "edit.redo.v1"); engine.process({}, {});
    require(timeline.snapshot().timeline.tracks[0].pattern.timing.swing_amount == 50,
            "timing redo did not restore pattern timing");

    run(application, "timing.restore.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{1}},
         {"event_id", std::int64_t{1}}, {"scope", std::string("selection")}});
    engine.process({}, {});
    snapshot = timeline.snapshot().timeline;
    require(!event(snapshot, 1).timing.quantized &&
                event(snapshot, 1).timing.microtiming == 0 &&
                event(snapshot, 1).tick == 257,
            "restore did not recover authoritative authored timing");
    run(application, "timing.quantize.v1",
        {{"pattern_id", std::int64_t{0}}, {"track_id", std::int64_t{1}},
         {"scope", std::string("track")}, {"grid", std::string("1/32")},
         {"strength", std::int64_t{100}}});
    engine.process({}, {});
    snapshot = timeline.snapshot().timeline;
    require(event(snapshot, 1).timing.quantized &&
                event(snapshot, 2).timing.quantized,
            "pattern-track quantization did not cover its note events");
    run(application, "timing.quantize.v1",
        {{"pattern_id", std::int64_t{10}}, {"scope", std::string("pattern")},
         {"grid", std::string("1/16T")}, {"strength", std::int64_t{75}}});
    engine.process({}, {});
    snapshot = timeline.snapshot().timeline;
    const auto &whole = snapshot.arrangement.patterns.front();
    require(whole.tracks.size() == 2 &&
                whole.tracks[0].pattern.events[0].timing.quantized &&
                whole.tracks[1].pattern.events[0].timing.quantized,
            "whole reusable-pattern quantization did not cover every track");

    auto prepared = snapshot;
    auto &prepared_event = prepared.tracks[0].pattern.events[0];
    prepared_event.timing = {TimingGrid::sixteenth, 100, 0, true};
    prepared_event.trigger_probability = 1.0F;
    prepared_event.trigger_condition = TriggerCondition::always;
    prepared_event.ratchet_count = 1;
    prepared.tracks[0].pattern.timing.swing_amount = 0;
    PlaybackPlan plan;
    std::string error;
    require(compile_timeline(prepared, plan, error), error);
    const auto note_on = std::find_if(plan.events.begin(), plan.events.end(),
        [](const auto &value) { return value.id == 1 &&
            value.type == MusicalEventType::note_on; });
    require(note_on != plan.events.end() && note_on->tick == 240,
            "prepared scheduler did not use the effective event tick");
    TimelineScheduler scheduler(48'000);
    scheduler.set_plan(&plan, 0);
    std::array<TimelineScheduledEvent, 32> scheduled{};
    const auto count = scheduler.schedule(0, 7000, scheduled);
    const auto dispatch = std::find_if(scheduled.begin(), scheduled.begin() + count,
        [](const auto &value) { return value.id == 1 &&
            value.type == MusicalEventType::note_on; });
    require(dispatch != scheduled.begin() + count && dispatch->frame == 6000,
            "scheduler frame for quantized event is not sample-aligned");
    AudioEngine pcm_engine(48'000, 64);
    pcm_engine.set_sample(Sample{48'000, 1, std::vector<float>(64, 0.5F)});
    require(pcm_engine.queue_timeline(prepared, error), error);
    std::array<float, 64> left{}, right{};
    std::uint64_t first_audible = std::numeric_limits<std::uint64_t>::max();
    while (pcm_engine.callback_frame_position() < 6'100) {
        left.fill(0); right.fill(0);
        const auto start = pcm_engine.callback_frame_position();
        pcm_engine.process(left, right);
        for (std::size_t index = 0; index < left.size(); ++index)
            if (first_audible == std::numeric_limits<std::uint64_t>::max() &&
                std::abs(left[index]) > 0.001F)
                first_audible = start + index;
    }
    require(first_audible == 6000,
            "quantized prepared timeline did not produce PCM at frame 6000");

    Timeline song_source;
    Track song_track{1, "Song timing"};
    song_track.pattern.length = length;
    song_source.tracks.push_back(song_track);
    MusicalPattern song_pattern{length, {
        MusicalEvent{20, 240, MusicalEventType::note, 55, 0.8F, 120}}};
    song_pattern.timing.swing_amount = 50;
    song_source.arrangement.patterns.push_back(
        {20, "Swung", length, 4, 4, {{1, song_pattern}}, {}});
    song_source.arrangement.playback_mode = TimelinePlaybackMode::song;
    song_source.arrangement.song_end = length;
    song_source.arrangement.clips.push_back(
        {1, 20, 0, length, false, 0, 1.0F, true});
    Timeline materialized;
    require(materialize_arrangement(song_source, materialized, error), error);
    require(materialized.tracks[0].pattern.events[0].tick == 300 &&
                materialized.tracks[0].pattern.timing.swing_amount == 0,
            "song materialization did not apply swing exactly once");
    PlaybackPlan song_plan;
    require(compile_timeline(materialized, song_plan, error), error);
    const auto song_note = std::find_if(song_plan.events.begin(), song_plan.events.end(),
        [](const auto &value) { return value.id != 0 &&
            value.type == MusicalEventType::note_on; });
    require(song_note != song_plan.events.end() && song_note->tick == 300,
            "prepared song playback applied swing more than once");

    const auto file = std::filesystem::temp_directory_path() /
        "neurogenic-task-098g-timing.ngt";
    save_timeline(prepared, file);
    const auto loaded = load_timeline(file);
    std::filesystem::remove(file);
    require(event(loaded, 1).timing.quantized &&
                loaded.tracks[0].pattern.timing.input_quantization &&
                effective_event_tick(event(loaded, 1), loaded.tracks[0].pattern) == 240,
            "timing metadata did not survive save/reopen");

    const auto profile = reference_controller_v2_profile();
    const auto binding = [&](std::string_view action, bool shifted) {
        return std::any_of(profile.bindings.begin(), profile.bindings.end(),
            [&](const auto &value) { return value.control_id == "transport.quant" &&
                value.action_id == action && value.shift == shifted; });
    };
    require(binding("timing.quantization-open.v1", false) &&
                binding("timing.swing-open.v1", true),
            "reference QUANT/SWING bindings are incomplete");
    ControllerSession controller(application,
        reference_controller_v2_descriptor(), profile, "timing-controller");
    require(controller.valid(), "reference controller timing session invalid");
    require(controller.input({"transport.quant", 1, 0, true, 1, 1}, error), error);
    (void)application.dispatch_pending();
    require(application.snapshot().interaction.subview == "quantization",
            "physical QUANT did not enter shared timing interaction");
    require(controller.input({"parameter.1", 1, 0, false, 2, 1}, error), error);
    (void)application.dispatch_pending();
    require(application.snapshot().musical_timing.input_grid == "1/32",
            "physical contextual encoder did not adjust the quantization grid");
    require(controller.input({"transport.quant", 0, 0, false, 3, 1}, error), error);
    require(controller.input({"edit.shift", 1, 0, true, 4, 1}, error), error);
    require(controller.input({"transport.quant", 1, 0, true, 5, 1}, error), error);
    (void)application.dispatch_pending();
    require(application.snapshot().interaction.subview == "swing",
            "physical SHIFT+QUANT did not enter shared swing interaction");
    samples.shutdown();
    std::cout << "neurogenic.timing-workflow-tests.v1 passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
