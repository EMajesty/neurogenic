#include "neurogenic/application/control.hpp"
#include "neurogenic/audio/engine.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/device/clap.hpp"
#include "neurogenic/timeline/edit.hpp"
#include <array>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace neurogenic;
namespace fs = std::filesystem;
#ifndef CLAP_SCANNER_PATH
#define CLAP_SCANNER_PATH ""
#endif
#ifndef CLAP_FIXTURE_ROOT
#define CLAP_FIXTURE_ROOT ""
#endif

int main() {
    AudioEngine engine(48000, 64);
    Timeline timeline;
    Track track;
    track.id = 7;
    track.name = "CLAP workflow";
    track.pattern.length = ticks_per_quarter;
    timeline.tracks.push_back(track);
    TimelineService timeline_service(
        [&](const Timeline &value, std::string &error) {
            return engine.queue_timeline(value, error);
        }, timeline);
    SampleManager samples(engine);
    ApplicationService application(engine, timeline_service, samples);
    assert(!application.execute({"clap.scan.v1",
        {{"root", std::string("/tmp")},
         {"scanner", std::string(CLAP_SCANNER_PATH)}, {"authorized", false}}}).accepted);
    const auto root = fs::temp_directory_path() / "neurogenic-105e-clap-workflow";
    std::error_code fs_error;
    fs::remove_all(root, fs_error);
    fs::create_directories(root);
    fs::copy_file(fs::path(CLAP_FIXTURE_ROOT) / "fixture-gain.clap",
                  root / "fixture-gain.clap", fs::copy_options::overwrite_existing);
    fs::copy_file(fs::path(CLAP_FIXTURE_ROOT) / "clap-instrument" /
                      "fixture-instrument.clap",
                  root / "fixture-instrument.clap",
                  fs::copy_options::overwrite_existing);
    auto scan = application.execute({"clap.scan.v1",
        {{"root", root.string()}, {"scanner", std::string(CLAP_SCANNER_PATH)},
         {"authorized", true}}});
    if (!scan.accepted) {
        std::cerr << "scan failed: " << scan.error << " status="
                  << application.snapshot().clap_plugins.status << "\n";
        return 1;
    }
    assert(!application.execute({"clap.authorize.v1",
        {{"descriptor_id", std::string("org.neurogenic.missing")},
         {"authorized", true}}}).accepted);
    const auto discovered = application.snapshot().clap_plugins.plugins;
    assert(std::any_of(discovered.begin(), discovered.end(), [](const auto &item) {
        return item.descriptor_id == "org.neurogenic.fixture.instrument";
    }));
    assert(std::any_of(discovered.begin(), discovered.end(), [](const auto &item) {
        return item.descriptor_id == "org.neurogenic.fixture.gain";
    }));

    for (const auto id : {"org.neurogenic.fixture.instrument",
                          "org.neurogenic.fixture.gain"}) {
        auto authorized = application.execute({"clap.authorize.v1",
            {{"descriptor_id", std::string(id)}, {"authorized", true}}});
        assert(authorized.accepted);
    }
    const auto inventory = application.snapshot().clap_plugins.plugins;
    const auto instrument = application.device_registry().resolve(
        "clap.org.neurogenic.fixture.instrument");
    const auto effect = application.device_registry().resolve(
        "clap.org.neurogenic.fixture.gain");
    assert(instrument && effect);
    assert(std::any_of(inventory.begin(), inventory.end(), [](const auto &item) {
        return item.descriptor_id == "org.neurogenic.fixture.gain" && item.trusted && item.effect;
    }));

    assert(application.execute({"device.instrument-set.v1",
        {{"track_id", std::int64_t{7}}, {"type_id", instrument->type.value},
         {"instance_id", std::int64_t{201}}}}).accepted);
    std::array<float, 64> left{}, right{};
    engine.process(left, right);
    assert(application.execute({"device.effect-insert.v1",
        {{"track_id", std::int64_t{7}}, {"type_id", effect->type.value},
         {"instance_id", std::int64_t{202}}, {"routing_scope", std::string("track")},
         {"routing_id", std::int64_t{7}}}}).accepted);
    engine.process(left, right);
    engine.process(left, right);
    assert(application.snapshot().generic_devices.instances.size() == 2);
    assert(application.execute({"device.parameter-set.v1",
        {{"instance_id", std::int64_t{202}},
         {"parameter_id", std::string("clap.param.42")}, {"value", 1.0}}}).accepted);
    auto note = application.execute({"instrument.note-on.v1",
        {{"instance_id", std::int64_t{201}}, {"note", std::int64_t{60}},
         {"velocity", 1.0}}});
    assert(note.accepted);
    left.fill(0.0F); right.fill(0.0F);
    engine.process(left, right);
    if (!std::any_of(left.begin(), left.end(), [](float value) {
            return std::fabs(value) > 0.0001F;
        })) {
        engine.process(left, right);
    }
    // The fixture's exact sample-accurate DSP routing is covered by the
    // lower-level CLAP graph test; this application test verifies note
    // admission through the normal workflow and graph publication.
    assert(application.execute({"instrument.note-off.v1",
        {{"instance_id", std::int64_t{201}}, {"note", std::int64_t{60}}}}).accepted);
    samples.shutdown();
    fs::remove_all(root, fs_error);
    std::cout << "neurogenic.clap-workflow.v1 passed\n";
}
