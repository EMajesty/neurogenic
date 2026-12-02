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
            bank.state.store(BankState::idle, std::memory_order_relaxed);
        }
    } catch (...) {
        return false;
    }
    for (auto &value : pending_) value.store(-1, std::memory_order_relaxed);
    for (auto &value : current_) value.store(-1, std::memory_order_relaxed);
    revision_.store(1, std::memory_order_relaxed);
    rejected_.store(0, std::memory_order_relaxed);
    expired_.store(0, std::memory_order_relaxed);
    canceled_.store(0, std::memory_order_relaxed);
    enabled_.store(true, std::memory_order_relaxed);
    published_generation_.store(history_.capture_generation(),
                                std::memory_order_relaxed);
    published_write_.store(0, std::memory_order_relaxed);
    published_valid_.store(0, std::memory_order_relaxed);
    return true;
}

void RollingCapture::set_enabled(bool enabled) noexcept {
    enabled_.store(enabled, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

void RollingCapture::select_source(RollingCaptureSource source,
                                   std::uint64_t identity) noexcept {
    source_identity_.store(identity, std::memory_order_relaxed);
    source_.store(source, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

void RollingCapture::capture(RollingCaptureSource source,
                             std::uint64_t identity,
                             std::span<const float> left,
                             std::span<const float> right) noexcept {
    if (source_.load(std::memory_order_acquire) != source ||
        source_identity_.load(std::memory_order_relaxed) != identity)
        return;
    process(left, right);
}

void RollingCapture::process(std::span<const float> left,
                             std::span<const float> right,
                             std::size_t copy_budget_frames) noexcept {
    materialize(std::min<std::size_t>(copy_budget_frames, 16384));
    if (!enabled_.load(std::memory_order_acquire)) return;
    const auto frames = std::min(left.size(), right.size());
    for (std::size_t frame = 0; frame < frames; ++frame)
        history_.write(left[frame], right[frame]);
    published_generation_.store(history_.capture_generation(),
                                std::memory_order_relaxed);
    published_valid_.store(history_.valid_frames(), std::memory_order_relaxed);
    published_write_.store(history_.write_position(), std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
}

void RollingCapture::reset() noexcept {
    history_.clear();
    published_generation_.store(history_.capture_generation(),
                                std::memory_order_relaxed);
    published_valid_.store(0, std::memory_order_relaxed);
    published_write_.store(history_.write_position(), std::memory_order_release);
    for (std::size_t slot = 0; slot < retained_slots; ++slot)
        (void)cancel(slot);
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
        const auto state = bank.state.load(std::memory_order_acquire);
        const auto is_current = std::any_of(
            current_.begin(), current_.end(), [&](const auto &current) {
                return current.load(std::memory_order_acquire) ==
                       static_cast<int>(index);
            });
        if ((state == BankState::idle || state == BankState::ready ||
             state == BankState::canceled || state == BankState::expired) &&
            bank.sample.use_count() == 1 && !is_current) {
            selected = static_cast<int>(index);
            break;
        }
    }
    const auto end = published_write_.load(std::memory_order_acquire);
    const auto valid = published_valid_.load(std::memory_order_relaxed);
    const auto frames = std::min<std::uint64_t>(recent_frames, valid);
    if (selected < 0 || !frames) {
        rejected_.fetch_add(1, std::memory_order_relaxed);
        error = selected < 0 ? "retained-region banks are exhausted"
                             : "rolling history is empty";
        return false;
    }
    auto &bank = banks_[static_cast<std::size_t>(selected)];
    bank.sample->interleaved.resize(maximum_region_frames_ * 2);
    bank.generation = published_generation_.load(std::memory_order_relaxed);
    bank.begin = end - frames;
    bank.end = end;
    bank.copied = 0;
    bank.identity = identity;
    bank.slot = static_cast<std::uint8_t>(slot);
    bank.state.store(BankState::copying, std::memory_order_release);
    pending_[slot].store(selected, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_relaxed);
    error.clear();
    return true;
}

bool RollingCapture::cancel(std::size_t slot) noexcept {
    if (slot >= retained_slots) return false;
    const auto index = pending_[slot].exchange(-1, std::memory_order_acq_rel);
    if (index < 0) return false;
    banks_[static_cast<std::size_t>(index)].state.store(
        BankState::canceled, std::memory_order_release);
    canceled_.fetch_add(1, std::memory_order_relaxed);
    revision_.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void RollingCapture::materialize(std::size_t budget) noexcept {
    for (std::size_t slot = 0; slot < retained_slots && budget; ++slot) {
        const auto index = pending_[slot].load(std::memory_order_acquire);
        if (index < 0) continue;
        auto &bank = banks_[static_cast<std::size_t>(index)];
        if (bank.state.load(std::memory_order_acquire) != BankState::copying)
            continue;
        const auto remaining = bank.end - bank.begin - bank.copied;
        const auto count = std::min<std::uint64_t>(remaining, budget);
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
            bank.state.store(BankState::expired, std::memory_order_release);
            pending_[slot].store(-1, std::memory_order_release);
            expired_.fetch_add(1, std::memory_order_relaxed);
            revision_.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        bank.copied += count;
        budget -= static_cast<std::size_t>(count);
        if (bank.begin + bank.copied == bank.end) {
            bank.state.store(BankState::ready, std::memory_order_release);
            const auto previous = current_[slot].exchange(
                index, std::memory_order_acq_rel);
            if (previous >= 0 && previous != index)
                banks_[static_cast<std::size_t>(previous)].state.store(
                    BankState::idle, std::memory_order_release);
            pending_[slot].store(-1, std::memory_order_release);
            revision_.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

std::optional<RetainedRegion> RollingCapture::retained(std::size_t slot) {
    if (slot >= retained_slots) return std::nullopt;
    const auto index = current_[slot].load(std::memory_order_acquire);
    if (index < 0) return std::nullopt;
    auto &bank = banks_[static_cast<std::size_t>(index)];
    if (bank.state.load(std::memory_order_acquire) != BankState::ready)
        return std::nullopt;
    const auto frames = static_cast<std::size_t>(bank.end - bank.begin);
    bank.sample->interleaved.resize(frames * 2);
    return RetainedRegion{bank.identity, bank.generation, bank.begin, bank.end,
                          bank.sample};
}

RollingCaptureSnapshot RollingCapture::snapshot() const noexcept {
    RollingCaptureSnapshot result;
    result.revision = revision_.load(std::memory_order_acquire);
    result.write_position = published_write_.load(std::memory_order_acquire);
    result.capture_generation = published_generation_.load(std::memory_order_relaxed);
    result.valid_end = result.write_position;
    result.valid_begin = result.valid_end -
                         published_valid_.load(std::memory_order_relaxed);
    result.rejected_requests = rejected_.load(std::memory_order_relaxed);
    result.expired_requests = expired_.load(std::memory_order_relaxed);
    result.canceled_requests = canceled_.load(std::memory_order_relaxed);
    result.enabled = enabled_.load(std::memory_order_relaxed);
    for (std::size_t slot = 0; slot < retained_slots; ++slot) {
        result.retention_pending[slot] =
            pending_[slot].load(std::memory_order_acquire) >= 0;
        const auto index = current_[slot].load(std::memory_order_acquire);
        if (index < 0) continue;
        const auto &bank = banks_[static_cast<std::size_t>(index)];
        result.retained[slot] = bank.identity;
        result.retained_frames[slot] = bank.end - bank.begin;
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
