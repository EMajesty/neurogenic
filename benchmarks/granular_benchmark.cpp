#include "neurogenic/dsp/granular.hpp"
#include "neurogenic/audio/sample.hpp"
#include "neurogenic/device/assets.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/registry.hpp"
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    using namespace neurogenic::granular;
    std::vector<float> source(48000 * 2);
    for (std::size_t frame = 0; frame < 48000; ++frame) {
        source[frame * 2] = std::sin(static_cast<float>(frame) * 0.013F);
        source[frame * 2 + 1] = std::cos(static_cast<float>(frame) * 0.017F);
    }
    for (const auto interpolation : {Interpolation::linear, Interpolation::cubic})
        for (const auto grains : {64U, 128U, 256U})
            for (const auto block : {64U, 128U, 256U}) {
                Kernel kernel(48000, 103); kernel.set_source({{1}, 1, source.data(),
                    48000, 2, 48000, 0, 48000});
                Parameters parameters; parameters.density = 0; parameters.duration_ms = 1000;
                parameters.window = Window::hann; parameters.interpolation = interpolation;
                parameters.boundary = Boundary::wrap; parameters.position_spray = 1;
                kernel.set_parameters(parameters);
                for (std::uint32_t i = 0; i < grains; ++i) (void)kernel.trigger(i % 16);
                std::vector<float> left(block), right(block);
                const auto iterations = std::max<std::size_t>(1, 24000 / block);
                const auto start = std::chrono::steady_clock::now();
                for (std::size_t i = 0; i < iterations; ++i) {
                    std::fill(left.begin(), left.end(), 0); std::fill(right.begin(), right.end(), 0);
                    kernel.process(left, right);
                }
                const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - start).count();
                std::cout << "neurogenic.granular-benchmark.v1 interpolation="
                          << (interpolation == Interpolation::linear ? "linear" : "cubic")
                          << " grains=" << grains << " block=" << block
                          << " ns_per_block=" << elapsed / iterations
                          << " grain_bytes=" << sizeof(Kernel) / Kernel::maximum_grains
                          << '\n';
            }
    std::array<Kernel, 4> kernels{Kernel(48000, 1), Kernel(48000, 2),
                                  Kernel(48000, 3), Kernel(48000, 4)};
    Parameters parameters; parameters.density = 0; parameters.duration_ms = 1000;
    parameters.boundary = Boundary::wrap;
    for (auto &kernel : kernels) {
        kernel.set_source({{1}, 1, source.data(), 48000, 2, 48000, 0, 48000});
        kernel.set_parameters(parameters);
        for (std::uint32_t grain = 0; grain < 64; ++grain)
            (void)kernel.trigger(grain % 16);
    }
    std::array<float, 128> left{}, right{};
    constexpr std::size_t multi_iterations = 180;
    const auto multi_start = std::chrono::steady_clock::now();
    for (std::size_t iteration = 0; iteration < multi_iterations; ++iteration)
        for (auto &kernel : kernels) {
            left.fill(0); right.fill(0); kernel.process(left, right);
        }
    const auto multi_elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - multi_start).count();
    std::cout << "neurogenic.granular-benchmark.v1 interpolation=linear instances=4"
              << " grains_per_instance=64 block=128 ns_per_host_block="
              << multi_elapsed / multi_iterations << '\n';

    // Measure the registered production processor, including two-cloud
    // scheduling, voice envelopes, traversal and the tone/output stage.
    neurogenic::DeviceRegistry registry; std::string error;
    if (!neurogenic::register_builtin_devices(registry, error)) return 2;
    const auto *descriptor = registry.resolve("synth.granular.v1");
    auto sample = std::make_shared<neurogenic::Sample>();
    sample->sample_rate = 48000; sample->channels = 2; sample->interleaved = source;
    const std::array<neurogenic::PreparedSampleAsset, 1> prepared{{{{1}, 1, sample}}};
    neurogenic::PreparedDeviceAssets assets;
    if (!assets.prepare(prepared, 48000, error)) return 3;
    for (const auto clouds : {1U, 2U})
        for (const auto budget : {64U, 128U, 256U})
            for (const auto block : {64U, 128U, 256U})
                for (const auto quality : {0U, 1U}) {
                    neurogenic::DeviceInstanceState state;
                    state.type = descriptor->type; state.instance = {900};
                    state.implementation_version = descriptor->implementation_version;
                    state.state_format = descriptor->state_format;
                    state.audio_outputs = 2; state.assets = {{1}, {1}};
                    for (const auto &parameter : descriptor->parameters) {
                        auto value = parameter.default_value;
                        if (parameter.id.value == "grain-budget") value = budget;
                        if (parameter.id.value == "cloud-b-enabled") value = clouds == 2;
                        if (parameter.id.value.ends_with("density")) value = 1000;
                        if (parameter.id.value.ends_with("duration")) value = 1000;
                        if (parameter.id.value.ends_with("interpolation")) value = quality;
                        state.parameter_values.push_back({parameter.id, value});
                    }
                    neurogenic::DevicePrepareSpecification spec;
                    spec.maximum_block_size = 256; spec.prepared_assets = &assets;
                    auto processor = descriptor->source_factory();
                    if (!processor->prepare(spec, state, error)) return 4;
                    processor->activate();
                    std::vector<float> in(block), out_l(block), out_r(block);
                    const std::array<neurogenic::DeviceEvent, 4> notes{{
                        {neurogenic::DeviceEventType::note_on, 0, 0, {900}, {1,1,1}, 1, 48},
                        {neurogenic::DeviceEventType::note_on, 0, 0, {900}, {1,1,2}, 1, 55},
                        {neurogenic::DeviceEventType::note_on, 0, 0, {900}, {1,1,3}, 1, 60},
                        {neurogenic::DeviceEventType::note_on, 0, 0, {900}, {1,1,4}, 1, 67}}};
                    neurogenic::DeviceProcessContext context{in, in, out_l, out_r,
                        notes, {}, {900}, 48000};
                    for (unsigned warm = 0; warm < 8; ++warm) {
                        processor->process(context); context.events = {};
                    }
                    std::vector<long long> samples; samples.reserve(96);
                    unsigned overruns{};
                    for (unsigned iteration = 0; iteration < 96; ++iteration) {
                        const auto begin = std::chrono::steady_clock::now();
                        processor->process(context);
                        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - begin).count();
                        samples.push_back(ns);
                        overruns += ns > static_cast<long long>(block) * 1000000000LL / 48000;
                    }
                    std::sort(samples.begin(), samples.end());
                    std::cout << "neurogenic.granular-production-benchmark.v1 clouds=" << clouds
                              << " budget=" << budget << " block=" << block
                              << " interpolation=" << (quality ? "cubic" : "linear")
                              << " median_ns=" << samples[samples.size()/2]
                              << " p95_ns=" << samples[samples.size()*95/100]
                              << " peak_ns=" << samples.back()
                              << " deadline_overruns=" << overruns << '\n';
                    processor->deactivate();
                }

    const auto *effect = registry.resolve("fx.granular.v1");
    if (!effect) return 5;
    for (const auto budget : {64U, 128U, 256U})
        for (const auto block : {64U, 128U, 256U})
            for (const auto quality : {0U, 1U})
                for (const auto feedback : {0.0F, 0.6F}) {
                    neurogenic::DeviceInstanceState state;
                    state.type = effect->type; state.instance = {901};
                    state.implementation_version = effect->implementation_version;
                    state.state_format = effect->state_format;
                    state.audio_inputs = state.audio_outputs = 2;
                    for (const auto &parameter : effect->parameters) {
                        auto value = parameter.default_value;
                        if (parameter.id.value == "grain-budget") value = budget;
                        if (parameter.id.value == "wet") value = 1.0F;
                        if (parameter.id.value == "feedback") value = feedback;
                        if (parameter.id.value.ends_with("density")) value = 1000.0F;
                        if (parameter.id.value.ends_with("duration")) value = 1000.0F;
                        if (parameter.id.value.ends_with("interpolation")) value = quality;
                        state.parameter_values.push_back({parameter.id, value});
                    }
                    neurogenic::DevicePrepareSpecification spec;
                    spec.maximum_block_size = 256; spec.audio_inputs = 2;
                    spec.audio_outputs = 2;
                    auto processor = effect->source_factory();
                    if (!processor->prepare(spec, state, error)) return 6;
                    processor->activate();
                    std::vector<float> in_l(block), in_r(block), out_l(block), out_r(block);
                    for (std::size_t frame = 0; frame < block; ++frame) {
                        in_l[frame] = std::sin(float(frame) * 0.07F);
                        in_r[frame] = std::cos(float(frame) * 0.11F);
                    }
                    neurogenic::DeviceProcessContext context{in_l, in_r, out_l, out_r,
                        {}, {}, {901}, 48000};
                    for (unsigned warm = 0; warm < 256; ++warm) processor->process(context);
                    std::vector<long long> samples; samples.reserve(128);
                    unsigned overruns{};
                    for (unsigned iteration = 0; iteration < 128; ++iteration) {
                        const auto begin = std::chrono::steady_clock::now();
                        processor->process(context);
                        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - begin).count();
                        samples.push_back(ns);
                        overruns += ns > static_cast<long long>(block) * 1000000000LL / 48000;
                    }
                    std::sort(samples.begin(), samples.end());
                    std::cout << "neurogenic.granular-effect-benchmark.v1 clouds=2"
                              << " budget=" << budget << " block=" << block
                              << " interpolation=" << (quality ? "cubic" : "linear")
                              << " feedback=" << feedback
                              << " median_ns=" << samples[samples.size()/2]
                              << " p95_ns=" << samples[samples.size()*95/100]
                              << " peak_ns=" << samples.back()
                              << " deadline_overruns=" << overruns
                              << " history_bytes=" << 8U * 48000U * 2U * sizeof(float)
                              << '\n';
                    processor->deactivate();
                }
}
