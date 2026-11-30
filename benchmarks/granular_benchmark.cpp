#include "neurogenic/dsp/granular.hpp"
#include <array>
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
}
