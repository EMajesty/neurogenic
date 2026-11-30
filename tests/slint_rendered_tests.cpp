#include "neurogenic/audio/engine.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/timeline/edit.hpp"
#include "neurogenic/ui/slint_adapter.hpp"
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv) {
    using namespace neurogenic;
    try {
        if (argc != 4)
            throw std::runtime_error("expected width height screenshot-path");
        AudioEngine engine{48'000, 64};
        SampleManager samples{engine};
        Timeline timeline_data;
        timeline_data.tracks.push_back({1, "Rendered Track"});
        timeline_data.tracks.front().pattern.length =
            ticks_per_quarter * 4 + ticks_per_quarter / 4;
        timeline_data.tracks.front().pattern.events.push_back(
            {1, ticks_per_quarter * 4, MusicalEventType::note, 60, 0.8F,
             ticks_per_quarter / 4});
        auto rendered_second_track = timeline_data.tracks.front();
        rendered_second_track.id = 2;
        rendered_second_track.name = "Rendered Track 2";
        rendered_second_track.pattern.events.clear();
        timeline_data.tracks.push_back(std::move(rendered_second_track));
        PatternDefinition rendered_pattern;
        rendered_pattern.id = 70;
        rendered_pattern.name = "Rendered Pattern";
        rendered_pattern.length = ticks_per_quarter * 4;
        rendered_pattern.tracks.push_back(
            {1, timeline_data.tracks.front().pattern});
        timeline_data.arrangement.patterns.push_back(rendered_pattern);
        timeline_data.arrangement.launch_slots.push_back(
            {77, 1, LaunchSourceType::pattern, 70, LaunchBehavior::loop,
             LaunchQuantization::bar});
        timeline_data.arrangement.launch_slots.back().logical_position = 0;
        TimelineService timeline([&](const Timeline &value, std::string &error) {
            if (!engine.queue_timeline(value, error)) return false;
            std::array<float, 64> left{}, right{};
            engine.process(left, right);
            return true;
        }, timeline_data);
        ApplicationService application(engine, timeline, samples);
        SlintOptions options;
        options.width = std::stoi(argv[1]);
        options.height = std::stoi(argv[2]);
        options.interaction_test = true;
        options.screenshot_path = argv[3];
        SlintSetupRuntimeSnapshot setup;
        setup.revision = 1;
        setup.controllers.push_back({"rendered.surface", "midi",
            "Rendered disconnected surface", "rendered.profile", "MIDI",
            "Disconnected", {}, "Editable offline", false, true, false});
        setup.profiles.push_back({"rendered.profile", "Rendered profile",
            "generic-midi", "Valid", "rendered.surface", false, true,
            true, false});
        SlintSetupMappingItem mapping{"rendered.surface", "encoder.1",
            "Port 1 / Ch 1 / 74", "Absolute CC", 0, false, false};
        mapping.port = 1;
        mapping.channel = 0;
        mapping.number = 74;
        mapping.midi_mode = MidiControlMode::cc_absolute;
        mapping.target_label = "Synth cutoff";
        setup.mappings.push_back(mapping);
        options.setup.snapshot = [&] { return setup; };
        options.setup.profile_action =
            [&](std::string_view action, std::string_view id,
                std::string_view value, std::string_view, std::string &error) {
                if (action != "rename" || id != "rendered.profile" ||
                    value != "Generated profile") {
                    error = "unexpected generated profile operation";
                    return false;
                }
                setup.profiles.front().name = std::string(value);
                ++setup.revision;
                return true;
            };
        options.setup.set_midi_binding = [&](std::string_view endpoint,
                                              std::size_t index,
                                              MidiControlBinding binding,
                                              std::string &error) {
            if (endpoint != "rendered.surface" || index != 0) {
                error = "unexpected generated mapping target";
                return false;
            }
            setup.mappings[0].port = binding.port;
            setup.mappings[0].channel = binding.channel;
            setup.mappings[0].number = binding.number;
            setup.mappings[0].midi_mode = binding.mode;
            setup.mappings[0].control_id = binding.control_id;
            ++setup.revision;
            return true;
        };
        options.setup.set_controller_binding =
            [&](std::string_view endpoint, std::size_t index,
                ControlBinding binding, std::string &error) {
                if (endpoint != "rendered.surface" || index != 0 ||
                    (binding.parameter_id.empty() && binding.action_id.empty() &&
                     binding.semantic.empty())) {
                    error = "invalid generated semantic target";
                    return false;
                }
                ++setup.revision;
                return true;
            };
        options.setup.begin_midi_learn =
            [](std::string_view, std::string_view, std::string_view,
               std::string &) { return true; };
        options.setup.cancel_midi_learn =
            [](std::string_view, std::string &) { return true; };
        options.setup.confirm_midi_learn =
            [](std::string_view, std::string &) { return true; };
        bool frontend_ready{};
        options.frontend_ready = [&] { frontend_ready = true; };
        std::string error;
        if (run_slint_frontend(application, options, error) != 0)
            throw std::runtime_error(error);
        if (!frontend_ready)
            throw std::runtime_error(
                "frontend readiness was not acknowledged after initialization");
        if (!std::filesystem::exists(options.screenshot_path) ||
            std::filesystem::file_size(options.screenshot_path) < 1024)
            throw std::runtime_error("render artifact is empty");
        const auto publication = slint_publication_diagnostics();
        if (publication.model_creations == 0 ||
            publication.model_row_updates == 0)
            throw std::runtime_error("generated models were not incrementally published");
        std::cout << "neurogenic.slint-rendered-tests.v1 passed "
                  << options.width << 'x' << options.height
                  << " model_creations=" << publication.model_creations
                  << " model_resets=" << publication.model_resets
                  << " model_row_updates=" << publication.model_row_updates << '\n';
        samples.shutdown();
        return 0;
    } catch (const std::exception &exception) {
        std::cerr << "slint rendered test failed: " << exception.what() << '\n';
        return 1;
    }
}
