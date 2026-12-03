#pragma once

#include "neurogenic/device/lifecycle.hpp"
#include <functional>
#include <optional>

namespace neurogenic {

struct GenericDeviceInstanceSnapshot {
    DeviceTypeId type;
    DeviceInstanceId instance;
    DeviceCategory category{DeviceCategory::instrument};
    TrackId track{};
    DeviceRoutingScope routing_scope{DeviceRoutingScope::track};
    DeviceRoutingId routing{};
    bool bypass{}, missing{};
    std::vector<DeviceInstanceState::ParameterValue> parameters;
    std::vector<DeviceAssetId> assets;
};

struct GenericDeviceInteractionSnapshot {
    struct ActivePerformanceSlot {
        DeviceInstanceId instance;
        std::uint16_t slot{};
    };
    std::uint64_t revision{}, inventory_revision{};
    std::vector<DeviceDescriptor> devices;
    std::vector<GenericDeviceInstanceSnapshot> instances;
    DeviceInstanceId selected_instance;
    std::size_t selected_page{};
    std::string selected_context;
    std::vector<DeviceParameterPage> pages;
    std::vector<ActivePerformanceSlot> active_performance_slots;
    std::string status{"empty"}, error;
};

class DeviceParameterService {
  public:
    using EventSink = std::function<bool(const DeviceEvent &)>;
    explicit DeviceParameterService(DeviceRegistry &, EventSink);

    bool adopt_configuration(const DeviceGraphConfiguration &,
                             std::string &error);
    bool select_instance(DeviceInstanceId, std::string &error);
    bool select_page(std::size_t, std::string &error);
    bool select_context(std::string_view, std::string &error);
    bool set(DeviceInstanceId, const DeviceParameterId &, float,
             std::uint32_t frame_offset, std::string &error);
    bool set_normalized(DeviceInstanceId, const DeviceParameterId &, float,
                        std::uint32_t frame_offset, std::string &error);
    bool adjust(DeviceInstanceId, const DeviceParameterId &, float steps,
                bool fine, std::string &error);
    bool reset(DeviceInstanceId, const DeviceParameterId &, std::string &error);
    bool set_bypass(DeviceInstanceId, bool, std::string &error);
    bool automation(DeviceInstanceId, const DeviceParameterId &, float,
                    std::uint32_t frame_offset, std::string &error);
    bool modulation(DeviceInstanceId, const DeviceParameterId &, float,
                    std::uint32_t frame_offset, std::string &error);
    [[nodiscard]] GenericDeviceInteractionSnapshot snapshot() const;
    [[nodiscard]] const DeviceGraphConfiguration &configuration() const noexcept {
        return configuration_;
    }

  private:
    struct Resolved {
        DeviceInstanceConfiguration *instance{};
        const DeviceDescriptor *device{};
        const DeviceParameterDescriptor *parameter{};
        std::uint32_t runtime_index{};
        DeviceInstanceState::ParameterValue *value{};
    };
    bool resolve(DeviceInstanceId, const DeviceParameterId &, Resolved &,
                 std::string &error);
    bool deliver(Resolved &, float, DeviceEventType, std::uint32_t,
                 std::string &);
    void changed(std::string status = "ready");
    DeviceRegistry &registry_;
    EventSink sink_;
    DeviceGraphConfiguration configuration_;
    DeviceInstanceId selected_{};
    std::size_t page_{};
    std::uint64_t revision_{};
    std::string status_{"empty"}, error_;
};

} // namespace neurogenic
