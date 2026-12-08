#pragma once

#include <cstdint>
#include <cstddef>
#include <compare>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace neurogenic {
class DeviceProcessor;
struct DeviceDescriptor;
struct DevicePrepareSpecification;
struct DeviceInstanceState;
using DeviceFactory = std::unique_ptr<DeviceProcessor> (*)();
using DevicePreparationFactory = std::unique_ptr<DeviceProcessor> (*) (
    const DeviceDescriptor &, const DevicePrepareSpecification &,
    const DeviceInstanceState &, std::string &);

struct DeviceTypeId {
    std::string value;
    auto operator<=>(const DeviceTypeId &) const = default;
};
struct DeviceInstanceId {
    std::uint64_t value{};
    auto operator<=>(const DeviceInstanceId &) const = default;
};
struct DeviceParameterId {
    std::string value;
    auto operator<=>(const DeviceParameterId &) const = default;
};
enum class DeviceParameterKind : std::uint8_t {
    continuous,
    integer,
    boolean,
    enumeration
};
enum class DeviceParameterMapping : std::uint8_t { linear, logarithmic };
struct DeviceParameterDescriptor {
    DeviceParameterId id;
    std::string name, short_label, description, unit, group, page;
    // Stable identities used for persistence/focus. Display labels may change
    // without changing the page addressed by a controller or frontend.
    std::string group_id, page_id;
    DeviceParameterKind kind{DeviceParameterKind::continuous};
    DeviceParameterMapping mapping{DeviceParameterMapping::linear};
    float minimum{}, maximum{1.0F}, default_value{};
    float step{0.01F};
    std::vector<std::string> enumeration_labels;
    bool automatable{true}, modulatable{}, lockable{}, per_note_modulation{};
    bool read_only{}, available{true};
    std::uint16_t preferred_page{}, preferred_order{};
};
struct DeviceParameterPage {
    std::string id, label, context_id;
    std::vector<DeviceParameterId> parameters;
};
struct DevicePerformanceSlotDescriptor {
    std::string id, label, parameter_context, parameter_prefix;
    std::uint16_t index{};
};
struct DeviceAssetId {
    std::uint64_t value{};
    auto operator<=>(const DeviceAssetId &) const = default;
};
struct DeviceRoutingId {
    std::uint64_t value{};
    auto operator<=>(const DeviceRoutingId &) const = default;
};
struct DeviceVersion {
    std::uint16_t major{}, minor{}, patch{};
    auto operator<=>(const DeviceVersion &) const = default;
};
struct DeviceStateFormatVersion {
    std::uint32_t value{1};
    auto operator<=>(const DeviceStateFormatVersion &) const = default;
};
struct DeviceInstanceState;
using DeviceStateMigration = bool (*)(DeviceInstanceState &,
                                      DeviceStateFormatVersion,
                                      std::string &);

enum class DeviceCategory : std::uint8_t {
    instrument,
    audio_effect,
    audio_source,
    note_endpoint,
    note_processor_reserved
};
enum class DeviceBackend : std::uint8_t { native, clap_reserved, vst3_reserved };
enum class DeviceFactoryBoundary : std::uint8_t {
    descriptor_only,
    legacy_adapter,
    source_factory_reserved
};
enum class DeviceCapability : std::uint32_t {
    none = 0,
    audio_input = 1U << 0U,
    audio_output = 1U << 1U,
    note_input = 1U << 2U,
    note_output = 1U << 3U,
    parameters = 1U << 4U,
    assets = 1U << 5U,
    state = 1U << 6U,
    latency = 1U << 7U,
    tail = 1U << 8U
};
constexpr DeviceCapability operator|(DeviceCapability a,
                                     DeviceCapability b) noexcept {
    return static_cast<DeviceCapability>(static_cast<std::uint32_t>(a) |
                                         static_cast<std::uint32_t>(b));
}
constexpr bool has_capability(DeviceCapability value,
                              DeviceCapability flag) noexcept {
    return (static_cast<std::uint32_t>(value) &
            static_cast<std::uint32_t>(flag)) != 0;
}

struct DevicePortCapabilities {
    std::uint8_t minimum_audio_inputs{}, maximum_audio_inputs{};
    std::uint8_t minimum_audio_outputs{}, maximum_audio_outputs{};
    bool note_input{}, note_output{};
};

struct DeviceDescriptor {
    DeviceTypeId type;
    std::string display_name, vendor, description;
    DeviceCategory category{DeviceCategory::instrument};
    DeviceBackend backend{DeviceBackend::native};
    DeviceFactoryBoundary factory{DeviceFactoryBoundary::descriptor_only};
    DeviceVersion implementation_version{1, 0, 0};
    DeviceStateFormatVersion state_format{1};
    DeviceCapability capabilities{DeviceCapability::none};
    DevicePortCapabilities ports;
    std::vector<DeviceParameterDescriptor> parameters;
    std::vector<std::string> asset_requirements;
    // Optional semantic performance slots. They describe device-owned trigger
    // positions and editing contexts without encoding a physical controller.
    std::vector<DevicePerformanceSlotDescriptor> performance_slots;
    std::uint32_t declared_latency_frames{};
    bool variable_latency{}, finite_tail{}, state_supported{};
    DeviceFactory source_factory{};
    DevicePreparationFactory preparation_factory{};
    std::string external_binary, external_descriptor_id;
    bool external_trusted{};
    DeviceStateMigration state_migration{};
};

[[nodiscard]] bool validate_device_parameter_descriptor(
    const DeviceParameterDescriptor &, std::string &error);
[[nodiscard]] float normalize_device_parameter(
    const DeviceParameterDescriptor &, float value) noexcept;
[[nodiscard]] float denormalize_device_parameter(
    const DeviceParameterDescriptor &, float normalized) noexcept;
[[nodiscard]] float quantize_device_parameter(
    const DeviceParameterDescriptor &, float value) noexcept;
[[nodiscard]] std::string format_device_parameter(
    const DeviceParameterDescriptor &, float value);
[[nodiscard]] std::vector<DeviceParameterPage>
resolve_device_parameter_pages(const DeviceDescriptor &);

struct DeviceRegistrySnapshot {
    std::uint64_t revision{};
    std::vector<DeviceDescriptor> devices;
};

class DeviceRegistry {
  public:
    static constexpr std::size_t maximum_devices = 128;
    static constexpr std::size_t maximum_aliases = 256;
    static constexpr std::size_t maximum_parameters_per_device = 512;
    static constexpr std::size_t maximum_asset_requirements = 32;
    static constexpr std::size_t maximum_performance_slots = 32;

    bool register_device(DeviceDescriptor, std::vector<DeviceTypeId> aliases,
                         std::string &error);
    [[nodiscard]] const DeviceDescriptor *find(const DeviceTypeId &) const;
    [[nodiscard]] const DeviceDescriptor *resolve(std::string_view) const;
    [[nodiscard]] DeviceRegistrySnapshot snapshot() const;
    [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }

  private:
    std::map<std::string, DeviceDescriptor, std::less<>> devices_;
    std::map<std::string, std::string, std::less<>> aliases_;
    std::uint64_t revision_{};
};

[[nodiscard]] bool register_builtin_devices(DeviceRegistry &,
                                            std::string &error);
[[nodiscard]] bool register_source_linked_devices(DeviceRegistry &,
                                                  std::string &error);

} // namespace neurogenic
