#include "support/virtual_peripherals.hpp"
#include <iostream>
#include <stdexcept>

using namespace neurogenic;
using namespace neurogenic::testing;
namespace {
void require(bool value, const std::string &message) {
    if (!value) throw std::runtime_error(message);
}
void append32(std::vector<std::uint8_t> &bytes, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) bytes.push_back(value >> shift);
}
void append16(std::vector<std::uint8_t> &bytes, std::uint16_t value) {
    bytes.push_back(value & 255); bytes.push_back(value >> 8);
}
}

int main() try {
    std::string error;
    ApplicationFixture fixture({.callback_partitions = {17, 64, 5}, .seed = 2002});
    require(fixture.command("project.new.v1", {{"name", std::string("Peripherals")}}).accepted,
            "new project rejected");

    VirtualReferenceController baseline(fixture);
    require(baseline.connect(error), error);
    require(baseline.protocol_state().protocol_minor == 3 &&
            baseline.protocol_state().inventory_valid &&
            baseline.protocol_state().input_state_valid,
            "baseline protocol did not negotiate 1.3 inventory and state");
    require(baseline.tap("page.2", error), error);
    (void)fixture.process_control_cycle();
    require(baseline.session_state().destination == "sequencer",
            "protocol page input missed production ControllerSession");
    baseline.publish_feedback();
    require(!baseline.drain_feedback().empty(), "baseline feedback was empty");
    const std::array<std::string_view, 2> selection{"edit.shift", "pad.1"};
    require(baseline.chord(selection, error) &&
            !baseline.session_state().modifiers.shift,
            "ordered controller chord left a held modifier");
    require(!baseline.hold("edit.shift", std::chrono::milliseconds(-1), error),
            "negative controller hold accepted");

    VirtualReferenceController optional(
        fixture, ReferenceV2Personality::push_and_rgb);
    require(optional.connect(error), error);
    require(optional.protocol_state().protocol_minor == 4 &&
            optional.protocol_state().optional_push_inventory_valid &&
            optional.protocol_state().optional_rgb_inventory_valid,
            "independent 1.4 capabilities did not negotiate");
    require(optional.push_encoder(1, error), error);
    optional.publish_feedback();
    const auto led = optional.observe_led(NG_V2_PARAMETER_1);
    require(led.has_value() && led->brightness >= NG_CONTROLLER_V2_ASSIGNED_MINIMUM_BRIGHTNESS &&
            led->mode != ControllerLedMode::off,
            "optional RGB personality received no contextual LED_RENDER");

    std::vector<std::uint8_t> stale;
    append32(stale, optional.protocol_state().input_generation - 1);
    append16(stale, NG_V2_PAGE_1); stale.push_back(1);
    require(!optional.deliver({ControllerMessageType::button, 900, stale},
                              {.fragments = {1, 2, 3}}, error) &&
            optional.protocol_state().stale_input > 0,
            "fragmented stale-generation frame was accepted");
    const auto invalid_before = optional.invalid_frames();
    require(optional.deliver({ControllerMessageType::heartbeat, 901,
                              std::vector<std::uint8_t>(8)},
                             {.fragments = {1}, .corrupt_crc = true}, error) &&
            optional.invalid_frames() > invalid_before,
            "corrupt CRC was not rejected by production frame decoder");
    require(!optional.delivered_bytes().empty(), "fault trace omitted delivered bytes");
    require(optional.synchronize(error), error);
    const auto duplicate_before = optional.protocol_state().duplicate_input;
    std::vector<std::uint8_t> duplicate_button;
    append32(duplicate_button, optional.protocol_state().input_generation);
    append16(duplicate_button, NG_V2_PAGE_1); duplicate_button.push_back(1);
    const auto next_sequence = optional.protocol_state().last_input_sequence + 1;
    require(!optional.deliver({ControllerMessageType::button, next_sequence,
                               duplicate_button},
                              {.duplicate = true}, error) &&
            optional.protocol_state().duplicate_input > duplicate_before,
            "duplicate diagnostics did not use production policy");
    const auto gap_before = optional.protocol_state().sequence_gaps;
    require(!optional.deliver({ControllerMessageType::button, next_sequence + 10,
                               duplicate_button}, {}, error) &&
            optional.protocol_state().sequence_gaps > gap_before &&
            optional.synchronize(error),
            "sequence-gap diagnostics and recovery changed");
    require(!optional.deliver({static_cast<ControllerMessageType>(0xff), next_sequence + 11, {}},
                              {}, error),
            "unknown controller message type was accepted");
    require(!optional.deliver({ControllerMessageType::button, next_sequence + 12, {}},
                              {}, error),
            "invalid controller payload length was accepted");
    const auto generation_before_reset = optional.protocol_state().input_generation;
    require(optional.reset(error) &&
            optional.protocol_state().input_generation != generation_before_reset,
            "controller reset did not establish a new session generation");

    VirtualReferenceController bounded_trace(fixture,
        ReferenceV2Personality::baseline_1_3, 256, {2, 16});
    require(bounded_trace.connect(error), error);
    for (int i = 0; i < 8; ++i) bounded_trace.publish_feedback();
    const auto bytes_before_invalid = bounded_trace.delivered_bytes().size();
    require(!bounded_trace.deliver({ControllerMessageType::heartbeat, 1,
                std::vector<std::uint8_t>(8)}, {.fragments = {0}}, error) &&
            bounded_trace.delivered_bytes().size() == bytes_before_invalid,
            "invalid fault configuration mutated the byte trace");
    for (std::uint64_t sequence = 2; sequence < 8; ++sequence)
        (void)bounded_trace.deliver({ControllerMessageType::heartbeat,
            static_cast<std::uint32_t>(sequence),
            std::vector<std::uint8_t>(8)}, {}, error);
    require(bounded_trace.dropped_feedback_trace() > 0 &&
            bounded_trace.dropped_byte_trace() > 0 &&
            bounded_trace.delivered_bytes().size() <= 16,
            "controller traces were not bounded or diagnosed");

    VirtualMidiEndpoint keyboard_a(fixture, 1, "keyboard-a");
    VirtualMidiEndpoint keyboard_b(fixture, 2, "keyboard-b");
    require(keyboard_a.connect(error) && keyboard_b.connect(error), error);
    require(keyboard_a.note_on(0, 60, 100, 1'000, error) &&
            keyboard_b.note_on(0, 60, 80, 1'100, error), error);
    auto pcm = fixture.advance_frames(64);
    require(pcm.finite(), "MIDI input produced non-finite engine PCM");
    require(keyboard_a.note_off(0, 60, 0, 2'000, error) &&
            keyboard_b.note_on(0, 60, 0, 2'100, error), error);
    (void)fixture.advance_frames(64);
    keyboard_a.disconnect();
    require(!keyboard_a.note_on(0, 64, 100, 3'000, error),
            "disconnected MIDI endpoint accepted input");
    require(keyboard_a.connect(error), error);

    require(fixture.command("midi.clock-source-set.v1",
                            {{"source", std::string("external")}}).accepted,
            "external MIDI clock configuration rejected");
    require(keyboard_a.realtime(0xfa, 10'000, error), error);
    for (std::uint64_t pulse = 0; pulse < 12; ++pulse) {
        require(keyboard_a.realtime(0xf8, 20'833'333ULL * (pulse + 1), error), error);
        (void)fixture.advance_frames(64);
    }
    require(fixture.engine().external_clock_state().available,
            "raw MIDI clock did not reach production clock follower");
    require(keyboard_a.realtime(0xfc, 300'000'000, error), error);
    (void)fixture.advance_frames(64);
    require(!fixture.engine().external_clock_state().running,
            "raw MIDI Stop did not stop external clock state");

    require(!keyboard_a.bytes({}, 0, error) &&
            !keyboard_a.pitch_bend(16, 8192, 0, error) &&
            !keyboard_a.realtime(0xfe, 0, error),
            "invalid virtual MIDI packets were accepted");
    std::cout << "neurogenic.virtual-peripheral-tests.v1 passed=6\n";
    return 0;
} catch (const std::exception &exception) {
    std::cerr << "virtual peripheral test failure: " << exception.what() << '\n';
    return 1;
}
