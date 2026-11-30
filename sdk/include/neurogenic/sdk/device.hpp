#pragma once
#include "neurogenic/device/assets.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/device/registry.hpp"
#include "neurogenic/dsp/granular.hpp"
#include "neurogenic/sdk/version.hpp"

namespace neurogenic::sdk {
using Processor = DeviceProcessor;
using Descriptor = DeviceDescriptor;
using Parameter = DeviceParameterDescriptor;
using Event = DeviceEvent;
using EventType = DeviceEventType;
using ProcessContext = DeviceProcessContext;
using PrepareSpecification = DevicePrepareSpecification;
using InstanceState = DeviceInstanceState;
using PreparedAssets = PreparedDeviceAssets;
using PreparedAsset = PreparedSampleAsset;
using Registry = DeviceRegistry;

struct ResourceDeclaration {
    std::uint32_t maximum_voices{};
    std::uint32_t persistent_bytes{};
    std::uint16_t maximum_events_per_block{256};
};

[[nodiscard]] inline bool register_device(
    Registry &registry, Descriptor descriptor,
    std::vector<DeviceTypeId> aliases, std::string &error) {
    return registry.register_device(std::move(descriptor), std::move(aliases),
                                    error);
}
} // namespace neurogenic::sdk
