#include "neurogenic/device/registry.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace neurogenic;
namespace {
void require(bool condition, const char *message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
DeviceDescriptor synthetic(std::string id = "example.vendor.synthetic.v1") {
    DeviceDescriptor descriptor;
    descriptor.type.value = std::move(id);
    descriptor.display_name = "Synthetic discovery-only device";
    descriptor.vendor = "Example";
    descriptor.description = "Registry test device with no EffectProcessorType";
    descriptor.category = DeviceCategory::audio_effect;
    descriptor.backend = DeviceBackend::native;
    descriptor.factory = DeviceFactoryBoundary::descriptor_only;
    descriptor.capabilities = DeviceCapability::audio_input |
                              DeviceCapability::audio_output |
                              DeviceCapability::parameters;
    descriptor.ports = {2, 2, 2, 2, false, false};
    descriptor.parameters = {{"example.amount"}};
    return descriptor;
}
}

int main() {
    DeviceRegistry registry;
    std::string error;
    require(register_builtin_devices(registry, error), error.c_str());
    const auto builtins = registry.snapshot();
    require(builtins.devices.size() == 6 && builtins.revision == 6,
            "built-in inventory or revision mismatch");
    require(std::all_of(builtins.devices.begin(), builtins.devices.end(),
                        [](const auto &device) {
                            return device.backend == DeviceBackend::native &&
                                   device.factory ==
                                       DeviceFactoryBoundary::legacy_adapter &&
                                   device.state_supported;
                        }),
            "built-in capability reporting was inaccurate");
    require(registry.resolve("sample.main") != nullptr &&
                registry.resolve("sample.instrument.v1") ==
                    registry.resolve("sample.main"),
            "stable identity or compatibility alias lookup failed");
    for (std::size_t i = 1; i < builtins.devices.size(); ++i)
        require(builtins.devices[i - 1].type.value <
                    builtins.devices[i].type.value,
                "enumeration was not deterministic by stable identity");

    const auto before = registry.revision();
    require(registry.register_device(synthetic(), {{"legacy.synthetic"}}, error),
            error.c_str());
    require(registry.revision() == before + 1 &&
                registry.resolve("legacy.synthetic") != nullptr,
            "synthetic non-enum device was not discoverable");
    require(!registry.register_device(synthetic(), {}, error),
            "duplicate type identity was accepted");
    require(!registry.register_device(synthetic("legacy.synthetic"), {}, error),
            "alias collision was accepted");
    auto invalid = synthetic("invalid identity");
    require(!registry.register_device(std::move(invalid), {}, error),
            "invalid descriptor was accepted");

    DeviceInstanceId instance{7};
    DeviceRoutingId route{7};
    DeviceAssetId asset{7};
    require(instance.value == route.value && route.value == asset.value,
            "identity wrapper fixture failed");

    DeviceRegistry bounded;
    for (std::size_t i = 0; i < DeviceRegistry::maximum_devices; ++i) {
        auto descriptor = synthetic("example.capacity." + std::to_string(i));
        require(bounded.register_device(std::move(descriptor), {}, error),
                "registry rejected an in-capacity descriptor");
    }
    require(!bounded.register_device(synthetic("example.capacity.overflow"), {},
                                     error),
            "registry capacity overflow was accepted");
    std::cout << "device registry tests passed\n";
}
