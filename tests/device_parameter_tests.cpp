#include "neurogenic/application/device_parameters.hpp"
#include "neurogenic/application/control.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace neurogenic;
namespace {
void require(bool value, const char *message) {
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}
DeviceGraphConfiguration configuration() {
    DeviceGraphConfiguration graph;
    DeviceInstanceConfiguration instance;
    instance.category = DeviceCategory::instrument;
    instance.track = 7;
    instance.state.type.value = proof_rich_instrument_type;
    instance.state.instance = {41};
    instance.state.implementation_version = {1, 0, 0};
    instance.state.state_format = {2};
    instance.state.audio_outputs = 2;
    graph.instances.push_back(std::move(instance));
    return graph;
}
}

int main() {
    ActionRegistry actions;
    require(actions.find("device.parameter-set.v1") != nullptr &&
                actions.find("device.effect-bypass-set.v1") != nullptr,
            "generic device semantic actions were not discoverable");
    DeviceRegistry registry;
    std::string error;
    register_proof_device_factories(registry, error);
    require(error.empty(), error.c_str());
    std::vector<DeviceEvent> admitted;
    DeviceParameterService service(registry, [&](const DeviceEvent &event) {
        admitted.push_back(event); return true;
    });
    require(service.adopt_configuration(configuration(), error), error.c_str());
    require(service.select_instance({41}, error), error.c_str());
    auto state = service.snapshot();
    require(state.pages.size() == 2 && state.pages[0].parameters.size() == 8 &&
                state.pages[1].parameters.size() == 2,
            "descriptor-driven eight-control pages were not produced");
    require(service.set_normalized({41}, {"cutoff"}, 0.5F, 17, error),
            error.c_str());
    require(admitted.back().runtime_parameter == 1 &&
                admitted.back().frame_offset == 17 &&
                std::abs(admitted.back().value - std::sqrt(20.0F * 20000.0F)) <
                    1.0F,
            "logarithmic normalized delivery was incorrect");
    require(service.adjust({41}, {"mode"}, 1, false, error), error.c_str());
    require(admitted.back().runtime_parameter == 5 && admitted.back().value == 1,
            "enumerated adjustment was incorrect");
    const auto base = service.snapshot().instances[0].parameters[0].value;
    require(service.modulation({41}, {"gain"}, 0.8F, 3, error), error.c_str());
    require(service.snapshot().instances[0].parameters[0].value == base,
            "modulation overwrote the authoritative base value");
    require(!service.automation({41}, {"drive"}, 0.5F, 0, error) &&
                error == "device parameter is not automatable",
            "non-automatable parameter accepted automation");

    DeviceParameterService rejecting(registry,
                                     [](const DeviceEvent &) { return false; });
    require(rejecting.adopt_configuration(configuration(), error), error.c_str());
    const auto original = rejecting.snapshot().instances[0].parameters[0].value;
    require(!rejecting.set({41}, {"gain"}, 0.9F, 0, error),
            "rejected command was reported as accepted");
    require(rejecting.snapshot().instances[0].parameters[0].value == original,
            "failed admission changed the visible base value");

    auto persisted = service.configuration().instances[0].state;
    const auto encoded = serialize_device_state(persisted);
    DeviceInstanceState decoded;
    require(deserialize_device_state(encoded, decoded, error), error.c_str());
    std::reverse(decoded.parameter_values.begin(), decoded.parameter_values.end());
    DeviceParameterService reordered(registry, [](const DeviceEvent &) {
        return true;
    });
    auto reordered_graph = configuration();
    reordered_graph.instances[0].state = decoded;
    require(reordered.adopt_configuration(reordered_graph, error), error.c_str());
    const auto values = reordered.snapshot().instances[0].parameters;
    const auto cutoff = std::find_if(values.begin(), values.end(), [](const auto &v) {
        return v.id.value == "cutoff";
    });
    require(cutoff != values.end() && cutoff->value > 600 && cutoff->value < 640,
            "identity-owned state did not survive descriptor reordering");
    return 0;
}
