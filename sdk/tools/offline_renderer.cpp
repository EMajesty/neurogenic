#include "example_devices.hpp"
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
void wav(const char *path, const std::vector<float> &left,
         const std::vector<float> &right) {
    std::ofstream out(path, std::ios::binary);
    const auto bytes = static_cast<std::uint32_t>(left.size() * 4);
    out.write("RIFF", 4); u32(out, 36 + bytes); out.write("WAVEfmt ", 8);
    u32(out, 16); u16(out, 3); u16(out, 2); u32(out, 48000); u32(out, 48000 * 8);
    u16(out, 8); u16(out, 32); out.write("data", 4); u32(out, bytes);
    for (std::size_t i = 0; i < left.size(); ++i) { u32(out, std::bit_cast<std::uint32_t>(left[i])); u32(out, std::bit_cast<std::uint32_t>(right[i])); }
}
}
int main(int argc, char **argv) {
    if (argc != 2) return 1;
    neurogenic::DeviceRegistry registry; std::string error;
    if (!register_neurogenic_sdk_examples(registry, error)) return 2;
    const auto *descriptor = registry.resolve("org.neurogenic.sdk-example.oscillator");
    auto processor = descriptor->source_factory();
    neurogenic::DeviceInstanceState state;
    state.type = descriptor->type; state.instance.value = 1;
    state.implementation_version = descriptor->implementation_version;
    state.state_format = descriptor->state_format; state.audio_outputs = 2;
    state.parameter_values = {{{"level"}, 0.2F}};
    neurogenic::DevicePrepareSpecification specification;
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
    wav(argv[1], left, right);
    std::cout << "neurogenic.offline-render.v1 frames=4800 block=127 nonfinite=0\n";
}
