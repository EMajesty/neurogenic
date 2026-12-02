#pragma once

#include "neurogenic/dsp/granular.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace neurogenic::granular {

// Bounded control-publication payload shared by live-history granular devices.
// Hosts copy this value through their existing revisioned publication mailbox;
// it intentionally contains no source pointers or per-grain state.
struct RuntimeSnapshot {
    std::uint32_t revision{};
    std::uint16_t active_grains{};
    std::uint16_t grain_budget{};
    std::uint16_t cloud_a_active{};
    std::uint16_t cloud_b_active{};
    float cloud_a_position{};
    float cloud_b_position{};
    float valid_history_seconds{};
    std::uint64_t capture_generation{};
    std::uint64_t history_write_position{};
    std::uint64_t rejected_starts{};
    bool frozen{};
};

// Callback-owned prepared stereo history. Source snapshots use an absolute
// origin in SourceView::version. Active grains therefore keep their spawn-time
// address while the writer advances; expired addresses read silence rather
// than unrelated wrapped content. Absolute addressing remains monotonic across
// clear(), while capture_generation() identifies logical recording epochs.
class StereoHistory {
  public:
    [[nodiscard]] bool prepare(std::uint32_t sample_rate,
                               float maximum_seconds = 8.0F);
    void clear() noexcept;
    void write(float left, float right) noexcept;
    [[nodiscard]] SourceView source(float active_seconds,
                                    std::size_t guard_frames = 4) const noexcept;
    [[nodiscard]] std::size_t capacity_frames() const noexcept;
    [[nodiscard]] std::size_t valid_frames() const noexcept;
    [[nodiscard]] std::uint64_t capture_generation() const noexcept;
    [[nodiscard]] std::uint64_t write_position() const noexcept;
    [[nodiscard]] std::size_t memory_bytes() const noexcept;

  private:
    static float read(const void *, std::size_t, std::uint16_t,
                      std::uint64_t) noexcept;
    std::vector<float> samples_;
    std::uint32_t sample_rate_{48000};
    std::size_t capacity_{}, valid_{};
    std::uint64_t written_{};
    std::uint64_t generation_{1};
};

} // namespace neurogenic::granular
