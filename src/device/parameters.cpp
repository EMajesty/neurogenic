#include "neurogenic/device/registry.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>

namespace neurogenic {
bool validate_device_parameter_descriptor(
    const DeviceParameterDescriptor &value, std::string &error) {
    const auto finite = std::isfinite(value.minimum) &&
                        std::isfinite(value.maximum) &&
                        std::isfinite(value.default_value) &&
                        std::isfinite(value.step);
    const auto discrete = value.kind == DeviceParameterKind::integer ||
                          value.kind == DeviceParameterKind::boolean ||
                          value.kind == DeviceParameterKind::enumeration;
    const auto integral = [](float number) {
        return std::fabs(number - std::round(number)) <= 0.000001F;
    };
    const auto default_steps = finite
        ? (value.default_value - value.minimum) / value.step
        : 0.0F;
    if (value.id.value.empty() || value.name.empty() || !finite ||
        value.minimum >= value.maximum || value.step <= 0.0F ||
        value.default_value < value.minimum ||
        value.default_value > value.maximum ||
        (value.mapping == DeviceParameterMapping::logarithmic &&
         value.minimum <= 0.0F) ||
        (value.kind == DeviceParameterKind::boolean &&
         (value.minimum != 0.0F || value.maximum != 1.0F ||
          value.step != 1.0F)) ||
        (discrete &&
         (!integral(value.minimum) || !integral(value.maximum) ||
          !integral(value.step) || !integral(default_steps))) ||
        (value.kind == DeviceParameterKind::enumeration &&
         (value.enumeration_labels.empty() || value.minimum != 0.0F ||
          value.maximum != value.enumeration_labels.size() - 1U)) ||
        (value.kind != DeviceParameterKind::enumeration &&
         !value.enumeration_labels.empty()) ||
        (value.read_only &&
         (value.automatable || value.modulatable || value.lockable ||
          value.per_note_modulation)) ||
        (value.per_note_modulation && !value.modulatable)) {
        error = "invalid device parameter descriptor";
        return false;
    }
    error.clear();
    return true;
}

float quantize_device_parameter(const DeviceParameterDescriptor &descriptor,
                                float value) noexcept {
    if (!std::isfinite(value)) return descriptor.default_value;
    value = std::clamp(value, descriptor.minimum, descriptor.maximum);
    if (descriptor.kind == DeviceParameterKind::continuous)
        return value;
    if (descriptor.kind == DeviceParameterKind::boolean)
        return value >= 0.5F ? 1.0F : 0.0F;
    const auto steps = std::round((value - descriptor.minimum) / descriptor.step);
    return std::clamp(descriptor.minimum + steps * descriptor.step,
                      descriptor.minimum, descriptor.maximum);
}

float normalize_device_parameter(const DeviceParameterDescriptor &descriptor,
                                 float value) noexcept {
    if (!std::isfinite(value)) return 0.0F;
    value = std::clamp(value, descriptor.minimum, descriptor.maximum);
    if (descriptor.mapping == DeviceParameterMapping::logarithmic)
        return std::log(value / descriptor.minimum) /
               std::log(descriptor.maximum / descriptor.minimum);
    return (value - descriptor.minimum) /
           (descriptor.maximum - descriptor.minimum);
}

float denormalize_device_parameter(const DeviceParameterDescriptor &descriptor,
                                   float normalized) noexcept {
    if (!std::isfinite(normalized)) return descriptor.default_value;
    normalized = std::clamp(normalized, 0.0F, 1.0F);
    const auto value = descriptor.mapping == DeviceParameterMapping::logarithmic
        ? descriptor.minimum * std::pow(descriptor.maximum / descriptor.minimum,
                                        normalized)
        : descriptor.minimum +
              (descriptor.maximum - descriptor.minimum) * normalized;
    return quantize_device_parameter(descriptor, value);
}

std::string format_device_parameter(const DeviceParameterDescriptor &descriptor,
                                    float value) {
    if (!std::isfinite(value)) return "Unavailable";
    value = quantize_device_parameter(descriptor, value);
    if (descriptor.kind == DeviceParameterKind::boolean)
        return value != 0.0F ? "On" : "Off";
    if (descriptor.kind == DeviceParameterKind::enumeration) {
        const auto index = static_cast<std::size_t>(value);
        return index < descriptor.enumeration_labels.size()
                   ? descriptor.enumeration_labels[index]
                   : "Unavailable";
    }
    std::ostringstream stream;
    if (descriptor.kind == DeviceParameterKind::integer)
        stream << static_cast<long long>(std::llround(value));
    else if (std::fabs(value) >= 100.0F)
        stream << std::fixed << std::setprecision(0) << value;
    else
        stream << std::fixed << std::setprecision(2) << value;
    if (!descriptor.unit.empty()) stream << ' ' << descriptor.unit;
    return stream.str();
}

std::vector<DeviceParameterPage>
resolve_device_parameter_pages(const DeviceDescriptor &device) {
    struct GroupKey {
        std::uint16_t preferred{};
        std::string identity, label;
        auto operator<=>(const GroupKey &) const = default;
    };
    std::map<GroupKey,
             std::vector<const DeviceParameterDescriptor *>> groups;
    for (const auto &parameter : device.parameters) {
        const auto label = !parameter.page.empty()
                               ? parameter.page
                               : (!parameter.group.empty() ? parameter.group
                                                           : "Parameters");
        const auto identity = !parameter.page_id.empty()
            ? parameter.page_id
            : (!parameter.group_id.empty() ? parameter.group_id
                                            : label);
        groups[{parameter.preferred_page, identity, label}].push_back(&parameter);
    }
    std::vector<DeviceParameterPage> result;
    for (auto &[key, values] : groups) {
        std::stable_sort(values.begin(), values.end(), [](const auto *a,
                                                           const auto *b) {
            if (a->preferred_order != b->preferred_order)
                return a->preferred_order < b->preferred_order;
            return a->id.value < b->id.value;
        });
        for (std::size_t begin = 0; begin < values.size(); begin += 8) {
            DeviceParameterPage page;
            page.label = key.label;
            page.context_id = key.identity;
            page.id = device.type.value + "." + std::to_string(key.preferred) +
                      "." + key.identity + "." +
                      std::to_string(begin / 8);
            const auto end = std::min(begin + 8, values.size());
            for (auto index = begin; index < end; ++index)
                page.parameters.push_back(values[index]->id);
            result.push_back(std::move(page));
        }
    }
    return result;
}
} // namespace neurogenic
