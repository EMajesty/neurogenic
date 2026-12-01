#include "neurogenic/midi/application_input.hpp"
#include "neurogenic/application/control.hpp"
#include "neurogenic/instrument/instrument.hpp"
#include <algorithm>

namespace neurogenic {
namespace {
std::uint8_t sample_pad(std::uint8_t note) noexcept {
    return note >= 36 && note < 52 ? static_cast<std::uint8_t>(note - 36)
                                  : static_cast<std::uint8_t>(note % 16);
}
}

MidiApplicationInput::MidiApplicationInput(MidiMapper &mapper,
                                           ApplicationService &application)
    : mapper_(&mapper), application_(&application) {
    mapper_->set_raw_handler([this](const MidiMessage &message) { receive(message); });
}

MidiApplicationInput::~MidiApplicationInput() {
    disconnect_all();
    if (mapper_) mapper_->set_raw_handler({});
}

bool MidiApplicationInput::release(const Source &source,
                                   const Target &target) noexcept {
    try {
        ApplicationCommand command;
        if (target.kind == TargetKind::sample_pad) {
            command.action_id = "pad.release.v1";
            command.arguments = {{"pad", std::int64_t(target.pad)}};
        } else {
            command.action_id = "instrument.note-off.v1";
            command.arguments = {{"note", std::int64_t(source.note)},
                                 {"instance_id", std::int64_t(target.instance)}};
        }
        command.source_id = "midi:" + std::to_string(source.port) + ":" +
            std::to_string(source.channel);
        const auto result = application_->execute(command);
        if (!result.accepted) last_error_ = result.error;
        return result.accepted;
    } catch (const std::exception &exception) {
        last_error_ = std::string("MIDI note release failed: ") + exception.what();
    } catch (...) {
        last_error_ = "MIDI note release failed with an unknown exception";
    }
    return false;
}

void MidiApplicationInput::receive(const MidiMessage &message) {
    const MidiPacket packet{message.port,
        {message.status, message.data1, message.data2}, message.size,
        message.timestamp_ns, 0};
    if (!application_->receive_midi(packet)) {
        ++rejected_;
        last_error_ = "application MIDI input queue is full";
        return;
    }
    if (message.size < 3) { ++accepted_; return; }
    const auto type = message.status & 0xf0;
    if (type != 0x80 && type != 0x90) { ++accepted_; return; }
    const bool note_on = type == 0x90 && message.data2 != 0;
    const Source source{message.port,
        static_cast<std::uint8_t>(message.status & 0x0f), message.data1};
    if (!note_on) {
        const auto held = held_.find(source);
        if (held != held_.end()) {
            if (release(source, held->second)) ++accepted_; else ++rejected_;
            held_.erase(held);
        } else {
            ++accepted_; // MIDI permits unmatched release after reconnect/reset.
        }
        return;
    }

    // A repeated note-on from one source deterministically retriggers its old
    // ownership. Equal pitches from distinct ports/channels remain independent.
    if (const auto previous = held_.find(source); previous != held_.end()) {
        (void)release(source, previous->second);
        held_.erase(previous);
    }
    const auto state = application_->snapshot();
    const auto track = std::find_if(state.tracks.begin(), state.tracks.end(),
        [&](const TrackSummary &candidate) {
            return candidate.id == state.selected_track;
        });
    if (track == state.tracks.end()) {
        ++rejected_; last_error_ = "MIDI input has no selected track"; return;
    }
    if (track->instrument_id == external_midi_instrument_id) {
        // The raw packet already reached the production MIDI router. It must not
        // also create a local voice.
        ++accepted_; return;
    }

    ApplicationCommand command;
    Target target;
    if (track->instrument_id == sample_instrument_id) {
        target.kind = TargetKind::sample_pad;
        target.pad = sample_pad(message.data1);
        command.action_id = "pad.trigger.v1";
        command.arguments = {{"pad", std::int64_t(target.pad)},
            {"velocity", double(message.data2) / 127.0}};
    } else {
        target.kind = TargetKind::instrument;
        target.instance = track->instrument_instance_id;
        command.action_id = "instrument.note-on.v1";
        command.arguments = {{"note", std::int64_t(message.data1)},
            {"velocity", double(message.data2) / 127.0},
            {"instance_id", std::int64_t(target.instance)}};
    }
    command.source_id = "midi:" + std::to_string(source.port) + ":" +
        std::to_string(source.channel);
    const auto result = application_->execute(command);
    if (!result.accepted) {
        ++rejected_; last_error_ = result.error; return;
    }
    held_.emplace(source, target);
    ++accepted_;
    last_error_.clear();
}

void MidiApplicationInput::disconnect(std::uint32_t port) noexcept {
    for (auto held = held_.begin(); held != held_.end();) {
        if (held->first.port != port) { ++held; continue; }
        if (release(held->first, held->second)) ++accepted_; else ++rejected_;
        held = held_.erase(held);
    }
}

void MidiApplicationInput::disconnect_all() noexcept {
    for (const auto &[source, target] : held_)
        if (release(source, target)) ++accepted_; else ++rejected_;
    held_.clear();
}
} // namespace neurogenic
