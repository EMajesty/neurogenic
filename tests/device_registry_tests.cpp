#include "neurogenic/device/registry.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <cmath>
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
    DeviceParameterDescriptor amount;
    amount.id.value = "example.amount";
    amount.name = "Amount";
    amount.short_label = "Amt";
    amount.minimum = 0;
    amount.maximum = 1;
    amount.default_value = 0.5F;
    amount.step = 0.01F;
    descriptor.parameters = {amount};
    return descriptor;
}
}

int main() {
    DeviceRegistry registry;
    std::string error;
    const auto registered = register_builtin_devices(registry, error);
    require(registered, error.c_str());
    const auto builtins = registry.snapshot();
    require(builtins.devices.size() == 10 && builtins.revision == 10,
            "built-in inventory or revision mismatch");
    const auto *granular = registry.resolve("synth.granular.v1");
    require(granular && granular->category == DeviceCategory::instrument &&
                granular->source_factory && granular->parameters.size() == 69 &&
                granular->asset_requirements.size() == 2,
            "production granular inventory is inaccurate");
    const auto granular_parameter = [&](std::string_view id) {
        return std::find_if(granular->parameters.begin(), granular->parameters.end(),
            [&](const auto &parameter) { return parameter.id.value == id; });
    };
    require(granular_parameter("decay") != granular->parameters.end() &&
                granular_parameter("sustain") != granular->parameters.end() &&
                granular_parameter("cloud-a-seed") != granular->parameters.end() &&
                granular_parameter("cloud-b-density-sync") != granular->parameters.end() &&
                granular_parameter("cloud-a-scale") != granular->parameters.end() &&
                granular_parameter("resonance") != granular->parameters.end() &&
                granular_parameter("resonance")->available &&
                granular_parameter("resonance")->modulatable,
            "production granular musical descriptors are incomplete");
    const auto *granular_effect = registry.resolve("fx.granular.v1");
    require(granular_effect &&
                granular_effect->category == DeviceCategory::audio_effect &&
                granular_effect->source_factory &&
                granular_effect->parameters.size() == 54 &&
                granular_effect->declared_latency_frames == 0,
            "production granular effect inventory is inaccurate");
    const auto *drone = registry.resolve("synth.drone.v1");
    require(drone && drone->category == DeviceCategory::instrument &&
                drone->source_factory && drone->parameters.size() == 40 &&
                drone->parameters.front().id.value == "pitch" &&
                drone->parameters[7].id.value == "intensity",
            "production drone inventory is inaccurate");
    const auto *drums = registry.resolve("synth.drums.v1");
    require(drums && drums->category == DeviceCategory::instrument &&
                drums->source_factory && drums->parameters.size() == 224 &&
                drums->parameters.front().id.value == "slot-01-engine" &&
                drums->parameters.back().id.value == "slot-16-gate",
            "production drum inventory is inaccurate");
    require(std::all_of(builtins.devices.begin(), builtins.devices.end(),
                        [](const auto &device) {
                            const auto expected =
                                device.category == DeviceCategory::audio_effect ||
                                        device.type.value ==
                                            subtractive_instrument_id ||
                                        device.type.value == sample_instrument_id ||
                                        device.type.value == "synth.granular.v1" ||
                                        device.type.value == "synth.drone.v1" ||
                                        device.type.value == "synth.drums.v1"
                                    ? DeviceFactoryBoundary::source_factory_reserved
                                    : DeviceFactoryBoundary::legacy_adapter;
                            return device.backend == DeviceBackend::native &&
                                   device.factory == expected &&
                                   device.state_supported;
                        }),
            "built-in capability reporting was inaccurate");
    for (const auto &device : builtins.devices)
        if (device.category == DeviceCategory::audio_effect &&
            device.type.value != "fx.granular.v1")
            require(device.source_factory && device.parameters.size() >= 2 &&
                        device.parameters.back().id.value == "wet",
                    "production effect factory or common wet descriptor missing");
    const auto *subtractive = registry.resolve(subtractive_instrument_id);
    require(subtractive && subtractive->source_factory &&
                subtractive->parameters.size() == 12 &&
                subtractive->parameters[0].kind ==
                    DeviceParameterKind::enumeration &&
                subtractive->parameters[10].kind == DeviceParameterKind::boolean,
            "production subtractive synth factory or descriptors are incomplete");
    require(registry.resolve("sample.main") != nullptr &&
                registry.resolve("sample.main")->source_factory &&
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
    auto invalid_slot = synthetic("example.invalid-slot");
    invalid_slot.performance_slots.push_back(
        {"slot-1", "Slot 1", "missing-context", "slot-01-", 0});
    require(!registry.register_device(std::move(invalid_slot), {}, error),
            "performance slot without a parameter context was accepted");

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

    DeviceRegistry proof;
    register_proof_device_factories(proof, error);
    require(error.empty(), error.c_str());
    const auto *rich = proof.resolve(proof_rich_instrument_type);
    require(rich && rich->parameters.size() == 10,
            "descriptor-rich proof device inventory is incomplete");
    const auto pages = resolve_device_parameter_pages(*rich);
    require(pages.size() == 2 && pages[0].parameters.size() == 8 &&
                pages[1].parameters.size() == 2,
            "generic eight-encoder page resolution failed");
    const auto &cutoff = rich->parameters[1];
    const auto midpoint = denormalize_device_parameter(cutoff, 0.5F);
    require(std::fabs(midpoint - std::sqrt(20.0F * 20000.0F)) < 20.0F &&
                std::fabs(normalize_device_parameter(cutoff, midpoint) - 0.5F) <
                    0.01F,
            "logarithmic normalization was not perceptual");
    require(denormalize_device_parameter(rich->parameters[2], 0.5F) == 0.0F,
            "bipolar normalized center was not neutral");
    require(format_device_parameter(rich->parameters[4], 1.0F) == "On" &&
                format_device_parameter(rich->parameters[5], 2.0F) == "Bright",
            "boolean/enumerated display formatting failed");
    auto malformed = rich->parameters[1];
    malformed.minimum = 0;
    require(!validate_device_parameter_descriptor(malformed, error),
            "invalid logarithmic descriptor was accepted");
    malformed = rich->parameters[0];
    malformed.default_value = 2;
    require(!validate_device_parameter_descriptor(malformed, error),
            "out-of-range parameter default was accepted");
    std::cout << "device registry tests passed\n";
}
