#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/registry.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

using namespace neurogenic;
namespace {
void require(bool condition, const char *message) {
    if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
std::string id(std::size_t slot, std::string_view parameter) {
    auto result = std::string("slot-");
    if (slot < 10) result += '0';
    result += std::to_string(slot);
    result += '-'; result += parameter;
    return result;
}
DeviceInstanceState state(
    std::initializer_list<DeviceInstanceState::ParameterValue> values = {}) {
    DeviceInstanceState result;
    result.type.value = "synth.drums.v1";
    result.instance.value = 1045;
    result.implementation_version = {1, 0, 0};
    result.state_format = {1};
    result.audio_outputs = 2;
    result.parameter_values.assign(values.begin(), values.end());
    return result;
}
struct Render { std::vector<float> left, right; };
Render process(DeviceProcessor &processor, std::size_t frames,
               std::span<const DeviceEvent> events, std::size_t partition = 128) {
    Render result; result.left.reserve(frames); result.right.reserve(frames);
    std::uint64_t absolute{};
    for (std::size_t cursor = 0; cursor < frames;) {
        const auto count = std::min(partition, frames - cursor);
        std::vector<float> left(count), right(count);
        std::array<DeviceEvent, 64> local{}; std::size_t local_count{};
        for (auto event : events)
            if (event.frame_offset >= cursor && event.frame_offset < cursor + count) {
                event.frame_offset -= static_cast<std::uint32_t>(cursor);
                local[local_count++] = event;
            }
        DeviceProcessContext context{{}, {}, left, right,
            {local.data(), local_count}, {absolute, 0, 120.0, true},
            DeviceInstanceId{1045}, 48000};
        processor.process(context);
        result.left.insert(result.left.end(), left.begin(), left.end());
        result.right.insert(result.right.end(), right.begin(), right.end());
        cursor += count; absolute += count;
    }
    return result;
}
float rms(std::span<const float> pcm) {
    const auto energy = std::inner_product(pcm.begin(), pcm.end(), pcm.begin(), 0.0);
    return static_cast<float>(std::sqrt(energy / std::max<std::size_t>(1, pcm.size())));
}
std::size_t crossings(std::span<const float> pcm) {
    std::size_t result{};
    for (std::size_t index = 1; index < pcm.size(); ++index)
        result += (pcm[index - 1] < 0.0F) != (pcm[index] < 0.0F);
    return result;
}
float maximum_discontinuity(std::span<const float> pcm, std::size_t begin,
                            std::size_t end) {
    begin = std::max<std::size_t>(begin, 1);
    end = std::min(end, pcm.size());
    float result{};
    for (auto index = begin; index < end; ++index)
        result = std::max(result, std::fabs(pcm[index] - pcm[index - 1]));
    return result;
}
DeviceEvent note(DeviceEventType type, std::uint8_t pitch, std::uint32_t frame,
                 NoteIdentity owner, float velocity = 1.0F) {
    DeviceEvent event; event.type = type; event.pitch = pitch;
    event.frame_offset = frame; event.note = owner; event.value = velocity;
    return event;
}
}

int main() {
    DeviceRegistry registry; std::string error;
    require(register_builtin_devices(registry, error), "builtin registration failed");
    const auto *descriptor = registry.resolve("synth.drums.v1");
    require(descriptor && descriptor->parameters.size() == 224 &&
                descriptor->source_factory &&
                descriptor->performance_slots.size() == 16,
            "drum descriptor/factory missing");
    const auto pages = resolve_device_parameter_pages(*descriptor);
    require(pages.size() == 32 &&
                pages.front().context_id == "slot-1-overview" &&
                pages.front().parameters.size() == 8 &&
                pages.front().parameters.front().value == "slot-01-tune" &&
                pages.front().parameters.back().value == "slot-01-level",
            "drum selected-slot overview is not stable or contextual");
    DevicePrepareSpecification specification;
    specification.audio_outputs = 2; specification.maximum_block_size = 256;

    // Every engine is audible, deterministic, finite, and distinct.
    std::array<float, 8> signatures{};
    for (std::size_t engine = 0; engine < 8; ++engine) {
        auto first = native_drum_synth_device_factory();
        auto second = native_drum_synth_device_factory();
        const auto configured = state({{{id(1, "engine")}, static_cast<float>(engine)},
                                       {{id(1, "decay")}, .3F}});
        require(first->prepare(specification, configured, error) &&
                    second->prepare(specification, configured, error),
                "engine prepare failed");
        first->activate(); second->activate();
        const std::array events{note(DeviceEventType::note_on, 36, 0, {1, 2, 3})};
        const auto a = process(*first, 24000, events, 64);
        const auto b = process(*second, 24000, events, 137);
        require(a.left == b.left && a.right == b.right,
                "drum output depends on callback partition");
        require(std::all_of(a.left.begin(), a.left.end(), [](float value) {
                    return std::isfinite(value) && std::fabs(value) < 8.0F;
                }), "drum engine produced invalid PCM");
        signatures[engine] = rms(a.left);
        require(signatures[engine] > .00001F, "drum engine was silent");
    }
    require(std::adjacent_find(signatures.begin(), signatures.end(),
        [](float a, float b) { return std::fabs(a - b) < 1.0e-6F; }) ==
            signatures.end(), "adjacent drum engines were not distinct");

    // Velocity and per-slot pan have actual PCM consequences.
    auto loud = native_drum_synth_device_factory();
    auto soft = native_drum_synth_device_factory();
    const auto panned = state({{{id(1, "pan")}, -1}, {{id(1, "velocity")}, 1}});
    require(loud->prepare(specification, panned, error) &&
                soft->prepare(specification, panned, error), "pan fixture failed");
    loud->activate(); soft->activate();
    const std::array loud_event{note(DeviceEventType::note_on, 36, 0, {2, 1, 1}, 1)};
    const std::array soft_event{note(DeviceEventType::note_on, 36, 0, {2, 1, 2}, .2F)};
    const auto loud_pcm = process(*loud, 8192, loud_event);
    const auto soft_pcm = process(*soft, 8192, soft_event);
    require(rms(loud_pcm.left) > rms(soft_pcm.left) * 2.0F,
            "velocity response was ineffective");
    require(rms(loud_pcm.right) < rms(loud_pcm.left) * .001F,
            "hard pan did not isolate the selected channel");

    // Tuning changes oscillator pitch without changing the note map.
    auto low_tom = native_drum_synth_device_factory();
    auto high_tom = native_drum_synth_device_factory();
    require(low_tom->prepare(specification,
                state({{{id(1, "engine")}, 4}, {{id(1, "transient")}, 0},
                       {{id(1, "body")}, 1}}), error) &&
            high_tom->prepare(specification,
                state({{{id(1, "engine")}, 4}, {{id(1, "transient")}, 0},
                       {{id(1, "body")}, 1}, {{id(1, "tune")}, 12}}), error),
            "tom tuning fixture failed");
    low_tom->activate(); high_tom->activate();
    const std::array tom_event{note(DeviceEventType::note_on, 36, 0, {2, 2, 1})};
    const auto low_tom_pcm = process(*low_tom, 4096, tom_event);
    const auto high_tom_pcm = process(*high_tom, 4096, tom_event);
    const auto low_crossings = crossings(low_tom_pcm.left);
    const auto high_crossings = crossings(high_tom_pcm.left);
    require(high_crossings > low_crossings * 17 / 10 &&
                high_crossings < low_crossings * 23 / 10,
            "octave tuning did not approximately double tom frequency");

    // Controls that were previously inert now have audible engine semantics.
    auto parameter_difference = [&](std::size_t engine,
                                    std::string_view parameter,
                                    float low, float high) {
        auto a = native_drum_synth_device_factory();
        auto b = native_drum_synth_device_factory();
        require(a->prepare(specification,
                    state({{{id(1, "engine")}, static_cast<float>(engine)},
                           {{id(1, parameter)}, low}}), error) &&
                b->prepare(specification,
                    state({{{id(1, "engine")}, static_cast<float>(engine)},
                           {{id(1, parameter)}, high}}), error),
                "parameter semantics fixture failed");
        a->activate(); b->activate();
        const std::array event{note(DeviceEventType::note_on, 36, 0,
                                    {12, engine + 1, 1})};
        const auto first = process(*a, 4096, event, 43);
        const auto second = process(*b, 4096, event, 43);
        double error_energy{};
        for (std::size_t frame = 0; frame < first.left.size(); ++frame) {
            const auto difference = first.left[frame] - second.left[frame];
            error_energy += static_cast<double>(difference) * difference;
        }
        require(error_energy > 1.0e-6,
                "advertised drum control had no audible consequence");
    };
    parameter_difference(0, "tone", 0, 1); // kick waveform shape
    parameter_difference(3, "tune", -12, 12); // clap spacing and spectrum
    parameter_difference(4, "tone", 0, 1); // tom harmonic content
    parameter_difference(5, "tone", 0, 1); // metal ring contribution
    parameter_difference(6, "tune", -12, 12); // noise filter tuning
    parameter_difference(7, "transient", 0, 1); // impulse contour

    // Semantic pad slots bypass authored external MIDI mapping while retaining
    // ordinary source-aware NoteIdentity ownership.
    auto semantic_slot = native_drum_synth_device_factory();
    require(semantic_slot->prepare(specification,
        state({{{id(1, "note")}, 99}, {{id(1, "gate")}, 1}}), error),
        "semantic slot fixture failed");
    semantic_slot->activate();
    DeviceEvent slot_on;
    slot_on.type = DeviceEventType::performance_slot_on;
    slot_on.runtime_parameter = 0;
    slot_on.note = {13, 1, 1};
    slot_on.value = 1;
    const std::array semantic_events{slot_on};
    const auto semantic_pcm = process(*semantic_slot, 2048, semantic_events);
    require(rms(semantic_pcm.left) > .00001F,
            "semantic drum slot followed the external MIDI map");

    // Impulse duration is bounded by the authored body control.
    auto click = native_drum_synth_device_factory();
    require(click->prepare(specification,
        state({{{id(1, "engine")}, 7}, {{id(1, "body")}, 0},
               {{id(1, "tone")}, 0}}), error), "impulse fixture failed");
    click->activate();
    const auto click_pcm = process(*click, 1024, tom_event);
    const auto last_click = std::find_if(click_pcm.left.rbegin(),
        click_pcm.left.rend(), [](float value) { return value != 0.0F; });
    require(last_click != click_pcm.left.rend() &&
                std::distance(click_pcm.left.begin(), last_click.base()) < 16,
            "minimum impulse exceeded its bounded duration");

    // A later same-group hit chokes the old slot without disturbing its owner.
    auto choke = native_drum_synth_device_factory();
    require(choke->prepare(specification,
        state({{{id(1, "engine")}, 2}, {{id(1, "decay")}, 2},
               {{id(1, "choke")}, 1}, {{id(1, "pan")}, -1},
               {{id(2, "engine")}, 2}, {{id(2, "note")}, 37},
               {{id(2, "choke")}, 1}, {{id(2, "pan")}, 1}}), error),
        "choke prepare failed");
    choke->activate();
    const std::array choke_events{
        note(DeviceEventType::note_on, 36, 0, {3, 1, 1}),
        note(DeviceEventType::note_on, 37, 2400, {3, 1, 2})};
    const auto choked = process(*choke, 8000, choke_events, 97);
    require(rms(std::span<const float>(choked.left).subspan(4000, 3000)) <
                rms(std::span<const float>(choked.right).subspan(4000, 3000)) * .1F,
            "choke group did not retire the earlier slot");

    // PANIC is immediate even with a long tail.
    auto panic = native_drum_synth_device_factory();
    require(panic->prepare(specification,
        state({{{id(1, "decay")}, 8}}), error), "panic fixture failed");
    panic->activate();
    DeviceEvent stop; stop.type = DeviceEventType::transport;
    stop.value = -1; stop.frame_offset = 1000;
    const std::array panic_events{note(DeviceEventType::note_on, 36, 0, {4, 1, 1}), stop};
    const auto stopped = process(*panic, 4096, panic_events);
    require(rms(std::span<const float>(stopped.left).subspan(1200)) == 0.0F,
            "PANIC did not immediately retire drum voices");

    // Gate releases target the complete NoteIdentity, not pitch alone.
    auto gated = native_drum_synth_device_factory();
    require(gated->prepare(specification,
        state({{{id(1, "engine")}, 4}, {{id(1, "gate")}, 1},
               {{id(1, "decay")}, 8}}), error), "gate fixture failed");
    gated->activate();
    const std::array gate_events{
        note(DeviceEventType::note_on, 36, 0, {8, 1, 1}),
        note(DeviceEventType::note_on, 36, 0, {8, 1, 2}),
        note(DeviceEventType::note_off, 36, 500, {8, 1, 1})};
    const auto gated_pcm = process(*gated, 4096, gate_events, 31);
    require(rms(std::span<const float>(gated_pcm.left).subspan(1500)) > .0001F,
            "one owner's note-off retired another equal-pitch voice");

    // Ownership fades attenuate every engine's complete signal. A repeated
    // note-off is idempotent and cannot extend the documented 10 ms release.
    for (std::size_t engine = 0; engine < 8; ++engine) {
        auto released = native_drum_synth_device_factory();
        require(released->prepare(specification,
            state({{{id(1, "engine")}, static_cast<float>(engine)},
                   {{id(1, "gate")}, 1}, {{id(1, "decay")}, 8},
                   {{id(1, "body")}, 1}, {{id(1, "transient")}, 1}}), error),
            "all-engine gate fixture failed");
        released->activate();
        const NoteIdentity owner{10, engine + 1, 1};
        const std::array release_events{
            note(DeviceEventType::note_on, 36, 0, owner),
            note(DeviceEventType::note_off, 36, 32, owner),
            note(DeviceEventType::note_off, 36, 160, owner)};
        const auto pcm = process(*released, 900, release_events, 73);
        require(rms(std::span<const float>(pcm.left).subspan(560)) == 0.0F,
                "an engine escaped or restarted the common gate release");
        require(maximum_discontinuity(pcm.left, 504, 520) < 0.03F,
                "gate release introduced an excessive PCM discontinuity");
    }

    // Cross-engine choke always fades the complete old voice over 5 ms.
    for (std::size_t engine = 0; engine < 8; ++engine) {
        auto cross_engine = native_drum_synth_device_factory();
        require(cross_engine->prepare(specification,
            state({{{id(1, "engine")}, static_cast<float>(engine)},
                   {{id(1, "decay")}, 8}, {{id(1, "body")}, 1},
                   {{id(1, "choke")}, 2}, {{id(1, "pan")}, -1},
                   {{id(2, "engine")}, static_cast<float>((engine + 1) % 8)},
                   {{id(2, "note")}, 37}, {{id(2, "choke")}, 2},
                   {{id(2, "pan")}, 1}}), error),
            "cross-engine choke fixture failed");
        cross_engine->activate();
        const std::array events{
            note(DeviceEventType::note_on, 36, 0, {11, engine + 1, 1}),
            note(DeviceEventType::note_on, 37, 64, {11, engine + 1, 2})};
        const auto pcm = process(*cross_engine, 800, events, 61);
        require(rms(std::span<const float>(pcm.left).subspan(330)) == 0.0F,
                "an engine escaped the common choke fade");
        require(maximum_discontinuity(pcm.left, 296, 312) < 0.03F,
                "choke introduced an excessive PCM discontinuity");
    }

    // Extreme simultaneous hits stay finite and bounded by fixed admission.
    auto pressure = native_drum_synth_device_factory();
    require(pressure->prepare(specification, state(), error),
            "pressure fixture failed");
    pressure->activate();
    std::array<DeviceEvent, 64> pressure_events{};
    for (std::size_t index = 0; index < pressure_events.size(); ++index)
        pressure_events[index] = note(DeviceEventType::note_on,
            static_cast<std::uint8_t>(36 + index % 16), 0,
            {9, static_cast<std::uint64_t>(index + 1), 1});
    const auto pressure_pcm = process(*pressure, 48000, pressure_events, 127);
    require(std::all_of(pressure_pcm.left.begin(), pressure_pcm.left.end(),
        [](float value) { return std::isfinite(value) && std::fabs(value) < 16; }),
        "voice pressure produced invalid or unbounded PCM");

    DeviceInstanceState captured;
    require(panic->capture_state(captured, error) &&
                captured.parameter_values.size() == 224,
            "drum authored state capture failed");
    std::cout << "neurogenic.drum-tests.v1 passed\n";
}
