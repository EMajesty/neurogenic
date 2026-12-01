#pragma once

#include "neurogenic/midi/mapping.hpp"
#include <cstdint>
#include <map>
#include <string>

namespace neurogenic {
class ApplicationService;

// Production musical-MIDI integration shared by the appliance and deterministic
// transports. MidiMapper remains the transport/control-surface boundary;
// ApplicationService remains the selected-track and note-ownership authority.
class MidiApplicationInput {
  public:
    MidiApplicationInput(MidiMapper &, ApplicationService &);
    ~MidiApplicationInput();
    MidiApplicationInput(const MidiApplicationInput &) = delete;
    MidiApplicationInput &operator=(const MidiApplicationInput &) = delete;

    // Releases notes owned by one disconnected logical input port. This is a
    // control-thread operation and is deliberately separate from MidiInput.
    void disconnect(std::uint32_t port) noexcept;
    void disconnect_all() noexcept;
    [[nodiscard]] std::uint64_t accepted() const noexcept { return accepted_; }
    [[nodiscard]] std::uint64_t rejected() const noexcept { return rejected_; }
    [[nodiscard]] std::string last_error() const { return last_error_; }

  private:
    struct Source {
        std::uint32_t port{};
        std::uint8_t channel{}, note{};
        auto operator<=>(const Source &) const = default;
    };
    enum class TargetKind : std::uint8_t { instrument, sample_pad };
    struct Target {
        TargetKind kind{TargetKind::instrument};
        std::uint64_t instance{};
        std::uint8_t pad{};
    };
    void receive(const MidiMessage &);
    bool release(const Source &, const Target &) noexcept;

    MidiMapper *mapper_{};
    ApplicationService *application_{};
    std::map<Source, Target> held_;
    std::uint64_t accepted_{}, rejected_{};
    std::string last_error_;
};
} // namespace neurogenic
