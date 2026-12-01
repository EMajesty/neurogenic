#pragma once

#include "scenario_harness.hpp"
#include "neurogenic/application/controller_protocol.hpp"
#include "neurogenic/midi/routing.hpp"
#include "neurogenic/midi/mapping.hpp"
#include "neurogenic/midi/application_input.hpp"
#include <deque>

namespace neurogenic::testing {

enum class VirtualPeripheralKind : std::uint8_t {
    reference_controller_v2, midi_input, midi_output, future_frontend, future_hil
};

class VirtualPeripheral {
  public:
    virtual ~VirtualPeripheral() = default;
    [[nodiscard]] virtual VirtualPeripheralKind kind() const noexcept = 0;
    virtual bool connect(std::string &error) = 0;
    virtual void disconnect() noexcept = 0;
    [[nodiscard]] virtual bool connected() const noexcept = 0;
    virtual void advance(std::uint64_t interaction_milliseconds) = 0;
};

struct ControllerFaultPlan {
    std::vector<std::size_t> fragments;
    bool corrupt_crc{}, duplicate{}, drop{};
    std::size_t maximum_delivered_bytes{controller_maximum_frame * 4};
};
struct ControllerTraceLimits {
    std::size_t feedback_packets{512};
    std::size_t delivered_bytes{64 * 1024};
};
struct ControllerLedObservation {
    std::uint16_t wire_identity{};
    std::uint32_t rgb{};
    std::uint8_t brightness{};
    ControllerLedMode mode{ControllerLedMode::off};
    std::uint16_t animation_period_ms{};
};

class VirtualReferenceController final : public VirtualPeripheral {
  public:
    explicit VirtualReferenceController(
        ApplicationFixture &,
        ReferenceV2Personality = ReferenceV2Personality::baseline_1_3,
        std::size_t queue_capacity = 256,
        ControllerTraceLimits = {});
    [[nodiscard]] VirtualPeripheralKind kind() const noexcept override {
        return VirtualPeripheralKind::reference_controller_v2;
    }
    bool connect(std::string &error) override;
    void disconnect() noexcept override;
    [[nodiscard]] bool connected() const noexcept override;
    void advance(std::uint64_t interaction_milliseconds) override;
    bool reconnect(std::string &error);
    bool press(std::string_view, std::string &error);
    bool release(std::string_view, std::string &error);
    bool tap(std::string_view, std::string &error);
    bool hold(std::string_view, std::chrono::milliseconds, std::string &error);
    bool chord(std::span<const std::string_view>, std::string &error);
    bool rotate(std::string_view, std::int16_t, std::string &error);
    bool push_encoder(std::size_t one_based, std::string &error);
    bool synchronize(std::string &error);
    bool reset(std::string &error);
    bool deliver(ControllerPacket, const ControllerFaultPlan &,
                 std::string &error);
    void publish_feedback(bool drain_transport = true);
    [[nodiscard]] std::vector<ControllerPacket> drain_feedback();
    [[nodiscard]] ControllerProtocolState protocol_state() const;
    [[nodiscard]] ControllerSessionState session_state() const;
    [[nodiscard]] std::optional<ControllerPacket>
    last_led(std::uint16_t wire_identity) const;
    [[nodiscard]] std::optional<ControllerLedObservation>
    observe_led(std::uint16_t wire_identity) const;
    [[nodiscard]] std::uint64_t invalid_frames() const noexcept {
        return decoder_.invalid_frames();
    }
    [[nodiscard]] const std::vector<std::uint8_t> &delivered_bytes() const {
        return delivered_bytes_;
    }
    [[nodiscard]] std::uint64_t dropped_feedback_trace() const noexcept {
        return dropped_feedback_trace_;
    }
    [[nodiscard]] std::uint64_t dropped_byte_trace() const noexcept {
        return dropped_byte_trace_;
    }

  private:
    ApplicationFixture *fixture_{};
    ControllerHost host_;
    ReferenceV2FirmwareSimulator firmware_;
    ControllerFrameDecoder decoder_{controller_maximum_frame * 8};
    std::vector<ControllerPacket> observed_feedback_;
    std::vector<std::uint8_t> delivered_bytes_;
    std::uint64_t last_advance_milliseconds_{};
    ControllerTraceLimits trace_limits_;
    std::uint64_t dropped_feedback_trace_{}, dropped_byte_trace_{};
    void retain_feedback(std::vector<ControllerPacket>);
    void retain_bytes(std::span<const std::uint8_t>);
};

class VirtualMidiEndpoint final : public VirtualPeripheral {
  public:
    VirtualMidiEndpoint(ApplicationFixture &, MidiPortId, std::string identity);
    [[nodiscard]] VirtualPeripheralKind kind() const noexcept override {
        return VirtualPeripheralKind::midi_input;
    }
    bool connect(std::string &error) override;
    void disconnect() noexcept override;
    [[nodiscard]] bool connected() const noexcept override { return connected_; }
    void advance(std::uint64_t) override {}
    bool bytes(std::span<const std::uint8_t>, std::uint64_t timestamp_ns,
               std::string &error);
    bool note_on(std::uint8_t channel, std::uint8_t note,
                 std::uint8_t velocity, std::uint64_t timestamp_ns,
                 std::string &error);
    bool note_off(std::uint8_t channel, std::uint8_t note,
                  std::uint8_t velocity, std::uint64_t timestamp_ns,
                  std::string &error);
    bool control_change(std::uint8_t channel, std::uint8_t number,
                        std::uint8_t value, std::uint64_t timestamp_ns,
                        std::string &error);
    bool pitch_bend(std::uint8_t channel, std::uint16_t value,
                    std::uint64_t timestamp_ns, std::string &error);
    bool realtime(std::uint8_t status, std::uint64_t timestamp_ns,
                  std::string &error);
    [[nodiscard]] std::vector<MidiPacket> drain_output();
    [[nodiscard]] MidiPortId port() const noexcept { return port_; }
    [[nodiscard]] std::string_view identity() const noexcept { return identity_; }

  private:
    ApplicationFixture *fixture_{};
    MidiPortId port_{};
    std::string identity_;
    bool connected_{};
    MidiMapper mapper_;
    MidiApplicationInput integration_;
};

} // namespace neurogenic::testing
