#include "neurogenic/application/control.hpp"
#include "neurogenic/audio/engine.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/device/clap.hpp"
#include "neurogenic/project/project.hpp"
#include "neurogenic/project/preset.hpp"
#include "neurogenic/timeline/edit.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace neurogenic;
namespace fs = std::filesystem;
#ifndef CLAP_SCANNER_PATH
#define CLAP_SCANNER_PATH ""
#endif
#ifndef CLAP_FIXTURE_ROOT
#define CLAP_FIXTURE_ROOT ""
#endif

namespace {
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

double render(AudioEngine &engine, std::size_t frames) {
    double energy{};
    std::thread audio([&] {
        std::array<float, 64> left{}, right{};
        auto remaining = frames;
        while (remaining) {
            const auto count = std::min(remaining, left.size());
            left.fill(0.0F);
            right.fill(0.0F);
            engine.process({left.data(), count}, {right.data(), count});
            for (std::size_t i = 0; i < count; ++i)
                energy += std::fabs(left[i]) + std::fabs(right[i]);
            remaining -= count;
        }
    });
    audio.join();
    return energy;
}

const DeviceInstanceConfiguration *instance(
    const DeviceGraphConfiguration &configuration, std::uint64_t id) {
    const auto found = std::find_if(
        configuration.instances.begin(), configuration.instances.end(),
        [&](const auto &candidate) {
            return candidate.state.instance.value == id;
        });
    return found == configuration.instances.end() ? nullptr : &*found;
}
} // namespace

