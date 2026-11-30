#include <neurogenic/sdk/device.hpp>
#include <array>

int main() {
    std::array<float, 8> source{0, 1, 0, -1, 0, 1, 0, -1};
    neurogenic::granular::Kernel kernel(48000, 103);
    kernel.set_source({{1}, 1, source.data(), source.size(), 1, 48000, 0,
                       source.size()});
    neurogenic::granular::Parameters parameters;
    parameters.density = 0;
    parameters.window = neurogenic::granular::Window::rectangular;
    parameters.boundary = neurogenic::granular::Boundary::wrap;
    kernel.set_parameters(parameters);
    if (!kernel.trigger(0)) return 1;
    std::array<float, 32> left{}, right{};
    kernel.process(left, right);
    return kernel.diagnostics().started == 1 ? 0 : 2;
}
