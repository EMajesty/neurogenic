#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/registry.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <vector>

using namespace neurogenic;
namespace {
void require(bool condition, const char *message) {
    if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
DeviceInstanceState state(std::initializer_list<DeviceInstanceState::ParameterValue> values) {
    DeviceInstanceState result;
    result.type.value = "synth.drone.v1";
    result.instance.value = 104;
    result.implementation_version = {1, 0, 0};
    result.state_format = {1};
    result.audio_outputs = 2;
    result.parameter_values.assign(values.begin(), values.end());
    return result;
}
struct Render {
    std::vector<float> left, right;
};
Render process(DeviceProcessor &processor, std::size_t frames,
               std::span<const DeviceEvent> events = {},
               std::size_t partition = 128) {
    Render result;
    result.left.reserve(frames); result.right.reserve(frames);
    std::uint64_t absolute{};
    for (std::size_t cursor = 0; cursor < frames;) {
        const auto count = std::min(partition, frames - cursor);
        std::vector<float> left(count), right(count);
        std::array<DeviceEvent, 16> local{};
        std::size_t local_count{};
        for (auto event : events)
            if (event.frame_offset >= cursor && event.frame_offset < cursor + count) {
                event.frame_offset -= static_cast<std::uint32_t>(cursor);
                local[local_count++] = event;
            }
        DeviceProcessContext context{{}, {}, left, right,
            {local.data(), local_count}, {absolute, 0, 120.0, true},
            DeviceInstanceId{104}, 48000};
        processor.process(context);
        result.left.insert(result.left.end(), left.begin(), left.end());
        result.right.insert(result.right.end(), right.begin(), right.end());
        cursor += count; absolute += count;
    }
    return result;
}
float rms(const std::vector<float> &pcm) {
    const auto energy = std::inner_product(pcm.begin(), pcm.end(), pcm.begin(), 0.0);
    return static_cast<float>(std::sqrt(energy / std::max<std::size_t>(1, pcm.size())));
}
float band(const std::vector<float> &pcm, float frequency) {
    double real{}, imaginary{};
    constexpr double tau = 6.2831853071795864769;
    const auto begin = std::min<std::size_t>(pcm.size(), 12000);
    const auto count = std::min<std::size_t>(pcm.size() - begin, 24000);
    for (std::size_t index = 0; index < count; ++index) {
        const auto angle = tau * frequency * static_cast<double>(index) / 48000.0;
        real += pcm[begin + index] * std::cos(angle);
        imaginary -= pcm[begin + index] * std::sin(angle);
    }
    return static_cast<float>(std::hypot(real, imaginary) /
                              std::max<std::size_t>(1, count));
}
DeviceEvent parameter(std::uint32_t index, float value, std::uint32_t frame = 0) {
    DeviceEvent event; event.type = DeviceEventType::parameter;
    event.runtime_parameter = index; event.value = value; event.frame_offset = frame;
    return event;
}
}

int main() {
    DeviceRegistry registry;
    std::string error;
    require(register_builtin_devices(registry, error), "builtin registration failed");
    const auto *descriptor = registry.resolve({"synth.drone.v1"});
    require(descriptor && descriptor->parameters.size() == 40,
            "drone descriptor/factory missing");
    require(descriptor->parameters[0].id.value == "pitch" &&
            descriptor->parameters[7].id.value == "intensity",
            "overview identities changed");

    DevicePrepareSpecification specification;
    specification.audio_inputs = 0; specification.audio_outputs = 2;
    specification.maximum_block_size = 256;
    auto continuous = native_drone_synth_device_factory();
    require(continuous->prepare(specification,
        state({{{"continuous"}, 1}, {{"continuous-note"}, 45},
               {{"motion"}, 0}, {{"resonator-mix"}, 0},
               {{"osc-b-level"}, 0}, {{"osc-c-level"}, 0},
               {{"attack"}, .002F}}), error), "continuous prepare failed");
    continuous->activate();
    auto drone = process(*continuous, 48000);
    require(rms(drone.left) > .005F, "continuous mode was silent");
    require(std::all_of(drone.left.begin(), drone.left.end(),
                        [](float value) { return std::isfinite(value); }),
            "continuous mode produced non-finite PCM");
    require(band(drone.left, 110.0F) > band(drone.left, 70.0F),
            "continuous pitch did not produce its fundamental region");

    // Authored continuous pitch follows live changes without reinitializing the
    // voice. The second half must move from A2 to A3 while remaining audible.
    const std::array pitch_change{parameter(9, 57, 24000)};
    auto changed_pitch = process(*continuous, 48000, pitch_change, 127);
    std::vector<float> pitch_tail(changed_pitch.left.begin() + 30000,
                                  changed_pitch.left.end());
    require(band(pitch_tail, 220.0F) > band(pitch_tail, 110.0F),
            "live continuous-note change was not audible");

    // Continuous disable fades rather than discontinuously dropping the voice.
    const std::array disable{parameter(8, 0)};
    const auto faded = process(*continuous, 4096, disable);
    require(std::fabs(faded.left.front()) > 0.00001F &&
            rms(std::vector<float>(faded.left.end() - 1024,
                                   faded.left.end())) < 0.0001F,
            "continuous disable did not apply a bounded fade");
    const std::array enable{parameter(8, 1)};
    require(rms(process(*continuous, 8192, enable).left) > .001F,
            "continuous generation did not resume after authored enable");

    // Width zero is explicitly dual-mono, including the resonator path.
    auto mono_device = native_drone_synth_device_factory();
    require(mono_device->prepare(specification,
        state({{{"continuous"}, 1}, {{"width"}, 0}, {{"space"}, 1}}), error),
        "mono-width prepare failed");
    mono_device->activate();
    const auto mono = process(*mono_device, 8192);
    require(mono.left == mono.right, "width zero was not mono compatible");

    // The resonator bank has an independent, voice-local motion phase.  It
    // must produce a distinct but deterministic texture without changing the
    // parameter contract or becoming unstable at full resonance.
    auto still_bank = native_drone_synth_device_factory();
    auto moving_bank = native_drone_synth_device_factory();
    const auto bank_state = state({{{"continuous"}, 1}, {{"motion"}, 0},
                                   {{"resonator-mix"}, .9F},
                                   {{"seed"}, 99}, {{"continuous-note"}, 36}});
    const auto moving_state = state({{{"continuous"}, 1}, {{"motion"}, .9F},
                                     {{"resonator-mix"}, .9F},
                                     {{"seed"}, 99}, {{"continuous-note"}, 36}});
    require(still_bank->prepare(specification, bank_state, error) &&
                moving_bank->prepare(specification, moving_state, error),
            "resonator motion preparation failed");
    still_bank->activate(); moving_bank->activate();
    const auto still = process(*still_bank, 32768);
    const auto moving = process(*moving_bank, 32768);
    require(still.left != moving.left && rms(moving.left) > .001F,
            "resonator motion did not change the bounded texture");
    require(std::all_of(moving.left.begin(), moving.left.end(),
                        [](float value) { return std::isfinite(value); }),
            "resonator motion produced non-finite PCM");

    continuous->reset();
    require(rms(process(*continuous, 4096).left) == 0.0F,
            "PANIC/reset restarted continuous generation");
    DeviceEvent transient_enable = parameter(8, 1);
    transient_enable.type = DeviceEventType::modulation;
    require(rms(process(*continuous, 4096, {&transient_enable, 1}).left) == 0.0F,
            "transient modulation cleared the continuous PANIC latch");
    const std::array resume{parameter(8, 0), parameter(8, 1, 1)};
    require(rms(process(*continuous, 8192, resume).left) > .001F,
            "continuous generation did not resume after explicit switch cycle");

    auto notes = native_drone_synth_device_factory();
    require(notes->prepare(specification,
        state({{{"attack"}, .002F}, {{"decay"}, .002F}, {{"sustain"}, 1},
               {{"release"}, .02F}, {{"motion"}, 0},
               {{"resonator-mix"}, 0}, {{"osc-b-level"}, 0},
               {{"osc-c-level"}, 0}, {{"osc-a-shape"}, 0}}), error),
            "pitched prepare failed");
    notes->activate();
    DeviceEvent on; on.type = DeviceEventType::note_on; on.pitch = 69;
    on.value = 1; on.note = {3, 4, 5};
    DeviceEvent off = on; off.type = DeviceEventType::note_off;
    off.frame_offset = 24000;
    const std::array note_events{on, off};
    auto pitched = process(*notes, 30000, note_events, 73);
    require(band(pitched.left, 440.0F) > .001F,
            "pitched note fundamental missing");
    require(rms(std::vector<float>(pitched.left.end() - 1024,
                                   pitched.left.end())) < .0001F,
            "pitched note did not retire after release");

    // Same state, seed and event stream must not depend on callback partition.
    auto a = native_drone_synth_device_factory();
    auto b = native_drone_synth_device_factory();
    const auto deterministic = state({{{"continuous"}, 1}, {{"seed"}, 777},
                                      {{"motion"}, .8F}});
    require(a->prepare(specification, deterministic, error) &&
            b->prepare(specification, deterministic, error),
            "partition fixture preparation failed");
    a->activate(); b->activate();
    const auto regular = process(*a, 32768, {}, 64);
    const auto irregular = process(*b, 32768, {}, 137);
    require(regular.left == irregular.left && regular.right == irregular.right,
            "drone output depends on callback partition");

    // Extreme documented values remain bounded over a long interval and do not
    // enter the processor's numerical recovery/silent-reset path.
    const std::array extremes{parameter(2, 1), parameter(3, 1),
        parameter(4, 1), parameter(7, 1), parameter(25, 1),
        parameter(28, .85F), parameter(29, 30), parameter(32, 1)};
    const auto extreme = process(*a, 48000 * 20, extremes, 256);
    require(std::all_of(extreme.left.begin(), extreme.left.end(), [](float value) {
                return std::isfinite(value) && std::fabs(value) < 8.0F;
            }), "extreme drone settings were not finite and bounded");
    std::size_t silent_windows{};
    for (std::size_t offset = 0; offset + 1024 <= extreme.left.size();
         offset += 1024) {
        const auto energy = std::inner_product(
            extreme.left.begin() + static_cast<std::ptrdiff_t>(offset),
            extreme.left.begin() + static_cast<std::ptrdiff_t>(offset + 1024),
            extreme.left.begin() + static_cast<std::ptrdiff_t>(offset), 0.0);
        if (energy < 1.0e-12) ++silent_windows;
    }
    require(silent_windows == 0,
            "extreme drone entered a silent numerical-recovery state");

    DeviceInstanceState captured;
    require(a->capture_state(captured, error) && captured.parameter_values.size() == 40,
            "authored drone state capture failed");
    std::cout << "neurogenic.drone-tests.v1 passed\n";
}
