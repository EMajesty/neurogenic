#pragma once

#include "neurogenic/device/registry.hpp"
#include "neurogenic/instrument/instrument.hpp"
#include "neurogenic/timeline/model.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace neurogenic {
class Mixer;
class PreparedDeviceAssets;

enum class DeviceEventType : std::uint8_t {
    note_off,
    note_on,
    performance_slot_off,
    performance_slot_on,
    parameter,
    modulation,
    transport
};

struct DeviceEvent {
    DeviceEventType type{DeviceEventType::transport};
    std::uint32_t frame_offset{};
    std::uint32_t runtime_parameter{};
    DeviceInstanceId target;
    NoteIdentity note{};
    float value{};
    std::uint8_t pitch{};
    std::uint64_t graph_generation{};
};

struct DeviceTransportView {
    std::uint64_t absolute_frame{};
    std::uint64_t musical_tick{};
    double tempo{120.0};
    bool playing{};
};

struct DeviceProcessContext {
    std::span<const float> input_left, input_right;
    std::span<float> output_left, output_right;
    std::span<const DeviceEvent> events;
    DeviceTransportView transport;
    DeviceInstanceId instance;
    std::uint32_t sample_rate{};
};

struct DevicePrepareSpecification {
    std::uint32_t sample_rate{48000};
    std::uint32_t maximum_block_size{2048};
    std::uint8_t audio_inputs{}, audio_outputs{2};
    std::uint16_t maximum_events{256};
    // Optional control-thread prepared immutable assets. The processor retains
    // owners it needs during prepare; the callback never performs discovery.
    const PreparedDeviceAssets *prepared_assets{};
};

struct DeviceInstanceState {
    static constexpr std::size_t maximum_parameters = 512;
    static constexpr std::size_t maximum_assets = 32;
    static constexpr std::size_t maximum_opaque_bytes = 64 * 1024;
    DeviceTypeId type;
    DeviceInstanceId instance;
    DeviceVersion implementation_version;
    DeviceStateFormatVersion state_format;
    struct ParameterValue {
        DeviceParameterId id;
        float value{};
        auto operator<=>(const ParameterValue &) const = default;
    };
    // Identity-owned values are authoritative. `parameters` is retained only
    // for deterministic NDS1 migration.
    std::vector<ParameterValue> parameter_values;
    std::vector<float> parameters;
    std::vector<DeviceAssetId> assets;
    std::vector<std::uint8_t> opaque;
    std::uint8_t audio_inputs{}, audio_outputs{2};
    bool bypass{};
};

enum class DeviceRoutingScope : std::uint8_t {
    track,
    group,
    auxiliary,
    master
};

class DeviceProcessor {
  public:
    virtual ~DeviceProcessor() = default;
    virtual bool prepare(const DevicePrepareSpecification &,
                         const DeviceInstanceState &, std::string &) = 0;
    virtual void activate() noexcept = 0;
    virtual void process(DeviceProcessContext &) noexcept = 0;
    virtual void reset() noexcept = 0;
    virtual void stop_processing() noexcept {}
    virtual void deactivate() noexcept = 0;
    virtual bool capture_state(DeviceInstanceState &, std::string &) const = 0;
};

struct DeviceInstanceConfiguration {
    DeviceInstanceState state;
    bool missing_allowed{true};
    DeviceCategory category{DeviceCategory::instrument};
    TrackId track{};
    DeviceRoutingScope routing_scope{DeviceRoutingScope::track};
    DeviceRoutingId routing{};
};

struct DeviceGraphConfiguration {
    static constexpr std::size_t maximum_instances = 32;
    std::vector<DeviceInstanceConfiguration> instances;
};

class PreparedDeviceGraph {
  public:
    static constexpr std::size_t maximum_events_per_block = 256;
    PreparedDeviceGraph();
    ~PreparedDeviceGraph();
    PreparedDeviceGraph(const PreparedDeviceGraph &) = delete;
    PreparedDeviceGraph &operator=(const PreparedDeviceGraph &) = delete;

    bool prepare(const DeviceGraphConfiguration &, const DeviceRegistry &,
                 const DevicePrepareSpecification &, std::string &);
    // Control-thread preparation. Resolves all persistent identities and
    // unbounded state comparisons into bounded source entry indices.
    void prepare_processor_transfers_from(const PreparedDeviceGraph &) noexcept;
    // Callback-bound activation helper. Compatible processors are moved from
    // the active graph by swapping ownership with already-prepared processors;
    // no allocation, destruction, copying, or shared mutable ownership occurs.
    [[nodiscard]] std::size_t
    transfer_compatible_processors_from(PreparedDeviceGraph &) noexcept;
    void activate() noexcept;
    void process(std::span<float>, std::span<float>,
                 std::span<const DeviceEvent>, const DeviceTransportView &,
                 Mixer *mixer = nullptr)
        noexcept;
    void process_effects(DeviceRoutingScope, DeviceRoutingId,
                         std::span<float>, std::span<float>,
                         std::span<const DeviceEvent>,
                         const DeviceTransportView &) noexcept;
    void reset() noexcept;
    void deactivate() noexcept;
    [[nodiscard]] std::size_t instance_count() const noexcept;
    [[nodiscard]] bool capture_states(std::vector<DeviceInstanceState> &,
                                      std::string &) const;
    [[nodiscard]] std::uint64_t generation() const noexcept;
    [[nodiscard]] bool owns_instrument(DeviceInstanceId) const noexcept;
    [[nodiscard]] bool resolve_parameter(DeviceInstanceId, std::string_view,
                                         std::uint32_t &) const noexcept;

  private:
    struct Runtime;
    std::unique_ptr<Runtime> runtime_;
};

[[nodiscard]] bool validate_device_state(const DeviceInstanceState &,
                                         std::string &);
[[nodiscard]] std::vector<std::uint8_t>
serialize_device_state(const DeviceInstanceState &);
[[nodiscard]] bool deserialize_device_state(std::span<const std::uint8_t>,
                                            DeviceInstanceState &,
                                            std::string &);

void register_proof_device_factories(DeviceRegistry &, std::string &);

// Source-level factories for the production native effects.  These functions
// intentionally expose only the common DeviceProcessor boundary; the legacy
// EffectProcessorType decoder remains in the project compatibility layer.
[[nodiscard]] std::unique_ptr<DeviceProcessor> native_gain_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor> native_delay_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor> native_low_pass_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor> native_saturation_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor>
native_subtractive_synth_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor>
native_granular_synth_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor>
native_granular_effect_device_factory();
[[nodiscard]] std::unique_ptr<DeviceProcessor>
native_drone_synth_device_factory();
[[nodiscard]] std::size_t native_drone_processor_bytes() noexcept;
[[nodiscard]] std::unique_ptr<DeviceProcessor>
native_drum_synth_device_factory();
[[nodiscard]] std::size_t native_drum_processor_bytes() noexcept;
[[nodiscard]] std::unique_ptr<DeviceProcessor>
native_sampler_adapter_factory();

inline constexpr std::string_view proof_instrument_type =
    "org.neurogenic.proof.instrument.v1";
inline constexpr std::string_view proof_effect_type =
    "org.neurogenic.proof.effect.v1";
inline constexpr std::string_view proof_rich_instrument_type =
    "org.neurogenic.proof.rich-instrument.v1";

} // namespace neurogenic
