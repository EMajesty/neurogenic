#pragma once

#include "neurogenic/dsp/granular.hpp"
#include "neurogenic/audio/sample.hpp"
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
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
    [[nodiscard]] float sample_absolute(std::uint64_t frame,
                                        std::uint16_t channel,
                                        std::uint64_t generation) const noexcept;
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

using RetainedRegionId = std::uint64_t;

struct RetainedRegion {
    RetainedRegionId identity{};
    std::uint64_t capture_generation{};
    std::uint64_t absolute_begin{}, absolute_end{};
    std::shared_ptr<const Sample> sample;
};

enum class RollingCaptureSource : std::uint8_t {
    physical_input,
    track_post_fader,
    group_post_fader,
    auxiliary_return,
    master_pre_effects,
    master_post_effects
};

struct RollingCaptureSnapshot {
    std::uint64_t revision{}, capture_generation{}, write_position{};
    std::uint64_t valid_begin{}, valid_end{};
    std::array<RetainedRegionId, 2> retained{};
    std::array<std::uint64_t, 2> retained_frames{};
    std::array<bool, 2> retention_pending{};
    std::array<std::uint64_t, 2> retention_request{};
    std::array<std::uint64_t, 2> retention_copied_frames{};
    std::uint64_t rejected_requests{}, expired_requests{}, canceled_requests{};
    RollingCaptureSource source{RollingCaptureSource::master_post_effects};
    std::uint64_t source_identity{};
    bool enabled{true}, source_available{};
};

// Prepared rolling capture plus two independently retained immutable regions.
// The control thread submits bounded retention requests. The callback copies at
// most copy_budget_frames per process() call into a preallocated bank and only
// the control thread publishes/retire shared owners.
class RollingCapture {
  public:
    static constexpr std::size_t retained_slots = 2;
    static constexpr std::size_t retained_banks = 4;
    [[nodiscard]] bool prepare(std::uint32_t sample_rate,
                               float history_seconds = 8.0F,
                               float maximum_region_seconds = 8.0F);
    void set_enabled(bool enabled) noexcept;
    void select_source(RollingCaptureSource source,
                       std::uint64_t identity = 0) noexcept;
    void capture(RollingCaptureSource source, std::uint64_t identity,
                 std::span<const float> left,
                 std::span<const float> right) noexcept;
    // Called exactly once at an audio callback boundary. It activates a
    // coherent source selection and advances/cancels bounded materialization
    // independently of whether the selected routing tap still exists.
    void begin_callback(std::size_t copy_budget_frames = 4096) noexcept;
    void process(std::span<const float> left, std::span<const float> right,
                 std::size_t copy_budget_frames = 4096) noexcept;
    void reset() noexcept;
    [[nodiscard]] bool request_retain(std::size_t slot,
                                      std::uint64_t recent_frames,
                                      RetainedRegionId identity,
                                      std::string &error);
    [[nodiscard]] bool cancel(std::size_t slot) noexcept;
    [[nodiscard]] bool clear_retained(std::size_t slot) noexcept;
    [[nodiscard]] std::optional<RetainedRegion> retained(std::size_t slot);
    [[nodiscard]] SourceView live_source(float seconds) const noexcept {
        return history_.source(seconds);
    }
    [[nodiscard]] RollingCaptureSnapshot snapshot() const noexcept;
    [[nodiscard]] std::size_t memory_bytes() const noexcept;

  private:
    enum class BankState : std::uint8_t {
        free,
        control_preparing,
        queued,
        audio_copying,
        cancel_requested,
        canceled_acknowledged,
        completed,
        published,
        retired,
        expired_acknowledged
    };
    struct Bank {
        std::shared_ptr<Sample> sample;
        std::atomic<BankState> state{BankState::free};
        std::uint64_t request{};
        std::uint64_t generation{}, begin{}, end{}, copied{};
        RetainedRegionId identity{};
        std::uint8_t slot{};
    };
    void materialize(std::size_t budget) noexcept;
    void publish_history() noexcept;
    void activate_source_selection() noexcept;
    [[nodiscard]] bool read_history_publication(
        std::uint64_t &generation, std::uint64_t &write,
        std::uint64_t &valid) const noexcept;
    StereoHistory history_;
    std::array<Bank, retained_banks> banks_;
    std::array<std::atomic<int>, retained_slots> pending_{{-1, -1}};
    std::array<std::atomic<int>, retained_slots> current_{{-1, -1}};
    std::array<std::atomic<std::uint64_t>, retained_slots> published_identity_{};
    std::array<std::atomic<std::uint64_t>, retained_slots> published_frames_{};
    std::array<std::atomic<std::uint64_t>, retained_slots> region_publication_sequence_{};
    std::array<std::atomic<std::uint64_t>, retained_slots> published_request_{};
    std::array<std::atomic<std::uint64_t>, retained_slots> published_copied_{};
    std::atomic<std::uint64_t> revision_{}, rejected_{}, expired_{}, canceled_{};
    std::atomic<std::uint64_t> next_request_{1};
    std::atomic<std::uint64_t> history_publication_sequence_{};
    std::atomic<std::uint64_t> published_generation_{1}, published_write_{},
        published_valid_{};
    std::atomic<bool> enabled_{true};
    std::atomic<bool> source_available_{};
    std::atomic<bool> reset_requested_{};
    std::atomic<std::uint64_t> source_publication_sequence_{};
    std::atomic<RollingCaptureSource> requested_source_{
        RollingCaptureSource::master_post_effects};
    std::atomic<std::uint64_t> requested_source_identity_{};
    RollingCaptureSource active_source_{RollingCaptureSource::master_post_effects};
    std::uint64_t active_source_identity_{};
    std::size_t fairness_cursor_{};
    std::uint32_t sample_rate_{48000};
    std::size_t maximum_region_frames_{};
};

} // namespace neurogenic::granular
