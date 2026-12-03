#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/registry.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <vector>

using namespace neurogenic;

int main() {
    DeviceRegistry registry;
    std::string error;
    if (!register_builtin_devices(registry, error)) return 2;
    const auto *descriptor = registry.resolve("synth.drums.v1");
    if (!descriptor) return 3;

    for (const auto block : {64U, 128U, 256U})
        for (const auto voices : {1U, 4U, 8U, 16U, 32U}) {
            DeviceInstanceState state;
            state.type = descriptor->type;
            state.instance = {1045};
            state.implementation_version = descriptor->implementation_version;
            state.state_format = descriptor->state_format;
            state.audio_outputs = 2;
            for (const auto &parameter : descriptor->parameters)
                state.parameter_values.push_back(
                    {parameter.id, parameter.default_value});

            DevicePrepareSpecification specification;
            specification.maximum_block_size = 256;
            auto processor = descriptor->source_factory();
            if (!processor->prepare(specification, state, error)) return 4;
            processor->activate();
            std::vector<float> left(block), right(block);
            std::vector<DeviceEvent> events;
            events.reserve(voices);
            for (unsigned voice = 0; voice < voices; ++voice) {
                DeviceEvent note;
                note.type = DeviceEventType::note_on;
                note.pitch = static_cast<std::uint8_t>(36 + (voice % 16));
                note.value = .85F;
                note.note = {4, voice + 1, 1};
                events.push_back(note);
            }
            DeviceProcessContext context{{}, {}, left, right, events, {},
                                         {1045}, 48000};
            processor->process(context);
            context.events = {};
            for (unsigned warm = 0; warm < 32; ++warm)
                processor->process(context);

            std::vector<long long> elapsed;
            elapsed.reserve(256);
            unsigned overruns{};
            const auto deadline = static_cast<long long>(block) * 1000000000LL /
                                  48000;
            for (unsigned iteration = 0; iteration < 256; ++iteration) {
                // Retrigger periodically so measurements include transient
                // admission and deterministic stealing, not only quiet tails.
                if ((iteration & 15U) == 0) context.events = events;
                const auto begin = std::chrono::steady_clock::now();
                processor->process(context);
                const auto nanoseconds =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now() - begin)
                        .count();
                context.events = {};
                elapsed.push_back(nanoseconds);
                overruns += nanoseconds > deadline;
            }
            std::sort(elapsed.begin(), elapsed.end());
            std::cout << "neurogenic.drum-benchmark.v1 block=" << block
                      << " voices=" << voices
                      << " median_ns=" << elapsed[elapsed.size() / 2]
                      << " p95_ns=" << elapsed[elapsed.size() * 95 / 100]
                      << " p99_ns=" << elapsed[elapsed.size() * 99 / 100]
                      << " peak_ns=" << elapsed.back()
                      << " deadline_overruns=" << overruns
                      << " processor_bytes=" << native_drum_processor_bytes()
                      << '\n';
        }
}
