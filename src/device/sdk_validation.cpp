#include "neurogenic/sdk/validation.hpp"
#include <set>

namespace neurogenic::sdk {
ValidationReport validate(const Descriptor &descriptor,
                          const ResourceDeclaration &resources) {
    if (descriptor.type.value.empty() || !descriptor.source_factory)
        return {false, "SDK device requires stable type identity and factory"};
    if (resources.maximum_events_per_block == 0 ||
        resources.maximum_events_per_block >
            PreparedDeviceGraph::maximum_events_per_block)
        return {false, "event declaration exceeds host admission limit"};
    std::set<std::string> identities;
    for (const auto &parameter : descriptor.parameters) {
        std::string error;
        if (!validate_device_parameter_descriptor(parameter, error))
            return {false, error};
        if (!identities.insert(parameter.id.value).second)
            return {false, "duplicate parameter identity"};
    }
    return {true, {}};
}
} // namespace neurogenic::sdk
