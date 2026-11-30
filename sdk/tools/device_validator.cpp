#include "example_devices.hpp"
#include "neurogenic/sdk/validation.hpp"
#include <fstream>
#include <iostream>
#include <map>

namespace {
std::map<std::string, std::string> manifest(const char *path) {
    std::ifstream input(path); std::map<std::string, std::string> result;
    for (std::string line; std::getline(input, line);) {
        const auto equal = line.find('=');
        if (equal == std::string::npos || line.starts_with('[')) continue;
        auto key = line.substr(0, equal), value = line.substr(equal + 1);
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t\""));
        value.erase(value.find_last_not_of(" \t\"") + 1);
        result.emplace(std::move(key), std::move(value));
    }
    return result;
}
}

int main(int argc, char **argv) {
    neurogenic::DeviceRegistry registry;
    std::string error;
    if (!register_neurogenic_sdk_examples(registry, error)) {
        std::cerr << error << '\n'; return 1;
    }
    const auto snapshot = registry.snapshot();
    if (snapshot.devices.size() != 4) return 2;
    for (const auto &descriptor : snapshot.devices) {
        const auto report = neurogenic::sdk::validate(descriptor);
        if (!report.valid) { std::cerr << report.message << '\n'; return 3; }
        auto processor = descriptor.source_factory();
        neurogenic::DevicePrepareSpecification specification;
        specification.audio_inputs = descriptor.ports.minimum_audio_inputs;
        specification.audio_outputs = descriptor.ports.minimum_audio_outputs;
        neurogenic::DeviceInstanceState state;
        state.type = descriptor.type; state.instance.value = 1;
        state.implementation_version = descriptor.implementation_version;
        state.state_format = descriptor.state_format;
        state.audio_inputs = specification.audio_inputs;
        state.audio_outputs = specification.audio_outputs;
        for (const auto &parameter : descriptor.parameters)
            state.parameter_values.push_back({parameter.id, parameter.default_value});
        neurogenic::PreparedDeviceAssets assets;
        std::shared_ptr<neurogenic::Sample> sample;
        if (neurogenic::has_capability(descriptor.capabilities,
                                      neurogenic::DeviceCapability::assets)) {
            sample = std::make_shared<neurogenic::Sample>();
            sample->sample_rate = 48000; sample->channels = 1;
            sample->interleaved = {0.25F, -0.25F};
            const neurogenic::PreparedSampleAsset asset{{1}, 1, sample};
            if (!assets.prepare({&asset, 1}, 48000, error)) return 4;
            state.assets.push_back({1}); specification.prepared_assets = &assets;
        }
        if (!processor->prepare(specification, state, error)) return 4;
        processor->activate(); processor->reset(); processor->deactivate();
        neurogenic::DeviceInstanceState captured;
        if (!processor->capture_state(captured, error) ||
            !neurogenic::validate_device_state(captured, error)) return 5;
    }
    if (argc == 2) {
        const auto values = manifest(argv[1]);
        const auto type = values.find("type-id");
        const auto sdk = values.find("sdk-version");
        if (type == values.end() || sdk == values.end() || sdk->second != "0.1" ||
            !registry.resolve(type->second)) {
            std::cerr << "manifest and compiled descriptor disagree\n"; return 6;
        }
    }
    std::cout << "neurogenic.device-sdk-validation.v1 devices=4 passed\n";
}
