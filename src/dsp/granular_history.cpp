#include "neurogenic/dsp/granular_history.hpp"
#include <algorithm>
#include <cmath>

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
std::size_t StereoHistory::memory_bytes() const noexcept {
    return samples_.capacity() * sizeof(float);
}

} // namespace neurogenic::granular
