#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/registry.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <memory>
#include <vector>

using namespace neurogenic;
int main() {
    DeviceRegistry registry;
    std::string error;
    if (!register_builtin_devices(registry, error)) return 2;
    const auto *descriptor = registry.resolve({"synth.drone.v1"});
    if (!descriptor) return 3;
    for (const auto block : {64U, 128U, 256U})
        for (const auto voices : {0U, 1U, 4U, 8U})
            for (const auto extreme : {false, true}) {
                DeviceInstanceState state;
                state.type = descriptor->type; state.instance = {104};
                state.implementation_version = descriptor->implementation_version;
                state.state_format = descriptor->state_format;
                state.audio_outputs = 2;
                for (const auto &parameter : descriptor->parameters) {
                    auto value = parameter.default_value;
                    if (parameter.id.value == "continuous") value = voices == 0;
                    if (parameter.id.value == "polyphony") value = 8;
                    if (extreme && (parameter.id.value == "interaction" ||
                                    parameter.id.value == "fold" ||
                                    parameter.id.value == "resonance" ||
                                    parameter.id.value == "motion" ||
                                    parameter.id.value == "intensity")) value = 1;
                    state.parameter_values.push_back({parameter.id, value});
                }
                DevicePrepareSpecification spec;
                spec.maximum_block_size = 256;
                auto processor = descriptor->source_factory();
                if (!processor->prepare(spec, state, error)) return 4;
                processor->activate();
                std::vector<float> left(block), right(block);
                std::vector<DeviceEvent> events;
                for (unsigned voice = 0; voice < voices; ++voice) {
                    DeviceEvent note;
                    note.type = DeviceEventType::note_on;
                    note.pitch = static_cast<std::uint8_t>(36 + voice * 5);
                    note.value = .8F; note.note = {1, voice + 1, 1};
                    events.push_back(note);
                }
                DeviceProcessContext context{{}, {}, left, right, events,
                    {}, {104}, 48000};
                processor->process(context); context.events = {};
                for (unsigned warm = 0; warm < 32; ++warm) processor->process(context);
                std::vector<long long> elapsed; elapsed.reserve(256);
                unsigned overruns{};
                const auto deadline = static_cast<long long>(block) * 1000000000LL / 48000;
                for (unsigned iteration = 0; iteration < 256; ++iteration) {
                    const auto begin = std::chrono::steady_clock::now();
                    processor->process(context);
                    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now() - begin).count();
                    elapsed.push_back(ns); overruns += ns > deadline;
                }
                std::sort(elapsed.begin(), elapsed.end());
                std::cout << "neurogenic.drone-benchmark.v1 block=" << block
                          << " mode=" << (voices ? "pitched" : "continuous")
                          << " voices=" << (voices ? voices : 1)
                          << " extreme=" << extreme
                          << " median_ns=" << elapsed[elapsed.size()/2]
                          << " p95_ns=" << elapsed[elapsed.size()*95/100]
                          << " p99_ns=" << elapsed[elapsed.size()*99/100]
                          << " peak_ns=" << elapsed.back()
                          << " deadline_overruns=" << overruns
                          << " processor_bytes=" << native_drone_processor_bytes()
                          << '\n';
            }
}
