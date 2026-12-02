#include "neurogenic/dsp/granular_history.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace neurogenic::granular {

bool StereoHistory::prepare(std::uint32_t sample_rate, float maximum_seconds) {
    if (!sample_rate || !std::isfinite(maximum_seconds) ||
        maximum_seconds < 1.0F || maximum_seconds > 8.0F)
        return false;
    sample_rate_ = sample_rate;
    capacity_ = static_cast<std::size_t>(
        std::ceil(static_cast<double>(sample_rate) * maximum_seconds));
    samples_.assign(capacity_ * 2, 0.0F);
    valid_ = 0;
    written_ = 0;
    generation_ = 1;
    return true;
}

void StereoHistory::clear() noexcept {
    // Logical invalidation is sufficient because read() checks the absolute
    // valid range. Avoid touching the full multi-megabyte ring on PANIC/reset.
    valid_ = 0;
    if (++generation_ == 0) generation_ = 1;
}

void StereoHistory::write(float left, float right) noexcept {
    if (!capacity_) return;
    const auto frame = static_cast<std::size_t>(written_ % capacity_);
    samples_[frame * 2] = std::isfinite(left) ? left : 0.0F;
    samples_[frame * 2 + 1] = std::isfinite(right) ? right : 0.0F;
    ++written_;
    valid_ = std::min(capacity_, valid_ + 1);
}

SourceView StereoHistory::source(float active_seconds,
                                 std::size_t guard_frames) const noexcept {
    SourceView result;
    if (!capacity_ || !std::isfinite(active_seconds)) return result;
    const auto requested = static_cast<std::size_t>(std::clamp(
        static_cast<double>(active_seconds) * sample_rate_, 1.0,
        static_cast<double>(capacity_)));
    const auto active = std::min(valid_, requested);
    if (active <= guard_frames) return result;
    const auto readable = active - guard_frames;
    result.identity.value = 0x484953544f525931ULL;
    result.version = written_ - active;
    result.frames = readable;
    result.channels = 2;
    result.sample_rate = sample_rate_;
    result.region_begin = 0;
    result.region_end = readable;
    result.reader_context = this;
    result.reader = &StereoHistory::read;
    return result;
}

float StereoHistory::read(const void *opaque, std::size_t frame,
                          std::uint16_t channel,
                          std::uint64_t origin) noexcept {
    const auto &history = *static_cast<const StereoHistory *>(opaque);
    if (!history.capacity_ || channel > 1 || frame > UINT64_MAX - origin)
        return 0.0F;
    const auto absolute = origin + frame;
    const auto oldest = history.written_ - history.valid_;
    if (absolute < oldest || absolute >= history.written_) return 0.0F;
    const auto index = static_cast<std::size_t>(absolute % history.capacity_);
    return history.samples_[index * 2 + channel];
}

std::size_t StereoHistory::capacity_frames() const noexcept { return capacity_; }
std::size_t StereoHistory::valid_frames() const noexcept { return valid_; }
std::uint64_t StereoHistory::capture_generation() const noexcept {
    return generation_;
}
std::uint64_t StereoHistory::write_position() const noexcept { return written_; }
float StereoHistory::sample_absolute(std::uint64_t frame, std::uint16_t channel,
                                     std::uint64_t generation) const noexcept {
    if (generation != generation_ || channel > 1 || !capacity_) return 0.0F;
    const auto oldest = written_ - valid_;
    if (frame < oldest || frame >= written_) return 0.0F;
    return samples_[static_cast<std::size_t>(frame % capacity_) * 2 + channel];
}
std::size_t StereoHistory::memory_bytes() const noexcept {
    return samples_.capacity() * sizeof(float);
}

