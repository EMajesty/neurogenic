#include "neurogenic/application/device_parameters.hpp"
#include "neurogenic/application/control.hpp"
#include "neurogenic/application/controller_session.hpp"
#include "neurogenic/application/reference_controller.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/project/project.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <filesystem>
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
    DeviceParameterDescriptor stepped;
    stepped.id.value = "stepped";
    stepped.name = "Stepped";
    stepped.kind = DeviceParameterKind::integer;
    stepped.minimum = 2;
    stepped.maximum = 14;
    stepped.default_value = 6;
    stepped.step = 4;
    require(validate_device_parameter_descriptor(stepped, error), error.c_str());
    require(quantize_device_parameter(stepped, 11) == 10 &&
                denormalize_device_parameter(stepped, 1) == 14 &&
                quantize_device_parameter(
                    stepped, std::numeric_limits<float>::quiet_NaN()) == 6,
            "integer step or non-finite quantization semantics are incorrect");
    stepped.default_value = 7;
    require(!validate_device_parameter_descriptor(stepped, error),
            "misaligned discrete default was accepted");
    DeviceParameterDescriptor continuous = stepped;
    continuous.kind = DeviceParameterKind::continuous;
    continuous.minimum = 0;
    continuous.maximum = 1;
    continuous.default_value = 0.5F;
    continuous.step = 0.01F;
    require(quantize_device_parameter(continuous, 0.625F) == 0.625F,
            "continuous authored values were destructively step-quantized");
    DeviceParameterDescriptor read_only = continuous;
    read_only.id.value = "meter";
    read_only.name = "Meter";
    read_only.read_only = true;
    read_only.automatable = false;
    require(validate_device_parameter_descriptor(read_only, error), error.c_str());
    auto read_only_device = *registry.resolve(proof_rich_instrument_type);
    read_only_device.type.value = "org.neurogenic.test.read-only";
    read_only_device.parameters = {read_only};
    require(registry.register_device(std::move(read_only_device), {}, error),
            error.c_str());

    DeviceDescriptor page_device;
    page_device.type.value = "org.neurogenic.test.pages";
    auto first = stepped;
    first.default_value = 6;
    first.id.value = "a";
    first.group = "Shared label";
    first.group_id = "group-a";
    auto second = first;
    second.id.value = "b";
    second.group_id = "group-b";
    page_device.parameters = {first, second};
    const auto distinct_pages = resolve_device_parameter_pages(page_device);
    require(distinct_pages.size() == 2 &&
                distinct_pages[0].id != distinct_pages[1].id,
            "stable parameter group identities collided");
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
    require(!service.set({41}, {"gain"},
                         std::numeric_limits<float>::infinity(), 0, error),
            "non-finite authoritative parameter value was accepted");
    require(admitted.back().runtime_parameter == 1 &&
                admitted.back().frame_offset == 17 &&
                std::abs(admitted.back().value - std::sqrt(20.0F * 20000.0F)) <
                    1.0F,
            "logarithmic normalized delivery was incorrect");
    require(service.adjust({41}, {"mode"}, 1, false, error), error.c_str());
    require(admitted.back().runtime_parameter == 5 && admitted.back().value == 1,
            "enumerated adjustment was incorrect");
    DeviceGraphConfiguration read_only_configuration;
    DeviceInstanceConfiguration read_only_instance;
    read_only_instance.category = DeviceCategory::instrument;
    read_only_instance.state.type.value = "org.neurogenic.test.read-only";
    read_only_instance.state.instance.value = 77;
    read_only_instance.state.state_format.value = 1;
    read_only_instance.state.parameter_values = {{{"meter"}, 0.25F}};
    read_only_configuration.instances.push_back(read_only_instance);
    DeviceParameterService read_only_service(registry,
        [](const DeviceEvent &) { return true; });
    require(read_only_service.adopt_configuration(read_only_configuration, error),
            error.c_str());
    require(!read_only_service.set({77}, {"meter"}, 0.5F, 0, error) &&
                error == "device parameter is unavailable",
            "read-only parameter accepted an authored edit");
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

    Project project;
    project.name = "Generic device persistence";
    project.devices = service.configuration();
    const auto persistence = std::filesystem::temp_directory_path() /
                             "neurogenic-device-parameter-project";
    std::filesystem::remove_all(persistence);
    save_project(project, persistence);
    const auto reopened = load_project(persistence);
    require(reopened.devices.instances.size() == 1 &&
                reopened.devices.instances[0].state.instance.value == 41 &&
                reopened.devices.instances[0].state.parameter_values ==
                    project.devices.instances[0].state.parameter_values,
            "project round-trip lost generic graph identity or parameter state");
    DeviceRegistry unavailable_registry;
    DeviceParameterService unavailable(unavailable_registry,
                                       [](const DeviceEvent &) { return true; });
    require(unavailable.adopt_configuration(reopened.devices, error) &&
                unavailable.snapshot().instances[0].missing,
            "missing implementation did not preserve generic device state");
    register_proof_device_factories(unavailable_registry, error);
    require(error.empty() &&
                unavailable.adopt_configuration(reopened.devices, error) &&
                !unavailable.snapshot().instances[0].missing,
            "restored implementation did not recover preserved device state");
    std::filesystem::remove_all(persistence);

    Timeline authored;
    Track authored_track;
    authored_track.id = 7;
    authored_track.name = "Generic";
    authored_track.instrument_id = std::string(sample_instrument_id);
    authored_track.instrument_instance_id = 1;
    authored_track.pattern.length = ticks_per_quarter;
    authored.tracks.push_back(authored_track);
    auto engine_owner = std::make_unique<AudioEngine>(48000, 64);
    auto timeline_owner = std::make_unique<TimelineService>(
        [&](const Timeline &value, std::string &publication_error) {
            return engine_owner->queue_timeline(value, publication_error);
        }, authored);
    auto samples_owner = std::make_unique<SampleManager>(*engine_owner);
    auto application_owner = std::make_unique<ApplicationService>(
        *engine_owner, *timeline_owner, *samples_owner);
    auto &application = *application_owner;
    auto assigned = application.execute(
        {"device.instrument-set.v1",
         {{"track_id", std::int64_t{7}},
          {"type_id", std::string(proof_rich_instrument_type)},
          {"instance_id", std::int64_t{91}}}});
    require(assigned.accepted, assigned.error.c_str());
    const auto pending_parameter = application.execute(
        {"device.parameter-set.v1",
         {{"instance_id", std::int64_t{91}},
          {"parameter_id", std::string("gain")},
          {"value", 0.75}}});
    require(!pending_parameter.accepted,
            "parameter edit raced a pending graph activation");
    std::array<float, 64> left{}, right{};
    engine_owner->process(left, right);
    auto application_state = application.snapshot();
    require(application_state.generic_devices.instances.size() == 1 &&
                application_state.project_dirty,
            "acknowledged graph authoring was not adopted by the application");
    require(application_state.can_undo,
            "acknowledged graph authoring did not enter unified history");
    auto undo = application.execute({"edit.undo.v1", {}});
    require(undo.accepted, undo.error.c_str());
    engine_owner->process(left, right);
    require(application.snapshot().generic_devices.instances.empty(),
            "graph Undo did not restore the active generic graph");
    auto redo = application.execute({"edit.redo.v1", {}});
    require(redo.accepted, redo.error.c_str());
    engine_owner->process(left, right);
    require(application.snapshot().generic_devices.instances.size() == 1,
            "graph Redo did not restore the active generic graph");
    auto live_on = application.execute(
        {"instrument.note-on.v1",
         {{"note", std::int64_t{64}}, {"velocity", 0.8},
          {"instance_id", std::int64_t{91}}}});
    require(live_on.accepted, live_on.error.c_str());
    require(application.execute(
                {"device.instrument-set.v1",
                 {{"track_id", std::int64_t{7}},
                  {"type_id", std::string(proof_instrument_type)},
                  {"instance_id", std::int64_t{92}}}}).accepted == false,
            "instrument replacement accepted while its note was held");
    require(application.execute(
                {"device.browser-open.v1", {}}).accepted,
            "focus change during held generic note failed");
    auto live_off = application.execute(
        {"instrument.note-off.v1",
         {{"note", std::int64_t{64}},
          {"instance_id", std::int64_t{91}}}});
    require(live_off.accepted, live_off.error.c_str());
    require(application.execute(
                {"device.parameter-set.v1",
                 {{"instance_id", std::int64_t{91}},
                  {"parameter_id", std::string("gain")},
                  {"value", 0.75}}}).accepted,
            "parameter edit after graph activation was rejected");
    auto parameter_undo = application.execute({"edit.undo.v1", {}});
    require(parameter_undo.accepted, parameter_undo.error.c_str());
    engine_owner->process(left, right);
    const auto undone_parameters =
        application.snapshot().generic_devices.instances[0].parameters;
    const auto undone_gain = std::find_if(
        undone_parameters.begin(), undone_parameters.end(),
        [](const auto &value) { return value.id.value == "gain"; });
    require(undone_gain != undone_parameters.end() &&
                std::fabs(undone_gain->value - 0.75F) > 1e-5F,
            "parameter Undo did not restore identity-owned state");
    auto parameter_redo = application.execute({"edit.redo.v1", {}});
    require(parameter_redo.accepted, parameter_redo.error.c_str());
    engine_owner->process(left, right);
    auto macro = application.execute(
        {"macro.create.v1",
         {{"name", std::string("Generic gain")},
          {"owner", std::string("track")},
          {"owner_id", std::int64_t{7}}, {"value", 0.0}}});
    require(macro.accepted, macro.error.c_str());
    const auto macro_id = application.snapshot().performance_macros.macros.front().id;
    auto assignment = application.execute(
        {"macro.assignment-set.v1",
         {{"macro_id", static_cast<std::int64_t>(macro_id)},
          {"destination", std::string("device.91.gain")},
          {"minimum", 0.1}, {"maximum", 1.0}}});
    require(assignment.accepted, assignment.error.c_str());
    const auto macro_state = application.snapshot();
    require(std::any_of(macro_state.modulation.routes.begin(),
                        macro_state.modulation.routes.begin() +
                            macro_state.modulation.route_count,
                        [](const auto &route) {
                            return route.destination.target ==
                                       ParameterTarget::generic_device &&
                                   route.destination.instance == 91;
                        }),
            "generic macro assignment did not enter the ordinary modulation graph");
    require(application.execute(
                {"macro.value-set.v1",
                 {{"id", static_cast<std::int64_t>(macro_id)},
                  {"value", 1.0}}}).accepted,
            "generic macro value change was rejected");
    require(application.execute(
                {"device.instance-select.v1",
                 {{"instance_id", std::int64_t{91}}}}).accepted,
            "generic instance selection failed");
    ControllerSession controller(application,
                                 reference_controller_v2_descriptor(),
                                 reference_controller_v2_profile(), "generic");
    controller.set_context("sound");
    controller.observe(application.snapshot(), true);
    std::string controller_error;
    require(controller.input({"parameter.1", 1.0, 0.0, true, 1, 1},
                             controller_error),
            controller_error.c_str());
    const auto dispatched = application.dispatch_pending();
    require(dispatched.size() == 1 && dispatched[0].accepted,
            "controller parameter action was not dispatched");
    require(application.snapshot().generic_devices.instances[0]
                    .parameters[0].value > 0.25F,
            "actual controller session did not adjust generic parameter");
    samples_owner->shutdown();
    return 0;
}
