#include "example_devices.hpp"
#include "granular_reference.hpp"
#include "neurogenic/audio/sample.hpp"
#include "neurogenic/device/assets.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
void u16(std::ofstream &out, std::uint16_t value) { out.write(reinterpret_cast<const char *>(&value), 2); }
void u32(std::ofstream &out, std::uint32_t value) { out.write(reinterpret_cast<const char *>(&value), 4); }
bool wav(const char *path, const std::vector<float> &left,
         const std::vector<float> &right) {
    std::ofstream out(path, std::ios::binary);
    const auto bytes = static_cast<std::uint32_t>(left.size() * 2 * sizeof(float));
    out.write("RIFF", 4); u32(out, 36 + bytes); out.write("WAVEfmt ", 8);
    u32(out, 16); u16(out, 3); u16(out, 2); u32(out, 48000); u32(out, 48000 * 8);
    u16(out, 8); u16(out, 32); out.write("data", 4); u32(out, bytes);
    for (std::size_t i = 0; i < left.size(); ++i) { u32(out, std::bit_cast<std::uint32_t>(left[i])); u32(out, std::bit_cast<std::uint32_t>(right[i])); }
    return out.good() && out.tellp() == static_cast<std::streamoff>(44 + bytes);
}
}
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) return 1;
    const std::string_view mode = argc == 3 ? argv[2] : "oscillator";
    neurogenic::DeviceRegistry registry; std::string error;
    if (!register_neurogenic_sdk_examples(registry, error)) return 2;
    const bool granular = mode != "oscillator";
    const auto *descriptor = registry.resolve(granular
        ? neurogenic_granular_reference_type
        : "org.neurogenic.sdk-example.oscillator");
    auto processor = descriptor->source_factory();
    neurogenic::DeviceInstanceState state;
    state.type = descriptor->type; state.instance.value = 1;
    state.implementation_version = descriptor->implementation_version;
    state.state_format = descriptor->state_format; state.audio_outputs = 2;
    if (!granular) state.parameter_values = {{{"level"}, 0.2F}};
    else {
        for (const auto &parameter : descriptor->parameters)
            state.parameter_values.push_back({parameter.id, parameter.default_value});
        const auto set = [&](std::string_view id, float value) {
            for (auto &entry : state.parameter_values) if (entry.id.value == id) entry.value = value;
        };
        if (mode == "scan") { set("position", 0.5F); set("spray", 0.45F); }
        else if (mode == "pitched") set("pitch", 12.0F);
        else if (mode == "reverse") set("reverse", 1.0F);
        else if (mode == "dense") { set("density", 180.0F); set("grain-level", 0.05F); }
        else if (mode == "sparse") { set("density", 5.0F); set("duration-ms", 25.0F); }
        else if (mode == "stereo") set("stereo-spread", 1.0F);
    }
    neurogenic::DevicePrepareSpecification specification;
    neurogenic::PreparedDeviceAssets assets;
    std::shared_ptr<neurogenic::Sample> sample;
    if (granular) {
        sample = std::make_shared<neurogenic::Sample>();
        sample->sample_rate = 48000; sample->channels = 2;
        sample->interleaved.resize(48000 * 2);
        for (std::size_t frame = 0; frame < 48000; ++frame) {
            sample->interleaved[frame * 2] = std::sin(static_cast<float>(frame) * 0.031F);
            sample->interleaved[frame * 2 + 1] = std::sin(static_cast<float>(frame) * 0.047F);
        }
        const neurogenic::PreparedSampleAsset asset{{1}, 1, sample};
        if (!assets.prepare({&asset, 1}, 48000, error)) return 3;
        state.assets = {{1}}; specification.prepared_assets = &assets;
    }
    if (!processor->prepare(specification, state, error)) return 3;
    processor->activate();
    constexpr std::size_t frames = 4800, block = 127;
    std::vector<float> left(frames), right(frames), in(block);
    neurogenic::NoteIdentity owner{1, 1, 1};
    for (std::size_t offset = 0; offset < frames; offset += block) {
        const auto count = std::min(block, frames - offset);
        std::array<neurogenic::DeviceEvent, 1> events{};
        std::span<const neurogenic::DeviceEvent> event_span;
        if (offset == 0) { events[0] = {neurogenic::DeviceEventType::note_on, 0, 0, {1}, owner, 1.0F, 69}; event_span = events; }
        neurogenic::DeviceProcessContext context{{in.data(), count}, {in.data(), count},
            {left.data() + offset, count}, {right.data() + offset, count}, event_span,
            {}, {1}, 48000};
        processor->process(context);
    }
    processor->deactivate();
    if (!std::all_of(left.begin(), left.end(), [](float v) { return std::isfinite(v); })) return 4;
    if (!wav(argv[1], left, right)) return 5;
    std::cout << "neurogenic.offline-render.v1 mode=" << mode
              << " frames=4800 block=127 nonfinite=0\n";
}