bool RollingCapture::prepare(std::uint32_t sample_rate, float history_seconds,
                             float maximum_region_seconds) {
    if (!sample_rate || !std::isfinite(maximum_region_seconds) ||
        maximum_region_seconds < 0.25F || maximum_region_seconds > 32.0F ||
        !history_.prepare(sample_rate, history_seconds))
        return false;
    sample_rate_ = sample_rate;
    maximum_region_frames_ = static_cast<std::size_t>(
        std::ceil(static_cast<double>(sample_rate) * maximum_region_seconds));
    try {
        for (auto &bank : banks_) {
            bank.sample = std::make_shared<Sample>();
            bank.sample->sample_rate = sample_rate;
            bank.sample->channels = 2;
            bank.sample->interleaved.assign(maximum_region_frames_ * 2, 0.0F);
            bank.state.store(BankState::free, std::memory_order_relaxed);
        }
    } catch (...) {
        return false;
    }
    for (auto &value : pending_) value.store(-1, std::memory_order_relaxed);
    for (auto &value : current_) value.store(-1, std::memory_order_relaxed);
    for (auto &value : published_identity_) value.store(0, std::memory_order_relaxed);
    for (auto &value : published_frames_) value.store(0, std::memory_order_relaxed);
    for (auto &value : region_publication_sequence_) value.store(0, std::memory_order_relaxed);
    for (auto &value : published_request_) value.store(0, std::memory_order_relaxed);
    for (auto &value : published_copied_) value.store(0, std::memory_order_relaxed);
    revision_.store(1, std::memory_order_relaxed);
    rejected_.store(0, std::memory_order_relaxed);
    expired_.store(0, std::memory_order_relaxed);
    canceled_.store(0, std::memory_order_relaxed);
    enabled_.store(true, std::memory_order_relaxed);
    source_available_.store(false, std::memory_order_relaxed);
    reset_requested_.store(false, std::memory_order_relaxed);
    published_generation_.store(history_.capture_generation(),
                                std::memory_order_relaxed);
    published_write_.store(0, std::memory_order_relaxed);
    published_valid_.store(0, std::memory_order_relaxed);
    history_publication_sequence_.store(0, std::memory_order_relaxed);
    source_publication_sequence_.store(0, std::memory_order_relaxed);
    next_request_.store(1, std::memory_order_relaxed);
    active_source_ = requested_source_.load(std::memory_order_relaxed);
    active_source_identity_ = requested_source_identity_.load(std::memory_order_relaxed);
    fairness_cursor_ = 0;
    return true;
}

