#include "neurogenic/application/reference_controller.hpp"
#include "neurogenic/controller_v2_wire.h"
#include <algorithm>

namespace neurogenic {
namespace {
const std::array<ReferenceDestination, 8> primary{{
    {"performance", "PERF", "Performance", "performance", "root"},
    {"sequencer", "SEQ", "Sequencer", "sequencer", "steps"},
    {"sample", "SAMPLE", "Sample", "sample", "sample"},
    {"sound", "SOUND", "Sound", "sound", "instrument"},
    {"mixer", "MIX", "Mixer", "mixer", "tracks"},
    {"modulation", "MOD", "Modulation", "fx", "modulation"},
    {"macros", "MACRO", "Macros", "fx", "macros"},
    {"browser", "BROWSE", "Browser", "browser", "root"},
}};
const std::array<ReferenceDestination, 8> secondary{{
    {"xy", "XY", "XY Performance", "performance", "xy"},
    {"song", "SONG", "Song Arrangement", "sequencer", "arrangement"},
    {"slice", "SLICE", "Slice Editor", "sample", "slice"},
    {"presets", "PRESET", "Presets", "sound", "presets"},
    {"fx", "FX", "Effects", "fx", "chain"},
    {"modulation-routing", "ROUTE", "Modulation Routing", "fx", "routes"},
    {"scenes", "SCENE", "Scenes", "fx", "scenes"},
    {"setup", "SETUP", "Setup", "setup", "audio"},
}};
ControlCapability button(std::string id, std::string label) {
    return {std::move(id),
            std::move(label),
            ControlType::momentary_button,
            {FeedbackType::rgb_led}};
}
ControlBinding binding(std::string id, std::string semantic, int index = -1) {
    ControlBinding result;
    result.control_id = std::move(id);
    result.semantic = std::move(semantic);
    result.index = index;
    return result;
}
ControlBinding action_binding(std::string id, std::string action,
                              bool shifted = false) {
    ControlBinding result;
    result.control_id = std::move(id);
    result.action_id = std::move(action);
    result.shift = shifted;
    return result;
}
ControlBinding feedback_action_binding(std::string id, std::string action,
                                       bool shifted = false) {
    auto result = action_binding(id, std::move(action), shifted);
    result.feedback_id = result.control_id;
    return result;
}
GestureChord chord(std::string owner, std::string input, std::string action,
                   std::vector<std::string> contexts = {}) {
    GestureChord result;
    result.owner_control = std::move(owner);
    result.input_control = std::move(input);
    result.target.action_id = std::move(action);
    result.contexts = std::move(contexts);
    return result;
}
} // namespace

const std::array<ReferenceDestination, 8> &reference_primary_destinations() {
    return primary;
}
const std::array<ReferenceDestination, 8> &reference_secondary_destinations() {
    return secondary;
}
const ReferenceDestination *reference_destination(std::string_view id) {
    for (const auto *table : {&primary, &secondary})
        for (const auto &item : *table)
            if (item.id == id)
                return &item;
    return nullptr;
}

ControllerDeviceDescriptor reference_controller_v2_descriptor() {
    ControllerDeviceDescriptor result;
    result.descriptor_id = "neurogenic.reference-controller-v2.v1";
    result.device_id = "neurogenic.reference-controller-v2";
    result.display_name = "NEUROGENIC Reference Controller V2";
    result.transport = ControllerTransport::usb_cdc;
    result.protocol_major = NG_CONTROLLER_PROTOCOL_MAJOR;
    result.protocol_minor = NG_CONTROLLER_V2_PROTOCOL_MINOR;
    for (int i = 1; i <= 8; ++i)
        result.controls.push_back(
            button("page." + std::to_string(i), "Page " + std::to_string(i)));
    for (int i = 1; i <= 8; ++i)
        result.controls.push_back(button("function." + std::to_string(i),
                                         "Function " + std::to_string(i)));
    for (int i = 1; i <= 8; ++i)
        result.controls.push_back({"parameter." + std::to_string(i),
                                   "Parameter " + std::to_string(i),
                                   ControlType::relative_encoder,
                                   {FeedbackType::parameter_value}});
    result.controls.push_back({"data",
                               "DATA",
                               ControlType::relative_encoder,
                               {FeedbackType::parameter_value}});
    for (const auto id : {"back", "up", "enter", "left", "down", "right"})
        result.controls.push_back(button("navigation." + std::string(id), id));
    for (const auto id : {"mute", "solo", "arm", "track", "page", "erase",
                          "undo", "copy", "shift", "select"})
        result.controls.push_back(button("edit." + std::string(id), id));
    for (const auto id : {"click", "tap", "quant", "record-mode", "fill",
                          "repeat", "loop", "record", "stop", "play"})
        result.controls.push_back(button("transport." + std::string(id), id));
    for (int i = 1; i <= 16; ++i)
        result.controls.push_back(
            button("pad." + std::to_string(i), "Pad " + std::to_string(i)));
    return result;
}

ControllerProfile reference_controller_v2_profile() {
    ControllerProfile result;
    result.profile_id = "neurogenic.reference-controller-v2.default.v1";
    result.device_id = "neurogenic.reference-controller-v2";
    result.capabilities = {result.device_id, "Reference Controller V2",
                           reference_controller_v2_descriptor().controls, true};
    for (int i = 1; i <= 8; ++i)
        result.bindings.push_back(
            binding("page." + std::to_string(i), "reference-page", i - 1));
    for (int i = 1; i <= 8; ++i)
        result.bindings.push_back(
            binding("function." + std::to_string(i), "context-button", i - 1));
    for (int i = 1; i <= 8; ++i)
        result.bindings.push_back(binding("parameter." + std::to_string(i),
                                          "context-encoder", i - 1));
    result.bindings.push_back(binding("edit.shift", "modifier-shift"));
    result.bindings.push_back(binding("edit.select", "modifier-select"));
    result.bindings.push_back(binding("data", "focus-data"));
    result.bindings.push_back(
        action_binding("navigation.back", "navigation.cancel.v1"));
    result.bindings.push_back(
        action_binding("navigation.back", "navigation.root.v1", true));
    result.bindings.push_back(
        action_binding("navigation.enter", "navigation.confirm.v1"));
    result.bindings.push_back(
        action_binding("navigation.enter", "project.save-request.v1", true));
    result.bindings.push_back(
        action_binding("navigation.up", "navigation.focus-previous.v1"));
    result.bindings.push_back(
        action_binding("navigation.down", "navigation.focus-next.v1"));
    result.bindings.push_back(
        action_binding("navigation.left", "navigation.focus-previous.v1"));
    result.bindings.push_back(
        action_binding("navigation.right", "navigation.focus-next.v1"));
    result.bindings.push_back(
        action_binding("navigation.up", "navigation.page-previous.v1", true));
    result.bindings.push_back(
        action_binding("navigation.down", "navigation.page-next.v1", true));
    result.bindings.push_back(
        action_binding("navigation.left", "navigation.first.v1", true));
    result.bindings.push_back(
        action_binding("navigation.right", "navigation.last.v1", true));
    result.bindings.push_back(action_binding("edit.undo", "edit.undo.v1"));
    result.bindings.push_back(
        action_binding("edit.undo", "edit.redo.v1", true));
    result.bindings.push_back(feedback_action_binding(
        "edit.copy", "clipboard.copy-selection.v1"));
    result.bindings.push_back(
        action_binding("transport.play", "transport.play.v1"));
    result.bindings.push_back(
        action_binding("transport.play", "transport.restart.v1", true));
    result.bindings.push_back(
        action_binding("transport.stop", "transport.stop.v1"));
    result.bindings.push_back(
        action_binding("transport.stop", "transport.panic.v1", true));
    result.bindings.push_back(feedback_action_binding(
        "transport.click", "transport.metronome-toggle.v1"));
    result.bindings.push_back(action_binding(
        "transport.click", "transport.count-in-configure.v1", true));
    result.bindings.push_back(feedback_action_binding(
        "transport.tap", "transport.tap-tempo.v1"));
    result.bindings.push_back(action_binding(
        "transport.quant", "timing.quantization-open.v1"));
    result.bindings.push_back(action_binding(
        "transport.quant", "timing.swing-open.v1", true));
    auto record = binding("transport.record", "recording-toggle");
    record.feedback_id = record.control_id;
    result.bindings.push_back(std::move(record));
    result.bindings.push_back(action_binding(
        "transport.record", "event-recording.policy-configure.v1", true));
    result.bindings.push_back(action_binding(
        "transport.record-mode", "event-recording.mode-toggle.v1"));
    result.bindings.push_back(action_binding(
        "transport.record-mode", "event-recording.source-configure.v1", true));
    result.bindings.push_back(feedback_action_binding(
        "transport.loop", "transport.loop-toggle.v1"));
    result.bindings.push_back(action_binding(
        "transport.loop", "event-recording.range-configure.v1", true));
    for (int i = 1; i <= 16; ++i)
        result.bindings.push_back(
            binding("pad." + std::to_string(i), "performance-pad", i - 1));
    for (const auto &control : result.capabilities.controls)
        if (std::none_of(result.bindings.begin(), result.bindings.end(),
                         [&](const auto &item) {
                             return item.control_id == control.id;
                         })) {
            ControlBinding empty;
            empty.control_id = control.id;
            empty.explicitly_unassigned = true;
            result.bindings.push_back(std::move(empty));
        }
    return result;
}

GestureConfiguration reference_controller_v2_gestures() {
    GestureConfiguration result;
    result.maximum_active_controls = 67;
    for (const auto &control : reference_controller_v2_descriptor().controls) {
        GestureControlPolicy policy;
        policy.control_id = control.id;
        policy.policy = GestureDispatchPolicy::immediate;
        policy.global_across_context = control.id.starts_with("page.");
        if (control.id == "edit.shift") {
            policy.modifier = "shift";
            policy.policy = GestureDispatchPolicy::modifier_only;
            policy.latchable = true;
            policy.global_across_context = true;
            policy.global_during_modal = true;
        } else if (control.id == "edit.select") {
            policy.modifier = "select";
            policy.policy = GestureDispatchPolicy::modifier_only;
        } else if (control.id == "edit.track" ||
                   control.id == "edit.page" ||
                   control.id == "edit.mute" ||
                   control.id == "edit.solo" ||
                   control.id == "edit.arm" ||
                   control.id == "edit.erase") {
            policy.modifier = control.id;
            policy.policy = GestureDispatchPolicy::modifier_only;
            if (control.id == "edit.solo" || control.id == "edit.arm") {
                policy.latchable = true;
                policy.latch_on_tap = true;
            }
        } else if (control.id == "transport.tap") {
            policy.modifier = control.id;
            policy.policy = GestureDispatchPolicy::deferred_tap;
        } else if (control.id == "transport.repeat") {
            policy.modifier = control.id;
            policy.policy = GestureDispatchPolicy::modifier_only;
        } else if (control.id == "edit.copy") {
            policy.modifier = control.id;
            policy.policy = GestureDispatchPolicy::deferred_tap;
        } else if (control.id == "transport.fill") {
            policy.policy = GestureDispatchPolicy::momentary;
            policy.press_target.action_id = "performance.fill-set.v1";
            policy.press_target.arguments = {{"active", true}};
            policy.release_target.action_id = "performance.fill-set.v1";
            policy.release_target.arguments = {{"active", false}};
            policy.global_across_context = true;
        } else if (control.id == "navigation.up" ||
                   control.id == "navigation.down" ||
                   control.id == "navigation.left" ||
                   control.id == "navigation.right") {
            policy.policy = GestureDispatchPolicy::repeatable;
        }
        if (control.id.starts_with("navigation.") ||
            control.id == "transport.stop")
            policy.global_during_modal = true;
        if (control.id.starts_with("pad."))
            policy.deferred_tap_contexts.push_back("sequencer");
        result.controls.push_back(std::move(policy));
    }
    for (int i = 1; i <= 16; ++i) {
        const auto pad = "pad." + std::to_string(i);
        result.chords.push_back(
            chord("edit.track", pad, "reference.track-pad.v1"));
        result.chords.push_back(
            chord("edit.page", pad, "reference.page-pad.v1"));
        result.chords.push_back(
            chord("edit.mute", pad, "reference.mute-pad.v1"));
        result.chords.push_back(
            chord("edit.solo", pad, "reference.solo-pad.v1"));
        result.chords.push_back(
            chord("edit.arm", pad, "reference.arm-pad.v1"));
        result.chords.push_back(
            chord("edit.erase", pad, "reference.erase-pad.v1"));
        result.chords.push_back(
            chord("transport.repeat", pad, "reference.repeat-pad.v1"));
        result.chords.push_back(
            chord("edit.copy", pad, "reference.copy-pad.v1",
                  {"sequencer"}));
        result.chords.push_back(
            chord("edit.shift", pad, "reference.select-step.v1",
                  {"sequencer"}));
        result.chords.push_back(
            chord("edit.select", pad, "reference.extend-step-selection.v1",
                  {"sequencer"}));
        result.chords.push_back(
            chord(pad, "parameter.*", "reference.step-encoder.v1",
                  {"sequencer"}));
    }
    result.chords.push_back(
        chord("edit.shift", "edit.solo", "track.solo-clear.v1"));
    result.chords.push_back(
        chord("edit.solo", "edit.shift", "track.solo-clear.v1"));
    result.chords.push_back(
        chord("edit.shift", "edit.arm", "track.record-arm-clear.v1"));
    result.chords.push_back(
        chord("edit.arm", "edit.shift", "track.record-arm-clear.v1"));
    result.chords.push_back(
        chord("transport.tap", "data", "reference.tempo-data.v1"));
    result.chords.push_back(chord(
        "transport.repeat", "data",
        "performance.note-repeat-division-next.v1"));
    result.chords.push_back(chord(
        "edit.shift", "transport.repeat",
        "performance.note-repeat-triplet-toggle.v1"));
    result.chords.push_back(chord(
        "transport.repeat", "edit.shift",
        "performance.note-repeat-triplet-toggle.v1"));
    result.chords.push_back(chord(
        "edit.shift", "edit.copy", "reference.clipboard-paste.v1",
        {"sequencer"}));
    result.chords.push_back(chord(
        "edit.copy", "edit.shift", "reference.clipboard-paste.v1",
        {"sequencer"}));
    result.chords.push_back(
        chord("edit.shift", "transport.fill", "performance.fill-latch.v1"));
    result.chords.push_back(
        chord("edit.shift", "edit.select", "step.selection-clear.v1"));
    return result;
}
} // namespace neurogenic
