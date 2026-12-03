#include "neurogenic/application/device_parameters.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace neurogenic {
DeviceParameterService::DeviceParameterService(DeviceRegistry &registry,
                                               EventSink sink)
    : registry_(registry), sink_(std::move(sink)) {}

void DeviceParameterService::changed(std::string status) {
    status_ = std::move(status);
    error_.clear();
    if (revision_ != std::numeric_limits<std::uint64_t>::max()) ++revision_;
}

bool DeviceParameterService::adopt_configuration(
    const DeviceGraphConfiguration &configuration, std::string &error) {
    DeviceGraphConfiguration candidate = configuration;
    std::set<std::uint64_t> identities;
    for (auto &entry : candidate.instances) {
        if (!identities.insert(entry.state.instance.value).second ||
            !validate_device_state(entry.state, error)) {
            error = "invalid or duplicate device instance";
            error_ = error;
            return false;
        }
        const auto *device = registry_.resolve(entry.state.type.value);
        if (!device) continue;
        if (device->category != entry.category) {
            error = "device category is incompatible";
            error_ = error;
            return false;
        }
        if (entry.state.parameter_values.empty()) {
            if (entry.state.parameters.size() > device->parameters.size()) {
                error = "legacy parameter state is oversized";
                error_ = error;
                return false;
            }
            for (std::size_t i = 0; i < device->parameters.size(); ++i)
                entry.state.parameter_values.push_back(
                    {device->parameters[i].id,
                     i < entry.state.parameters.size()
                         ? entry.state.parameters[i]
                         : device->parameters[i].default_value});
            entry.state.parameters.clear();
        }
        for (auto &value : entry.state.parameter_values) {
            const auto found = std::find_if(
                device->parameters.begin(), device->parameters.end(),
                [&](const auto &parameter) { return parameter.id == value.id; });
            if (found == device->parameters.end() ||
                !std::isfinite(value.value) || value.value < found->minimum ||
                value.value > found->maximum) {
                error = "device parameter state is incompatible";
                error_ = error;
                return false;
            }
            value.value = quantize_device_parameter(*found, value.value);
        }
    }
    configuration_ = std::move(candidate);
    if (selected_.value &&
        std::none_of(configuration_.instances.begin(),
                     configuration_.instances.end(), [&](const auto &entry) {
                         return entry.state.instance == selected_;
                     })) {
        selected_ = {};
        page_ = 0;
    }
    changed(configuration_.instances.empty() ? "empty" : "ready");
    error.clear();
    return true;
}

bool DeviceParameterService::resolve(DeviceInstanceId instance,
                                     const DeviceParameterId &parameter,
                                     Resolved &result, std::string &error) {
    const auto entry = std::find_if(
        configuration_.instances.begin(), configuration_.instances.end(),
        [&](const auto &value) { return value.state.instance == instance; });
    if (entry == configuration_.instances.end()) {
        error = "unknown device instance";
        return false;
    }
    const auto *device = registry_.resolve(entry->state.type.value);
    if (!device) {
        error = "device implementation is unavailable";
        return false;
    }
    const auto descriptor = std::find_if(
        device->parameters.begin(), device->parameters.end(),
        [&](const auto &value) { return value.id == parameter; });
    if (descriptor == device->parameters.end()) {
        error = "unknown device parameter";
        return false;
    }
    const auto value = std::find_if(
        entry->state.parameter_values.begin(), entry->state.parameter_values.end(),
        [&](const auto &candidate) { return candidate.id == parameter; });
    if (value == entry->state.parameter_values.end()) {
        error = "device parameter has no authoritative value";
        return false;
    }
    result = {&*entry, device, &*descriptor,
              static_cast<std::uint32_t>(descriptor - device->parameters.begin()),
              &*value};
    return true;
}

bool DeviceParameterService::deliver(Resolved &resolved, float value,
                                     DeviceEventType type,
                                     std::uint32_t frame_offset,
                                     std::string &error) {
    if (resolved.parameter->read_only || !resolved.parameter->available) {
        error = "device parameter is unavailable";
        return false;
    }
    if (!std::isfinite(value)) {
        error = "device parameter value must be finite";
        return false;
    }
    value = quantize_device_parameter(*resolved.parameter, value);
    DeviceEvent event{type, frame_offset, resolved.runtime_index,
                      resolved.instance->state.instance, {}, value, 0};
    if (!sink_ || !sink_(event)) {
        error = "device parameter event admission failed";
        error_ = error;
        return false;
    }
    // Base-value adoption follows bounded event admission. Modulation is an
    // effective-value event and must not overwrite authored/persisted state.
    if (type == DeviceEventType::parameter)
        resolved.value->value = value;
    changed(type == DeviceEventType::modulation ? "modulated" : "changed");
    error.clear();
    return true;
}

