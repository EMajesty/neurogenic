#pragma once

#include "neurogenic/device/registry.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace neurogenic::granular {

enum class Window : std::uint8_t { hann, triangle, tukey, rectangular };
enum class Interpolation : std::uint8_t { linear, cubic };
enum class Boundary : std::uint8_t { stop, wrap, clamp };
enum class PitchVariationMode : std::uint8_t {
    continuous,
    chromatic,
    major_scale,
    octave
};
enum class PitchScale : std::uint8_t { major, natural_minor, pentatonic };

struct SourceView {
    using Reader = float (*)(const void *, std::size_t, std::uint16_t,
                             std::uint64_t) noexcept;
    DeviceAssetId identity{};
    std::uint64_t version{};
    const float *interleaved{};
    std::size_t frames{};
    std::uint16_t channels{};
    std::uint32_t sample_rate{};
    std::size_t region_begin{};
    std::size_t region_end{};
    const void *reader_context{};
    Reader reader{};

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] float sample(std::size_t frame, std::uint16_t channel) const noexcept;
};

struct Parameters {
    float position{};                 // normalized region position [0, 1]
    float position_spray{};           // normalized region radius [0, 1]
    float duration_ms{80.0F};          // [5, 1000]
    float duration_variation{};        // [0, 1]
    float density{12.0F};              // grains/second [0, 1000]
    float density_variation{};         // [0, 1]
    float pitch_semitones{};           // [-48, 48]
    float pitch_variation{};           // semitones [0, 24]
    PitchVariationMode pitch_variation_mode{PitchVariationMode::continuous};
    PitchScale pitch_scale{PitchScale::major};
    float reverse_probability{};       // [0, 1]
    float amplitude{0.25F};             // [0, 1]
    float amplitude_variation{};        // [0, 1]
    // 0 is mono, 0.5 preserves a stereo source, and 1 doubles its width.
    float source_width{0.5F};            // [0, 1]
    float stereo_spread{};              // grain pan variation [0, 1]
    float output_gain{1.0F};            // [0, 4]
    float tukey_alpha{0.5F};            // [0, 1]
    Window window{Window::hann};
    Interpolation interpolation{Interpolation::linear};
    Boundary boundary{Boundary::stop};
};

struct Diagnostics {
    std::uint64_t started{};
    std::uint64_t rejected{};
    std::uint64_t retired{};
    std::uint16_t active_grains{};
    std::uint16_t active_voices{};
};

// One callback-owned counter can coordinate several kernels without sharing
// either kernel's grain pool. Lowering limit never retires an audible grain;
// admission resumes only after natural retirement brings active below limit.
struct SharedAdmission {
    std::uint16_t limit{256};
    std::uint16_t active{};
    std::uint64_t started{};
    std::uint64_t rejected{};
    std::uint64_t retired{};
    std::array<std::uint16_t, 2> active_by_owner{};
    std::array<bool, 2> requesting{};
};

struct Trigger {
    std::uint32_t frame_offset{};
    std::uint32_t voice{};
};

class Kernel {
  public:
    static constexpr std::size_t maximum_grains = 256;
    static constexpr std::size_t maximum_voices = 16;
    static constexpr std::size_t maximum_starts_per_frame = 16;

    explicit Kernel(std::uint32_t sample_rate = 48000,
                    std::uint64_t seed = 0x4e4752414e554c41ULL) noexcept;

    void set_source(SourceView) noexcept;
    void set_parameters(Parameters) noexcept;
    void set_grain_limit(std::uint16_t limit) noexcept;
    void set_shared_admission(SharedAdmission *admission,
                              std::uint8_t owner = 0) noexcept;
    void set_shared_requesting(bool requesting) noexcept;
    void set_seed(std::uint64_t seed) noexcept;
    void set_voice_gain(std::uint32_t voice, float gain) noexcept;
    void set_spawn_delay(double frames) noexcept;
    [[nodiscard]] std::uint64_t voice_generation(std::uint32_t voice) const noexcept;
    [[nodiscard]] const Parameters &parameters() const noexcept { return parameters_; }
    [[nodiscard]] bool note_on(std::uint32_t voice, float pitch_semitones = 0.0F) noexcept;
    void note_off(std::uint32_t voice) noexcept;
    [[nodiscard]] bool trigger(std::uint32_t voice) noexcept;
    void process(std::span<float> left, std::span<float> right,
                 std::span<const Trigger> triggers = {}) noexcept;
    void reset() noexcept;
    [[nodiscard]] Diagnostics diagnostics() const noexcept;

    [[nodiscard]] static float evaluate_window(Window, std::uint32_t age,
                                               std::uint32_t duration,
                                               float tukey_alpha = 0.5F) noexcept;

  private:
    static constexpr std::size_t window_table_size = 1024;
    static const std::array<float, window_table_size> hann_table_;
    struct Voice {
        bool active{};
        float pitch{};
        double frames_until_spawn{};
        std::uint64_t random_state{};
        float gain{1.0F};
        std::uint64_t generation{};
    };
    struct Grain {
        bool active{};
        std::uint16_t voice{};
        std::uint64_t voice_generation{};
        SourceView source{};
        double position{};
        double increment{1.0};
        std::uint32_t duration{}, age{};
        Window window{Window::hann};
        Boundary boundary{Boundary::stop};
        Interpolation interpolation{Interpolation::linear};
        float amplitude{}, left_gain{}, right_gain{}, tukey_alpha{}, detached_gain{1.0F};
    };

    [[nodiscard]] bool spawn(std::uint32_t voice) noexcept;
    [[nodiscard]] float random(Voice &) noexcept;
    [[nodiscard]] double next_interval(Voice &) noexcept;
    [[nodiscard]] float read(const Grain &, std::uint16_t channel) const noexcept;
    [[nodiscard]] static float grain_window(const Grain &) noexcept;
    [[nodiscard]] static std::size_t map_index(const SourceView &, std::int64_t,
                                               Boundary) noexcept;
    [[nodiscard]] static bool position_valid(const SourceView &, double,
                                             Boundary) noexcept;

    std::uint32_t sample_rate_{};
    std::uint64_t seed_{};
    SourceView source_{};
    Parameters parameters_{};
    std::array<Voice, maximum_voices> voices_{};
    std::array<Grain, maximum_grains> grains_{};
    Diagnostics diagnostics_{};
    std::uint16_t grain_limit_{maximum_grains};
    std::uint16_t active_grains_{};
    SharedAdmission *shared_admission_{};
    std::uint8_t shared_owner_{};
};

} // namespace neurogenic::granular