void RollingCapture::set_enabled(bool enabled) noexcept {
    enabled_.store(enabled, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

void RollingCapture::select_source(RollingCaptureSource source,
                                   std::uint64_t identity) noexcept {
    source_publication_sequence_.fetch_add(1, std::memory_order_acq_rel);
    requested_source_.store(source, std::memory_order_relaxed);
    requested_source_identity_.store(identity, std::memory_order_relaxed);
    source_publication_sequence_.fetch_add(1, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

void RollingCapture::capture(RollingCaptureSource source,
                             std::uint64_t identity,
                             std::span<const float> left,
                             std::span<const float> right) noexcept {
    if (active_source_ != source || active_source_identity_ != identity)
        return;
    source_available_.store(true, std::memory_order_relaxed);
    if (!enabled_.load(std::memory_order_acquire)) return;
    const auto frames = std::min(left.size(), right.size());
    for (std::size_t frame = 0; frame < frames; ++frame)
        history_.write(left[frame], right[frame]);
    publish_history();
}

void RollingCapture::activate_source_selection() noexcept {
    RollingCaptureSource source{};
    std::uint64_t identity{};
    for (;;) {
        const auto before = source_publication_sequence_.load(std::memory_order_acquire);
        if (before & 1U) continue;
        source = requested_source_.load(std::memory_order_relaxed);
        identity = requested_source_identity_.load(std::memory_order_relaxed);
        const auto after = source_publication_sequence_.load(std::memory_order_acquire);
        if (before == after) break;
    }
    if (source == active_source_ && identity == active_source_identity_) return;
    active_source_ = source;
    active_source_identity_ = identity;
    history_.clear();
    publish_history();
}

void RollingCapture::begin_callback(std::size_t copy_budget_frames) noexcept {
    if (source_available_.exchange(false, std::memory_order_relaxed))
        revision_.fetch_add(1, std::memory_order_relaxed);
    if (reset_requested_.exchange(false, std::memory_order_acq_rel)) {
        history_.clear();
        for (std::size_t slot = 0; slot < retained_slots; ++slot) {
            const auto index = pending_[slot].load(std::memory_order_acquire);
            if (index < 0) continue;
            auto &state = banks_[static_cast<std::size_t>(index)].state;
            auto expected = state.load(std::memory_order_acquire);
            while (expected == BankState::queued ||
                   expected == BankState::audio_copying) {
                if (state.compare_exchange_weak(expected,
                                                BankState::cancel_requested,
                                                std::memory_order_acq_rel))
                    break;
            }
        }
        publish_history();
    }
    activate_source_selection();
    materialize(std::min<std::size_t>(copy_budget_frames, 16384));
}

void RollingCapture::process(std::span<const float> left,
                             std::span<const float> right,
                             std::size_t copy_budget_frames) noexcept {
    begin_callback(copy_budget_frames);
    if (!enabled_.load(std::memory_order_acquire)) return;
    source_available_.store(true, std::memory_order_relaxed);
    const auto frames = std::min(left.size(), right.size());
    for (std::size_t frame = 0; frame < frames; ++frame)
        history_.write(left[frame], right[frame]);
    publish_history();
}

void RollingCapture::publish_history() noexcept {
    history_publication_sequence_.fetch_add(1, std::memory_order_acq_rel);
    published_generation_.store(history_.capture_generation(), std::memory_order_relaxed);
    published_valid_.store(history_.valid_frames(), std::memory_order_relaxed);
    published_write_.store(history_.write_position(), std::memory_order_relaxed);
    history_publication_sequence_.fetch_add(1, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

bool RollingCapture::read_history_publication(std::uint64_t &generation,
                                              std::uint64_t &write,
                                              std::uint64_t &valid) const noexcept {
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        const auto before = history_publication_sequence_.load(std::memory_order_acquire);
        if (before & 1U) continue;
        generation = published_generation_.load(std::memory_order_relaxed);
        write = published_write_.load(std::memory_order_relaxed);
        valid = published_valid_.load(std::memory_order_relaxed);
        const auto after = history_publication_sequence_.load(std::memory_order_acquire);
        if (before == after) return true;
    }
    return false;
}

void RollingCapture::reset() noexcept {
    // Reset is a control request. The callback owns history and bank copying,
    // so invalidation and cancellation are acknowledged at its next boundary.
    reset_requested_.store(true, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

bool RollingCapture::request_retain(std::size_t slot,
                                    std::uint64_t recent_frames,
                                    RetainedRegionId identity,
                                    std::string &error) {
    if (slot >= retained_slots || !identity || !recent_frames ||
        recent_frames > maximum_region_frames_) {
        error = "invalid retained-region request";
        return false;
    }
    if (pending_[slot].load(std::memory_order_acquire) >= 0) {
        error = "retained-region request is already pending";
        return false;
    }
    int selected = -1;
    for (std::size_t index = 0; index < banks_.size(); ++index) {
        auto &bank = banks_[index];
        auto state = bank.state.load(std::memory_order_acquire);
        const auto is_current = std::any_of(
            current_.begin(), current_.end(), [&](const auto &current) {
                return current.load(std::memory_order_acquire) ==
                       static_cast<int>(index);
            });
        if ((state == BankState::canceled_acknowledged ||
             state == BankState::expired_acknowledged ||
             state == BankState::retired) && bank.sample.use_count() == 1)
            bank.state.compare_exchange_strong(state, BankState::free,
                                               std::memory_order_acq_rel);
        if (bank.state.load(std::memory_order_acquire) == BankState::free &&
            bank.sample.use_count() == 1 && !is_current) {
            selected = static_cast<int>(index);
            break;
        }
    }
    std::uint64_t generation{}, end{}, valid{};
    if (!read_history_publication(generation, end, valid) ||
        recent_frames > valid || selected < 0) {
        rejected_.fetch_add(1, std::memory_order_relaxed);
        error = selected < 0 ? "retained-region banks are exhausted" :
                recent_frames > valid ? "requested exact range is not available" :
                                        "rolling history observation is unstable";
        return false;
    }
    auto &bank = banks_[static_cast<std::size_t>(selected)];
    bank.state.store(BankState::control_preparing, std::memory_order_relaxed);
    bank.sample->interleaved.resize(static_cast<std::size_t>(recent_frames) * 2);
    bank.request = next_request_.fetch_add(1, std::memory_order_relaxed);
    if (!bank.request) bank.request = next_request_.fetch_add(1, std::memory_order_relaxed);
    bank.generation = generation;
    bank.begin = end - recent_frames;
    bank.end = end;
    bank.copied = 0;
    bank.identity = identity;
    bank.slot = static_cast<std::uint8_t>(slot);
    bank.state.store(BankState::queued, std::memory_order_release);
    pending_[slot].store(selected, std::memory_order_release);
    published_request_[slot].store(bank.request, std::memory_order_release);
    published_copied_[slot].store(0, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
    error.clear();
    return true;
}

bool RollingCapture::cancel(std::size_t slot) noexcept {
    if (slot >= retained_slots) return false;
    const auto index = pending_[slot].load(std::memory_order_acquire);
    if (index < 0) return false;
    auto &bank = banks_[static_cast<std::size_t>(index)];
    auto state = bank.state.load(std::memory_order_acquire);
    while (state == BankState::queued || state == BankState::audio_copying) {
        if (bank.state.compare_exchange_weak(state, BankState::cancel_requested,
                                             std::memory_order_acq_rel)) {
            revision_.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

bool RollingCapture::clear_retained(std::size_t slot) noexcept {
    if (slot >= retained_slots ||
        pending_[slot].load(std::memory_order_acquire) >= 0)
        return false;
    const auto index = current_[slot].exchange(-1, std::memory_order_acq_rel);
    if (index < 0) return false;
    banks_[static_cast<std::size_t>(index)].state.store(
        BankState::retired, std::memory_order_release);
    region_publication_sequence_[slot].fetch_add(1, std::memory_order_acq_rel);
    published_identity_[slot].store(0, std::memory_order_relaxed);
    published_frames_[slot].store(0, std::memory_order_relaxed);
    region_publication_sequence_[slot].fetch_add(1, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void RollingCapture::materialize(std::size_t budget) noexcept {
    std::size_t active{};
    for (std::size_t slot = 0; slot < retained_slots; ++slot) {
        const auto index = pending_[slot].load(std::memory_order_acquire);
        if (index < 0) continue;
        const auto state = banks_[static_cast<std::size_t>(index)].state.load(
            std::memory_order_acquire);
        if (state == BankState::queued || state == BankState::audio_copying)
            ++active;
    }
    // Every live request receives service during this callback. Rotating the
    // first slot determines who receives the odd remainder without permitting
    // a full-budget request to let another request's oldest frames expire.
    const auto fair_share = active == 0 ? std::size_t{} : budget / active;
    auto remainder = active == 0 ? std::size_t{} : budget % active;
    for (std::size_t offset = 0; offset < retained_slots && budget; ++offset) {
        const auto slot = (fairness_cursor_ + offset) % retained_slots;
        const auto index = pending_[slot].load(std::memory_order_acquire);
        if (index < 0) continue;
        auto &bank = banks_[static_cast<std::size_t>(index)];
        auto state = bank.state.load(std::memory_order_acquire);
        if (state == BankState::cancel_requested) {
            bank.state.store(BankState::canceled_acknowledged, std::memory_order_release);
            pending_[slot].store(-1, std::memory_order_release);
            published_copied_[slot].store(bank.copied, std::memory_order_release);
            canceled_.fetch_add(1, std::memory_order_relaxed);
            revision_.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        if (state == BankState::queued) {
            if (!bank.state.compare_exchange_strong(state, BankState::audio_copying,
                                                    std::memory_order_acq_rel))
                continue;
        } else if (state != BankState::audio_copying) continue;
        const auto remaining = bank.end - bank.begin - bank.copied;
        const auto allowance = std::min(
            budget, fair_share + (remainder != 0 ? std::size_t{1} : std::size_t{}));
        if (remainder) --remainder;
        const auto count = std::min<std::uint64_t>(remaining, allowance);
        bool valid = true;
        for (std::uint64_t frame = 0; frame < count; ++frame) {
            const auto absolute = bank.begin + bank.copied + frame;
            // Generation and range are checked independently of sample value;
            // zero is valid recorded audio.
            const auto oldest = history_.write_position() - history_.valid_frames();
            if (bank.generation != history_.capture_generation() ||
                absolute < oldest || absolute >= history_.write_position()) {
                valid = false;
                break;
            }
            bank.sample->interleaved[(bank.copied + frame) * 2] =
                history_.sample_absolute(absolute, 0, bank.generation);
            bank.sample->interleaved[(bank.copied + frame) * 2 + 1] =
                history_.sample_absolute(absolute, 1, bank.generation);
        }
        if (!valid) {
            bank.state.store(BankState::expired_acknowledged, std::memory_order_release);
            pending_[slot].store(-1, std::memory_order_release);
            expired_.fetch_add(1, std::memory_order_relaxed);
            revision_.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        bank.copied += count;
        published_copied_[slot].store(bank.copied, std::memory_order_release);
        budget -= static_cast<std::size_t>(count);
        if (bank.begin + bank.copied == bank.end) {
            auto completing = BankState::audio_copying;
            if (!bank.state.compare_exchange_strong(completing, BankState::completed,
                                                    std::memory_order_acq_rel))
                continue;
            const auto previous = current_[slot].exchange(
                index, std::memory_order_acq_rel);
            if (previous >= 0 && previous != index)
                banks_[static_cast<std::size_t>(previous)].state.store(
                    BankState::retired, std::memory_order_release);
            region_publication_sequence_[slot].fetch_add(1, std::memory_order_acq_rel);
            published_identity_[slot].store(bank.identity, std::memory_order_relaxed);
            published_frames_[slot].store(bank.end - bank.begin, std::memory_order_relaxed);
            region_publication_sequence_[slot].fetch_add(1, std::memory_order_release);
            bank.state.store(BankState::published, std::memory_order_release);
            pending_[slot].store(-1, std::memory_order_release);
            revision_.fetch_add(1, std::memory_order_relaxed);
        }
    }
    fairness_cursor_ = (fairness_cursor_ + 1) % retained_slots;
}

std::optional<RetainedRegion> RollingCapture::retained(std::size_t slot) {
    if (slot >= retained_slots) return std::nullopt;
    const auto index = current_[slot].load(std::memory_order_acquire);
    if (index < 0) return std::nullopt;
    auto &bank = banks_[static_cast<std::size_t>(index)];
    if (bank.state.load(std::memory_order_acquire) != BankState::published)
        return std::nullopt;
    return RetainedRegion{bank.identity, bank.generation, bank.begin, bank.end,
                          bank.sample};
}

RollingCaptureSnapshot RollingCapture::snapshot() const noexcept {
    RollingCaptureSnapshot result;
    result.revision = revision_.load(std::memory_order_acquire);
    std::uint64_t valid{};
    if (!read_history_publication(result.capture_generation,
                                  result.write_position, valid)) return result;
    result.valid_end = result.write_position;
    result.valid_begin = result.valid_end -
                         valid;
    result.rejected_requests = rejected_.load(std::memory_order_relaxed);
    result.expired_requests = expired_.load(std::memory_order_relaxed);
    result.canceled_requests = canceled_.load(std::memory_order_relaxed);
    result.enabled = enabled_.load(std::memory_order_relaxed);
    result.source_available = source_available_.load(std::memory_order_relaxed);
    for (;;) {
        const auto before = source_publication_sequence_.load(std::memory_order_acquire);
        if (before & 1U) continue;
        result.source = requested_source_.load(std::memory_order_relaxed);
        result.source_identity = requested_source_identity_.load(std::memory_order_relaxed);
        const auto after = source_publication_sequence_.load(std::memory_order_acquire);
        if (before == after) break;
    }
    for (std::size_t slot = 0; slot < retained_slots; ++slot) {
        result.retention_pending[slot] =
            pending_[slot].load(std::memory_order_acquire) >= 0;
        result.retention_request[slot] = published_request_[slot].load(std::memory_order_acquire);
        result.retention_copied_frames[slot] = published_copied_[slot].load(std::memory_order_acquire);
        for (unsigned attempt = 0; attempt < 32; ++attempt) {
            const auto before = region_publication_sequence_[slot].load(
                std::memory_order_acquire);
            if (before & 1U) continue;
            const auto identity = published_identity_[slot].load(
                std::memory_order_relaxed);
            const auto frames = published_frames_[slot].load(
                std::memory_order_relaxed);
            const auto after = region_publication_sequence_[slot].load(
                std::memory_order_acquire);
            if (before == after) {
                result.retained[slot] = identity;
                result.retained_frames[slot] = frames;
                break;
            }
        }
    }
    return result;
}

std::size_t RollingCapture::memory_bytes() const noexcept {
    std::size_t bytes = history_.memory_bytes();
    for (const auto &bank : banks_)
        if (bank.sample) bytes += bank.sample->interleaved.capacity() * sizeof(float);
    return bytes;
}

} // namespace neurogenic::granular
