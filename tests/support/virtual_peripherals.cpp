#include "virtual_peripherals.hpp"
#include <algorithm>
#include <array>
#include <iterator>
#include <stdexcept>

namespace neurogenic::testing {
namespace {
bool valid_channel(std::uint8_t value) noexcept { return value < 16; }
bool valid_data(std::uint8_t value) noexcept { return value < 128; }
}

VirtualReferenceController::VirtualReferenceController(
    ApplicationFixture &fixture, ReferenceV2Personality personality,
    std::size_t queue_capacity, ControllerTraceLimits trace_limits)
    : fixture_(&fixture), host_(fixture.application(), queue_capacity,
          NG_CONTROLLER_V2_DEVICE_ID), firmware_(host_, personality),
      trace_limits_(trace_limits) {
    if (!trace_limits_.feedback_packets || !trace_limits_.delivered_bytes ||
        trace_limits_.feedback_packets > 16'384 ||
        trace_limits_.delivered_bytes > 4 * 1024 * 1024)
        throw std::invalid_argument("controller trace limits are outside bounded range");
}

void VirtualReferenceController::retain_feedback(
    std::vector<ControllerPacket> feedback) {
    if (feedback.size() >= trace_limits_.feedback_packets) {
        dropped_feedback_trace_ += observed_feedback_.size() + feedback.size() -
                                   trace_limits_.feedback_packets;
        observed_feedback_.assign(
            std::make_move_iterator(feedback.end() -
                static_cast<std::ptrdiff_t>(trace_limits_.feedback_packets)),
            std::make_move_iterator(feedback.end()));
        return;
    }
    const auto overflow = observed_feedback_.size() + feedback.size() >
        trace_limits_.feedback_packets
        ? observed_feedback_.size() + feedback.size() - trace_limits_.feedback_packets
        : 0;
    if (overflow) {
        dropped_feedback_trace_ += overflow;
        observed_feedback_.erase(observed_feedback_.begin(),
            observed_feedback_.begin() + static_cast<std::ptrdiff_t>(overflow));
    }
    observed_feedback_.insert(observed_feedback_.end(),
        std::make_move_iterator(feedback.begin()),
        std::make_move_iterator(feedback.end()));
}

void VirtualReferenceController::retain_bytes(std::span<const std::uint8_t> bytes) {
    if (bytes.size() >= trace_limits_.delivered_bytes) {
        dropped_byte_trace_ += delivered_bytes_.size() + bytes.size() -
                               trace_limits_.delivered_bytes;
        delivered_bytes_.assign(bytes.end() -
            static_cast<std::ptrdiff_t>(trace_limits_.delivered_bytes), bytes.end());
        return;
    }
    const auto overflow = delivered_bytes_.size() + bytes.size() >
        trace_limits_.delivered_bytes
        ? delivered_bytes_.size() + bytes.size() - trace_limits_.delivered_bytes
        : 0;
    if (overflow) {
        dropped_byte_trace_ += overflow;
        delivered_bytes_.erase(delivered_bytes_.begin(),
            delivered_bytes_.begin() + static_cast<std::ptrdiff_t>(overflow));
    }
    delivered_bytes_.insert(delivered_bytes_.end(), bytes.begin(), bytes.end());
}

bool VirtualReferenceController::connect(std::string &error) {
    if (!firmware_.negotiate()) {
        error = host_.snapshot().error.empty() ? "controller negotiation failed" :
                                                 host_.snapshot().error;
        return false;
    }
    error.clear(); return true;
}
void VirtualReferenceController::disconnect() noexcept {
    host_.disconnected("virtual transport disconnected");
}
bool VirtualReferenceController::connected() const noexcept {
    return host_.snapshot().connection == ControllerConnection::connected;
}
void VirtualReferenceController::advance(std::uint64_t milliseconds) {
    // A repeated publication cycle at the same virtual instant must not create
    // another heartbeat. Production tick() expects monotonically advancing
    // wall time; keep feedback pumping separate from time advancement.
    if (milliseconds > last_advance_milliseconds_) {
        host_.tick(milliseconds);
        last_advance_milliseconds_ = milliseconds;
    }
    host_.publish(fixture_->application().snapshot());
    auto feedback = firmware_.drain_host_output();
    retain_feedback(std::move(feedback));
}
bool VirtualReferenceController::reconnect(std::string &error) {
    disconnect(); return connect(error);
}
bool VirtualReferenceController::press(std::string_view id, std::string &error) {
    if (!connected()) { error = "controller is disconnected"; return false; }
    if (!firmware_.button(id, true)) { error = "controller press rejected: " + std::string(id); return false; }
    error.clear(); return true;
}
bool VirtualReferenceController::release(std::string_view id, std::string &error) {
    if (!connected()) { error = "controller is disconnected"; return false; }
    if (!firmware_.button(id, false)) { error = "controller release rejected: " + std::string(id); return false; }
    error.clear(); return true;
}
bool VirtualReferenceController::tap(std::string_view id, std::string &error) {
    return press(id, error) && release(id, error);
}
bool VirtualReferenceController::hold(std::string_view id,
    std::chrono::milliseconds duration, std::string &error) {
    if (duration.count() < 0) { error = "controller hold duration cannot be negative"; return false; }
    if (!press(id, error)) return false;
    (void)fixture_->advance_duration(duration);
    advance(fixture_->interaction_milliseconds());
    return release(id, error);
}
bool VirtualReferenceController::chord(std::span<const std::string_view> controls,
                                       std::string &error) {
    if (controls.empty() || controls.size() > 16) { error = "controller chord size must be 1..16"; return false; }
    std::size_t pressed{};
    for (; pressed < controls.size(); ++pressed)
        if (!press(controls[pressed], error)) break;
    bool accepted = pressed == controls.size();
    while (pressed)
        if (!release(controls[--pressed], error)) accepted = false;
    return accepted;
}
bool VirtualReferenceController::rotate(std::string_view id, std::int16_t delta,
                                        std::string &error) {
    if (!connected()) { error = "controller is disconnected"; return false; }
    if (!delta || !firmware_.encoder(id, delta)) {
        error = "controller encoder input rejected: " + std::string(id); return false;
    }
    error.clear(); return true;
}
bool VirtualReferenceController::push_encoder(std::size_t one_based,
                                               std::string &error) {
    if (!one_based || one_based > 8) { error = "context encoder index must be 1..8"; return false; }
    return tap("parameter." + std::to_string(one_based) + ".push", error);
}
bool VirtualReferenceController::synchronize(std::string &error) {
    if (!connected() || !firmware_.synchronize_input_state()) {
        error = "controller input-state synchronization failed"; return false;
    }
    error.clear(); return true;
}
bool VirtualReferenceController::reset(std::string &error) {
    firmware_.reboot(); return connect(error);
}
bool VirtualReferenceController::deliver(ControllerPacket packet,
    const ControllerFaultPlan &fault, std::string &error) {
    if (!fault.maximum_delivered_bytes ||
        fault.maximum_delivered_bytes > 4 * 1024 * 1024 ||
        std::any_of(fault.fragments.begin(), fault.fragments.end(),
                    [](std::size_t size) { return size == 0; })) {
        error = "fault configuration has an invalid fragment or byte budget";
        return false;
    }
    auto frame = encode_controller_packet(packet);
    if (fault.corrupt_crc && !frame.empty()) frame.back() ^= 0x80;
    if (fault.drop) { error.clear(); return true; }
    const auto copies = fault.duplicate ? 2U : 1U;
    if (frame.size() * copies > fault.maximum_delivered_bytes) {
        error = "fault delivery exceeds bounded byte budget"; return false;
    }
    std::vector<std::uint8_t> stream;
    stream.reserve(frame.size() * copies);
    for (unsigned copy = 0; copy < copies; ++copy)
        stream.insert(stream.end(), frame.begin(), frame.end());
    std::size_t offset{}, fragment{};
    bool accepted = true;
    std::string first_error;
    while (offset < stream.size()) {
        const auto requested = fault.fragments.empty() ? stream.size() :
            fault.fragments[fragment++ % fault.fragments.size()];
        const auto count = std::min(requested, stream.size() - offset);
        decoder_.push(std::span(stream).subspan(offset, count));
        retain_bytes(std::span(stream).subspan(offset, count));
        offset += count;
        while (auto decoded = decoder_.pop()) {
            std::string receive_error;
            if (!host_.receive(*decoded, receive_error)) {
                accepted = false;
                if (first_error.empty()) first_error = std::move(receive_error);
            }
        }
    }
    error = std::move(first_error); return accepted;
}
void VirtualReferenceController::publish_feedback(bool drain_transport) {
    if (drain_transport) {
        advance(fixture_->interaction_milliseconds());
        return;
    }
    host_.publish(fixture_->application().snapshot());
}
std::vector<ControllerPacket> VirtualReferenceController::drain_feedback() {
    auto feedback = firmware_.drain_host_output();
    retain_feedback(std::move(feedback));
    auto result = std::move(observed_feedback_); observed_feedback_.clear(); return result;
}
ControllerProtocolState VirtualReferenceController::protocol_state() const { return host_.snapshot(); }
ControllerSessionState VirtualReferenceController::session_state() const { return host_.session_snapshot(); }
std::optional<ControllerPacket> VirtualReferenceController::last_led(std::uint16_t wire) const {
    for (auto found = observed_feedback_.rbegin(); found != observed_feedback_.rend(); ++found)
        if (found->type == ControllerMessageType::led_render && found->payload.size() >= 2 &&
            (std::uint16_t(found->payload[0]) | std::uint16_t(found->payload[1]) << 8) == wire)
            return *found;
    return {};
}
std::optional<ControllerLedObservation>
VirtualReferenceController::observe_led(std::uint16_t wire) const {
    const auto packet = last_led(wire);
    if (!packet || packet->payload.size() != 10) return {};
    const auto &p = packet->payload;
    return ControllerLedObservation{wire,
        std::uint32_t(p[2]) | std::uint32_t(p[3]) << 8 |
            std::uint32_t(p[4]) << 16 | std::uint32_t(p[5]) << 24,
        p[6], static_cast<ControllerLedMode>(p[7]),
        static_cast<std::uint16_t>(p[8] | std::uint16_t(p[9]) << 8)};
}

VirtualMidiEndpoint::VirtualMidiEndpoint(ApplicationFixture &fixture,
    MidiPortId port, std::string identity)
    : fixture_(&fixture), port_(port), identity_(std::move(identity)),
      integration_(mapper_, fixture.application()) {}
bool VirtualMidiEndpoint::connect(std::string &error) {
    if (!port_ || port_ > maximum_midi_ports || identity_.empty()) {
        error = "virtual MIDI endpoint identity or port is invalid"; return false;
    }
    connected_ = true; error.clear(); return true;
}
void VirtualMidiEndpoint::disconnect() noexcept {
    if (connected_) integration_.disconnect(port_);
    connected_ = false;
}
bool VirtualMidiEndpoint::bytes(std::span<const std::uint8_t> bytes,
    std::uint64_t timestamp, std::string &error) {
    if (!connected_) { error = "virtual MIDI endpoint is disconnected"; return false; }
    if (bytes.empty() || bytes.size() > 3) { error = "MIDI packet must contain 1..3 bytes"; return false; }
    const MidiMessage message{bytes[0], bytes.size() > 1 ? bytes[1] : std::uint8_t{},
        bytes.size() > 2 ? bytes[2] : std::uint8_t{}, timestamp, port_,
        static_cast<std::uint8_t>(bytes.size())};
    if (!mapper_.receive(message)) { error = "MIDI mapper input queue is full"; return false; }
    if (!mapper_.dispatch_one()) { error = "MIDI mapper dispatch failed"; return false; }
    error.clear(); return true;
}
bool VirtualMidiEndpoint::note_on(std::uint8_t channel, std::uint8_t note,
    std::uint8_t velocity, std::uint64_t timestamp, std::string &error) {
    if (!valid_channel(channel) || !valid_data(note) || !valid_data(velocity)) {
        error = "invalid MIDI note-on"; return false;
    }
    const std::array<std::uint8_t, 3> message{std::uint8_t(0x90 | channel), note, velocity};
    return bytes(message, timestamp, error);
}
bool VirtualMidiEndpoint::note_off(std::uint8_t channel, std::uint8_t note,
    std::uint8_t velocity, std::uint64_t timestamp, std::string &error) {
    if (!valid_channel(channel) || !valid_data(note) || !valid_data(velocity)) {
        error = "invalid MIDI note-off"; return false;
    }
    const std::array<std::uint8_t, 3> message{std::uint8_t(0x80 | channel), note, velocity};
    return bytes(message, timestamp, error);
}
bool VirtualMidiEndpoint::control_change(std::uint8_t channel, std::uint8_t number,
    std::uint8_t value, std::uint64_t timestamp, std::string &error) {
    if (!valid_channel(channel) || !valid_data(number) || !valid_data(value)) {
        error = "invalid MIDI control change"; return false;
    }
    const std::array<std::uint8_t, 3> message{std::uint8_t(0xb0 | channel), number, value};
    return bytes(message, timestamp, error);
}
bool VirtualMidiEndpoint::pitch_bend(std::uint8_t channel, std::uint16_t value,
    std::uint64_t timestamp, std::string &error) {
    if (!valid_channel(channel) || value > 16'383) { error = "invalid MIDI pitch bend"; return false; }
    const std::array<std::uint8_t, 3> message{std::uint8_t(0xe0 | channel),
        std::uint8_t(value & 127), std::uint8_t(value >> 7)};
    return bytes(message, timestamp, error);
}
bool VirtualMidiEndpoint::realtime(std::uint8_t status, std::uint64_t timestamp,
    std::string &error) {
    if (status != 0xf8 && status != 0xfa && status != 0xfb && status != 0xfc) {
        error = "unsupported MIDI real-time byte"; return false;
    }
    const std::array<std::uint8_t, 1> message{status}; return bytes(message, timestamp, error);
}
std::vector<MidiPacket> VirtualMidiEndpoint::drain_output() {
    std::vector<MidiPacket> result;
    fixture_->application().midi_output().dispatch([&](const MidiPacket &packet) {
        result.push_back(packet); return true;
    });
    return result;
}

} // namespace neurogenic::testing
