#include "neurogenic/application/control.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace neurogenic;
namespace {
void require(bool value, const std::string &message) {
    if (!value) throw std::runtime_error(message);
}
void execute(ApplicationService &application, std::string id,
             std::map<std::string, ApplicationValue> arguments = {}) {
    const auto result = application.execute(
        {std::move(id), std::move(arguments), "capture-test", 0});
    require(result.accepted, result.error);
}
void duplex(AudioEngine &engine, std::size_t blocks, float left_value,
            float right_value) {
    std::array<float, 64> left{}, right{}, input{};
    for (std::size_t frame = 0; frame < 32; ++frame) {
        input[frame * 2] = left_value;
        input[frame * 2 + 1] = right_value;
    }
    for (std::size_t block = 0; block < blocks; ++block) {
        left.fill(0); right.fill(0);
        engine.process_duplex({left.data(), 32}, {right.data(), 32}, input, 2);
    }
}
} // namespace

int main() try {
    AudioEngine engine{48000, 64};
    TimelineService timeline([&](const Timeline &value, std::string &error) {
        return engine.queue_timeline(value, error);
    });
    SampleManager samples{engine};
    ApplicationService application{engine, timeline, samples};

    execute(application, "capture.source-select.v1",
            {{"source", std::string("physical-input")},
             {"source_id", std::int64_t{0}}});
    duplex(engine, 8, 0.25F, -0.5F);
    auto state = application.snapshot();
    require(state.live_capture.source == "physical-input" &&
                state.live_capture.source_available &&
                state.live_capture.valid_end - state.live_capture.valid_begin == 256,
            "offline physical input did not feed application rolling capture");

    execute(application, "capture.retain-request.v1",
            {{"region", std::int64_t{0}}, {"frames", std::int64_t{128}},
             {"identity", std::int64_t{101}}});
    duplex(engine, 1, 0.25F, -0.5F);
    state = application.snapshot();
    require(state.live_capture.operation_status[0] == "completed" &&
                state.live_capture.retained_identity[0] == 101 &&
                state.live_capture.retained_frames[0] == 128,
            "application did not distinguish accepted and completed retention");
    execute(application, "capture.retain-request.v1",
            {{"region", std::int64_t{1}}, {"frames", std::int64_t{64}},
             {"identity", std::int64_t{201}}});
    execute(application, "capture.retain-cancel.v1",
            {{"region", std::int64_t{1}}});
    duplex(engine, 1, 0.75F, -0.125F);
    require(application.snapshot().live_capture.operation_status[1] == "canceled",
            "application cancellation was not callback-acknowledged");
    duplex(engine, 4, 0.75F, -0.125F);
    execute(application, "capture.retain-request.v1",
            {{"region", std::int64_t{1}}, {"frames", std::int64_t{64}},
             {"identity", std::int64_t{202}}});
    duplex(engine, 1, 0.75F, -0.125F);
    require(application.snapshot().live_capture.retained_identity[1] == 202,
            "independent retained region B did not complete");

    execute(application, "track.create.v1",
            {{"track_id", std::int64_t{1}}, {"name", std::string("Live grains")},
             {"length", std::int64_t{ticks_per_quarter * 4}}});
    execute(application, "device.instrument-set.v1",
            {{"track_id", std::int64_t{1}},
             {"type_id", std::string("synth.granular.v1")},
             {"instance_id", std::int64_t{900}}});
    std::array<float, 64> output_left{}, output_right{};
    engine.process(output_left, output_right);
    (void)application.snapshot();
    execute(application, "device.capture-region-assign.v1",
            {{"instance_id", std::int64_t{900}},
             {"slot_id", std::string("cloud-a.sample")},
             {"region", std::int64_t{0}}});
    engine.process(output_left, output_right);
    state = application.snapshot();
    require(!state.generic_devices.instances.empty() &&
                !state.generic_devices.instances[0].assets.empty() &&
                (state.generic_devices.instances[0].assets[0].value & (1ULL << 63U)),
            "volatile retained region was not bound through the device graph");
    execute(application, "device.capture-region-assign.v1",
            {{"instance_id", std::int64_t{900}},
             {"slot_id", std::string("cloud-b.sample")},
             {"region", std::int64_t{1}}});
    engine.process(output_left, output_right);
    (void)application.snapshot();

    auto note = application.execute(
        {"instrument.note-on.v1",
         {{"note", std::int64_t{60}}, {"velocity", 1.0},
          {"instance_id", std::int64_t{900}}}, "capture-test", 1});
    require(note.accepted, note.error);
    double energy{};
    for (int block = 0; block < 16; ++block) {
        output_left.fill(0); output_right.fill(0);
        engine.process(output_left, output_right);
        for (std::size_t frame = 0; frame < output_left.size(); ++frame)
            energy += std::abs(output_left[frame]) + std::abs(output_right[frame]);
    }
    require(std::isfinite(energy) && energy > 1e-4,
            "retained capture binding produced no granular PCM");
    execute(application, "instrument.note-off.v1",
            {{"note", std::int64_t{60}}, {"instance_id", std::int64_t{900}}});

    const auto root = std::filesystem::temp_directory_path() /
        ("neurogenic-live-capture-" + std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    const auto wav = root / "retained-a.wav";
    execute(application, "capture.commit-to-library.v1",
            {{"region", std::int64_t{0}}, {"sample_slot", std::int64_t{3}},
             {"path", wav.string()}});
    samples.wait_idle();
    for (int attempt = 0; attempt < 16 &&
         application.snapshot().live_capture.commit_pending; ++attempt)
        engine.process(output_left, output_right);
    state = application.snapshot();
    require(state.live_capture.commit_status == "completed" &&
                samples.active_sample({3}) && std::filesystem::exists(wav),
            "retained region was not acknowledged into SampleManager");

    execute(application, "capture.source-select.v1",
            {{"source", std::string("track-post-fader")},
             {"source_id", std::int64_t{9999}}});
    engine.process(output_left, output_right);
    state = application.snapshot();
    require(!state.live_capture.source_available &&
                state.live_capture.valid_begin == state.live_capture.valid_end,
            "removed or unavailable source did not invalidate its history generation");

    // Saving a volatile binding is intentionally rejected. Replacing it with
    // the committed persistent sample makes normal project persistence safe.
    auto volatile_save = application.execute(
        {"project.save-as.v1", {{"path", (root / "volatile-project").string()}},
         "capture-test", 2});
    require(!volatile_save.accepted &&
                volatile_save.error.find("volatile capture bindings") !=
                    std::string::npos,
            "volatile capture binding was silently serialized");
    execute(application, "device.asset-assign.v1",
            {{"instance_id", std::int64_t{900}},
             {"slot_id", std::string("cloud-a.sample")},
             {"sample_slot", std::int64_t{3}}});
    engine.process(output_left, output_right);
    (void)application.snapshot();
    execute(application, "device.asset-assign.v1",
            {{"instance_id", std::int64_t{900}},
             {"slot_id", std::string("cloud-b.sample")},
             {"sample_slot", std::int64_t{3}}});
    engine.process(output_left, output_right);
    (void)application.snapshot();
    execute(application, "project.save-as.v1",
            {{"path", (root / "persistent-project").string()}});

    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    samples.shutdown();
    std::cout << "live capture application tests passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