int main() {
    try {
        const auto root = fs::temp_directory_path() /
                          "neurogenic-105f-clap-workflow";
        std::error_code fs_error;
        fs::remove_all(root, fs_error);
        fs::create_directories(root);
        fs::copy_file(fs::path(CLAP_FIXTURE_ROOT) / "fixture-gain.clap",
                      root / "fixture-gain.clap",
                      fs::copy_options::overwrite_existing);
        fs::copy_file(fs::path(CLAP_FIXTURE_ROOT) / "clap-instrument" /
                          "fixture-instrument.clap",
                      root / "fixture-instrument.clap",
                      fs::copy_options::overwrite_existing);

        AudioEngine engine(48000, 64);
        Timeline timeline;
        Track track;
        track.id = 7;
        track.name = "CLAP workflow";
        track.pattern.length = ticks_per_quarter * 4;
        TimelineService timeline_service(
            [&](const Timeline &value, std::string &error) {
                return engine.queue_timeline(value, error);
            }, timeline);
        SampleManager samples(engine);
        ApplicationService application(engine, timeline_service, samples);

        require(!application.execute({"clap.scan.v1",
            {{"root", std::string("/tmp")},
             {"scanner", std::string(CLAP_SCANNER_PATH)},
             {"authorized", false}}}).accepted,
                "unauthorized CLAP scan was accepted");
        auto scan = application.execute({"clap.scan.v1",
            {{"root", root.string()},
             {"scanner", std::string(CLAP_SCANNER_PATH)},
             {"authorized", true}}});
        require(scan.accepted, "CLAP scan failed: " + scan.error);
        require(!application.execute({"clap.authorize.v1",
            {{"descriptor_id", std::string("org.neurogenic.missing")},
             {"authorized", true}}}).accepted,
                "unknown CLAP authorization was accepted");
        const auto discovered = application.snapshot().clap_plugins.plugins;
        require(std::any_of(discovered.begin(), discovered.end(), [](const auto &item) {
                    return item.descriptor_id ==
                           "org.neurogenic.fixture.instrument";
                }),
                "fixture instrument was not discovered");
        require(std::any_of(discovered.begin(), discovered.end(), [](const auto &item) {
                    return item.descriptor_id == "org.neurogenic.fixture.gain";
                }),
                "fixture effect was not discovered");

        for (const auto id : {"org.neurogenic.fixture.instrument",
                              "org.neurogenic.fixture.gain"}) {
            require(application.execute({"clap.authorize.v1",
                {{"descriptor_id", std::string(id)},
                 {"authorized", true}}}).accepted,
                    "fixture authorization failed");
        }
        const auto inventory = application.snapshot().clap_plugins.plugins;
        const auto instrument = application.device_registry().resolve(
            "clap.org.neurogenic.fixture.instrument");
        const auto effect = application.device_registry().resolve(
            "clap.org.neurogenic.fixture.gain");
        require(instrument && effect, "authorized fixture descriptors missing");
        require(std::any_of(inventory.begin(), inventory.end(), [](const auto &item) {
                    return item.descriptor_id == "org.neurogenic.fixture.gain" &&
                           item.trusted && item.effect;
                }),
                "authorized effect trust/category state missing");

        const auto created_track = application.execute({"track.create.v1",
            {{"track_id", std::int64_t{7}}, {"name", track.name},
             {"length", std::int64_t{ticks_per_quarter * 4}},
             {"instrument_id", std::string(subtractive_instrument_id)},
             {"instance_id", std::int64_t{1}}}});
        require(created_track.accepted,
                "CLAP track creation rejected: " + created_track.error);

        require(application.execute({"device.instrument-set.v1",
            {{"track_id", std::int64_t{7}},
             {"type_id", instrument->type.value},
             {"instance_id", std::int64_t{201}}}}).accepted,
                "CLAP instrument insertion rejected");
        render(engine, 256);
        require(application.execute({"device.effect-insert.v1",
            {{"track_id", std::int64_t{7}},
             {"type_id", effect->type.value},
             {"instance_id", std::int64_t{202}},
             {"routing_scope", std::string("track")},
             {"routing_id", std::int64_t{7}}}}).accepted,
                "CLAP effect insertion rejected");
        render(engine, 256);
        require(application.snapshot().generic_devices.instances.size() == 2,
                "CLAP instances were not published");
        require(application.execute({"device.parameter-set.v1",
            {{"instance_id", std::int64_t{202}},
             {"parameter_id", std::string("clap.param.42")},
             {"value", 1.0}}}).accepted,
                "CLAP effect parameter edit rejected");
        require(application.execute({"device.parameter-set.v1",
            {{"instance_id", std::int64_t{201}},
             {"parameter_id", std::string("clap.param.42")},
             {"value", 1.0}}}).accepted,
                "CLAP instrument parameter edit rejected");

        const auto preset_library = root / "clap-presets";
        require(application.execute({"preset.capture.v1",
            {{"library", preset_library.string()},
             {"preset_id", std::string("fixture-instrument")},
             {"name", std::string("Fixture Instrument")},
             {"type", std::string("synth")},
             {"track_id", std::int64_t{7}}}}).accepted,
                "trusted CLAP preset capture rejected");
        const auto captured = PresetLibrary(preset_library).load(
            "fixture-instrument");
        require(captured.device_type == instrument->type.value &&
                    captured.device_state &&
                    std::any_of(captured.device_state->parameter_values.begin(),
                                captured.device_state->parameter_values.end(),
                                [](const auto &value) {
                                    return value.id.value == "clap.param.42" &&
                                           std::fabs(value.value - 1.0F) < 1e-5F;
                                }),
                "trusted CLAP preset did not capture generic state");
        require(application.execute({"device.parameter-set.v1",
            {{"instance_id", std::int64_t{201}},
             {"parameter_id", std::string("clap.param.42")},
             {"value", 0.0}}}).accepted,
                "CLAP instrument reset rejected");
        require(application.execute({"preset.prepare.v1",
            {{"library", preset_library.string()},
             {"preset_id", std::string("fixture-instrument")},
             {"mode", std::string("replace")},
             {"track_id", std::int64_t{7}}}}).accepted,
                "trusted CLAP preset preparation rejected");
        require(application.execute({"preset.apply.v1"}).accepted,
                "trusted CLAP preset application rejected");
        render(engine, 128);
        (void)application.snapshot();
        const auto restored_clap = instance(
            application.device_parameters().configuration(), 201);
        require(restored_clap && std::any_of(
                    restored_clap->state.parameter_values.begin(),
                    restored_clap->state.parameter_values.end(),
                    [](const auto &value) {
                        return value.id.value == "clap.param.42" &&
                               std::fabs(value.value - 1.0F) < 1e-5F;
                    }),
                "trusted CLAP preset application did not restore state");

        require(application.execute({"track.select.v1",
            {{"track_id", std::int64_t{7}}}}).accepted,
                "track selection rejected");
        require(application.execute({"step.toggle.v1",
            {{"step", std::int64_t{0}}, {"velocity", 1.0},
             {"duration_ticks", std::int64_t{240}}}}).accepted,
                "sequencer step authoring rejected");
        require(application.execute({"transport.restart.v1"}).accepted,
                "transport restart rejected");
        const auto sequenced_energy = render(engine, 26000);
        require(sequenced_energy > 0.01,
                "sequencer-driven CLAP instrument was silent");

        require(application.execute({"instrument.note-on.v1",
            {{"instance_id", std::int64_t{201}}, {"note", std::int64_t{60}},
             {"velocity", 1.0}}}).accepted,
                "direct CLAP note admission rejected");
        require(application.execute({"instrument.note-off.v1",
            {{"instance_id", std::int64_t{201}},
             {"note", std::int64_t{60}}}}).accepted,
                "direct CLAP note release rejected");

        const auto saved_configuration = application.device_parameters().configuration();
        require(saved_configuration.instances.size() == 2,
                "CLAP instances were not settled before save");
        const auto *saved_effect = instance(saved_configuration, 202);
        require(saved_effect && !saved_effect->state.opaque.empty(),
                "CLAP opaque state was not captured before save");
        const auto project_path = root / "workflow.ngp";
        require(application.execute({"project.save-as.v1",
            {{"path", project_path.string()},
             {"name", std::string("CLAP workflow")}}}).accepted,
                "CLAP workflow project save rejected");

        AudioEngine restored_engine(48000, 64);
        TimelineService restored_timeline(
            [&](const Timeline &value, std::string &error) {
                return restored_engine.queue_timeline(value, error);
            });
        SampleManager restored_samples(restored_engine);
        ApplicationService restored(restored_engine, restored_timeline,
                                    restored_samples);
        auto authorize_restored = [&](std::string id) {
            auto result = restored.execute({"clap.scan.v1",
                {{"root", root.string()},
                 {"scanner", std::string(CLAP_SCANNER_PATH)},
                 {"authorized", true}}});
            require(result.accepted, "restoration discovery failed");
            result = restored.execute({"clap.authorize.v1",
                {{"descriptor_id", std::move(id)}, {"authorized", true}}});
            require(result.accepted, "restoration authorization failed");
        };
        authorize_restored("org.neurogenic.fixture.instrument");
        authorize_restored("org.neurogenic.fixture.gain");
        require(restored.execute({"project.open.v1",
            {{"path", project_path.string()}, {"discard", true}}}).accepted,
                "CLAP workflow project reopen rejected");
        render(restored_engine, 512);
        (void)restored.snapshot();
        const auto restored_configuration = restored.device_parameters().configuration();
        const auto *restored_effect = instance(restored_configuration, 202);
        const auto *restored_instrument = instance(restored_configuration, 201);
        require(restored_effect && restored_instrument,
                "reopened project lost CLAP instances");
        require(restored_effect->state.type.value == effect->type.value &&
                    restored_instrument->state.type.value == instrument->type.value,
                "reopened project changed CLAP identities");
        require(restored_effect->state.opaque == saved_effect->state.opaque,
                "reopened project changed CLAP opaque state");
        require(std::any_of(restored_effect->state.parameter_values.begin(),
                            restored_effect->state.parameter_values.end(),
                            [](const auto &value) {
                                return value.id.value == "clap.param.42" &&
                                       std::fabs(value.value - 1.0F) < 1e-5F;
                            }),
                "reopened project lost CLAP parameter value");

        auto corrupted = load_project(project_path);
        require(!corrupted.devices.instances.empty(),
                "saved CLAP project did not contain device state");
        corrupted.devices.instances.back().state.opaque = {1, 2, 3};
        const auto corrupted_path = root / "corrupted-state.ngp";
        save_project(corrupted, corrupted_path);
        require(!restored.execute({"project.open.v1",
            {{"path", corrupted_path.string()}, {"discard", true}}}).accepted,
                "failed CLAP state restoration was accepted");
        require(restored.device_parameters().configuration().instances.size() == 2,
                "failed CLAP restoration damaged the existing project");

        AudioEngine missing_engine(48000, 64);
        TimelineService missing_timeline(
            [&](const Timeline &value, std::string &error) {
                return missing_engine.queue_timeline(value, error);
            });
        SampleManager missing_samples(missing_engine);
        ApplicationService missing(missing_engine, missing_timeline,
                                   missing_samples);
        require(missing.execute({"project.open.v1",
            {{"path", project_path.string()}, {"discard", true}}}).accepted,
                "missing-plugin project reopen damaged the project");
        render(missing_engine, 128);
        (void)missing.snapshot();
        const auto missing_configuration = missing.device_parameters().configuration();
        require(instance(missing_configuration, 201) &&
                    instance(missing_configuration, 202),
                "missing-plugin placeholders were not preserved");
        require(instance(missing_configuration, 201)->state.type.value ==
                        instrument->type.value &&
                    instance(missing_configuration, 202)->state.type.value ==
                        effect->type.value,
                "missing-plugin recovery substituted an identity");

        missing_samples.shutdown();
        restored_samples.shutdown();
        samples.shutdown();
        fs::remove_all(root, fs_error);
        std::cout << "neurogenic.clap-workflow.v1 passed\n";
    } catch (const std::exception &exception) {
        std::cerr << "CLAP workflow test failed: " << exception.what() << '\n';
        return 1;
    }
}