bool DeviceParameterService::set(DeviceInstanceId instance,
                                 const DeviceParameterId &parameter, float value,
                                 std::uint32_t offset, std::string &error) {
    Resolved resolved;
    return resolve(instance, parameter, resolved, error) &&
           deliver(resolved, value, DeviceEventType::parameter, offset, error);
}
bool DeviceParameterService::set_normalized(
    DeviceInstanceId instance, const DeviceParameterId &parameter,
    float normalized, std::uint32_t offset, std::string &error) {
    Resolved resolved;
    if (!resolve(instance, parameter, resolved, error) ||
        !std::isfinite(normalized) || normalized < 0 || normalized > 1) {
        if (error.empty()) error = "normalized device value must be 0..1";
        return false;
    }
    return deliver(resolved,
                   denormalize_device_parameter(*resolved.parameter, normalized),
                   DeviceEventType::parameter, offset, error);
}
bool DeviceParameterService::adjust(DeviceInstanceId instance,
                                    const DeviceParameterId &parameter,
                                    float steps, bool fine,
                                    std::string &error) {
    Resolved resolved;
    if (!resolve(instance, parameter, resolved, error) || !std::isfinite(steps))
        return false;
    // Fine mode refines continuous domains. Discrete parameters always move
    // by complete declared steps so an encoder detent cannot become a no-op.
    const auto scale = fine &&
                               resolved.parameter->kind ==
                                   DeviceParameterKind::continuous
                           ? 0.1F
                           : 1.0F;
    if (resolved.parameter->mapping == DeviceParameterMapping::logarithmic) {
        const auto normalized = normalize_device_parameter(
            *resolved.parameter, resolved.value->value);
        return deliver(resolved,
                       denormalize_device_parameter(
                           *resolved.parameter,
                           std::clamp(normalized + steps * 0.01F * scale,
                                      0.0F, 1.0F)),
                       DeviceEventType::parameter, 0, error);
    }
    return deliver(resolved,
                   resolved.value->value +
                       steps * resolved.parameter->step * scale,
                   DeviceEventType::parameter, 0, error);
}
bool DeviceParameterService::reset(DeviceInstanceId instance,
                                   const DeviceParameterId &parameter,
                                   std::string &error) {
    Resolved resolved;
    return resolve(instance, parameter, resolved, error) &&
           deliver(resolved, resolved.parameter->default_value,
                   DeviceEventType::parameter, 0, error);
}
bool DeviceParameterService::automation(DeviceInstanceId instance,
                                        const DeviceParameterId &parameter,
                                        float value, std::uint32_t offset,
                                        std::string &error) {
    Resolved resolved;
    if (!resolve(instance, parameter, resolved, error)) return false;
    if (!resolved.parameter->automatable) {
        error = "device parameter is not automatable";
        return false;
    }
    return deliver(resolved, value, DeviceEventType::parameter, offset, error);
}
bool DeviceParameterService::modulation(DeviceInstanceId instance,
                                        const DeviceParameterId &parameter,
                                        float value, std::uint32_t offset,
                                        std::string &error) {
    Resolved resolved;
    if (!resolve(instance, parameter, resolved, error)) return false;
    if (!resolved.parameter->modulatable) {
        error = "device parameter is not modulatable";
        return false;
    }
    return deliver(resolved, value, DeviceEventType::modulation, offset, error);
}
bool DeviceParameterService::select_instance(DeviceInstanceId instance,
                                             std::string &error) {
    if (std::none_of(configuration_.instances.begin(), configuration_.instances.end(),
                     [&](const auto &entry) {
                         return entry.state.instance == instance;
                     })) {
        error = "unknown device instance";
        return false;
    }
    selected_ = instance;
    page_ = 0;
    changed("selected");
    error.clear();
    return true;
}
bool DeviceParameterService::select_page(std::size_t page, std::string &error) {
    const auto state = snapshot();
    if (page >= state.pages.size()) {
        error = "device parameter page is out of range";
        return false;
    }
    page_ = page;
    changed("page-selected");
    error.clear();
    return true;
}
bool DeviceParameterService::select_context(std::string_view context,
                                            std::string &error) {
    const auto state = snapshot();
    const auto found = std::find_if(state.pages.begin(), state.pages.end(),
        [&](const auto &page) { return page.context_id == context; });
    if (found == state.pages.end()) {
        error = "device parameter context is unavailable";
        return false;
    }
    page_ = static_cast<std::size_t>(found - state.pages.begin());
    changed("context-selected");
    error.clear();
    return true;
}
bool DeviceParameterService::set_bypass(DeviceInstanceId instance, bool bypass,
                                        std::string &error) {
    const auto found = std::find_if(
        configuration_.instances.begin(), configuration_.instances.end(),
        [&](const auto &entry) { return entry.state.instance == instance; });
    if (found == configuration_.instances.end() ||
        found->category != DeviceCategory::audio_effect) {
        error = "only an audio effect can be bypassed";
        return false;
    }
    found->state.bypass = bypass;
    changed(bypass ? "bypassed" : "enabled");
    error.clear();
    return true;
}

GenericDeviceInteractionSnapshot DeviceParameterService::snapshot() const {
    GenericDeviceInteractionSnapshot result;
    result.revision = revision_;
    const auto inventory = registry_.snapshot();
    result.inventory_revision = inventory.revision;
    result.devices = inventory.devices;
    result.selected_instance = selected_;
    result.selected_page = page_;
    result.status = status_;
    result.error = error_;
    for (const auto &entry : configuration_.instances) {
        result.instances.push_back({entry.state.type, entry.state.instance,
                                    entry.category, entry.track,
                                    entry.routing_scope, entry.routing,
                                    entry.state.bypass,
                                    registry_.resolve(entry.state.type.value) ==
                                        nullptr,
                                    entry.state.parameter_values,
                                    entry.state.assets});
        if (entry.state.instance == selected_) {
            if (const auto *device = registry_.resolve(entry.state.type.value))
                result.pages = resolve_device_parameter_pages(*device);
        }
    }
    if (result.selected_page < result.pages.size())
        result.selected_context = result.pages[result.selected_page].context_id;
    return result;
}
} // namespace neurogenic
