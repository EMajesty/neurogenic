#pragma once

#include "neurogenic/application/control.hpp"
#include "neurogenic/application/controller_session.hpp"
#include "neurogenic/application/reference_controller.hpp"
#include "neurogenic/audio/engine.hpp"
#include "neurogenic/audio/sample_manager.hpp"
#include "neurogenic/timeline/edit.hpp"
#include <filesystem>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace neurogenic::testing {

struct PcmCapture {
    std::vector<float> left, right;
    std::uint32_t sample_rate{48'000};
    std::uint64_t absolute_frame_origin{};
    std::uint64_t relative_frame_origin{};
    std::string workflow_step;
    std::optional<MusicalTick> musical_position;
    bool synchronization_advance{};
    [[nodiscard]] std::uint16_t channels() const noexcept;
    [[nodiscard]] std::size_t frames() const noexcept;
    [[nodiscard]] bool finite() const noexcept;
    [[nodiscard]] double rms() const noexcept;
    [[nodiscard]] float peak() const noexcept;
    [[nodiscard]] double channel_energy(bool right_channel) const noexcept;
    [[nodiscard]] double channel_absolute_sum(bool right_channel) const noexcept;
    [[nodiscard]] std::optional<std::size_t> first_non_silent(
        float threshold = 1.0e-6F) const noexcept;
    [[nodiscard]] bool equals(const PcmCapture &, float tolerance = 0) const noexcept;
    bool write_wav(const std::filesystem::path &, std::uint32_t sample_rate,
                   std::string &error) const;
};

class ApplicationFixture {
  public:
    struct Configuration {
        std::uint32_t sample_rate{48'000};
        std::size_t engine_block_size{64};
        std::vector<std::size_t> callback_partitions{64};
        std::uint64_t seed{1};
        std::filesystem::path root;
    };

    ApplicationFixture();
    explicit ApplicationFixture(Configuration);
    ~ApplicationFixture();
    ApplicationFixture(const ApplicationFixture &) = delete;
    ApplicationFixture &operator=(const ApplicationFixture &) = delete;

    [[nodiscard]] AudioEngine &engine() noexcept { return engine_; }
    [[nodiscard]] TimelineService &timeline() noexcept { return timeline_; }
    [[nodiscard]] SampleManager &samples() noexcept { return samples_; }
    [[nodiscard]] ApplicationService &application() noexcept { return application_; }
    [[nodiscard]] const ApplicationService &application() const noexcept {
        return application_;
    }
    [[nodiscard]] const std::filesystem::path &root() const noexcept { return root_; }
    [[nodiscard]] std::uint64_t audio_frame() const noexcept { return audio_frame_; }
    [[nodiscard]] std::uint64_t interaction_milliseconds() const noexcept {
        return interaction_milliseconds_;
    }
    [[nodiscard]] const Configuration &configuration() const noexcept {
        return configuration_;
    }
    [[nodiscard]] std::uint64_t synchronization_frames() const noexcept {
        return synchronization_frames_;
    }

    CommandResult command(std::string,
        std::map<std::string, ApplicationValue> arguments = {});
    bool command_accepted(std::string,
        std::map<std::string, ApplicationValue> arguments, std::string &error);
    PcmCapture advance_frames(std::uint64_t frames);
    PcmCapture advance_duration(std::chrono::nanoseconds duration);
    PcmCapture advance_ticks(MusicalTick ticks);
    PcmCapture advance_beats(double beats);
    PcmCapture advance_bars(double bars);
    std::vector<CommandResult> process_control_cycle();
    ApplicationState process_publication_cycle();
    bool pump_until(std::string condition,
                    const std::function<bool(const ApplicationState &)> &,
                    std::size_t maximum_cycles, std::string &diagnostic);
    bool wait_for_idle(std::string &diagnostic, std::size_t maximum_cycles = 256);

    bool write_sample(std::string_view name, std::span<const float> interleaved,
                      std::uint16_t channels, std::filesystem::path &path,
                      std::string &error) const;
    bool generate_sample(std::string_view name, std::size_t frames,
                         std::uint16_t channels, float frequency,
                         std::filesystem::path &path, std::string &error) const;
    bool import_sample(SampleSlotId, const std::filesystem::path &,
                       std::string &error);
    bool save_as(const std::filesystem::path &, std::string name,
                 std::string &error);
    bool open(const std::filesystem::path &, std::string &error);

    bool controller_input(std::string id, double value, bool pressed,
                          std::string &error);
    [[nodiscard]] ControllerSessionState controller_state() const;

  private:
    std::filesystem::path root_;
    bool remove_root_{};
    Configuration configuration_;
    AudioEngine engine_;
    SampleManager samples_;
    TimelineService timeline_;
    ApplicationService application_;
    std::unique_ptr<ControllerSession> controller_;
    std::uint64_t audio_frame_{}, interaction_milliseconds_{}, input_sequence_{1};
    std::uint64_t synchronization_frames_{};
    long double duration_frame_remainder_{}, tick_frame_remainder_{};
    std::size_t partition_index_{};
};

enum class ScenarioInputBoundary : std::uint8_t {
    fixture, application_command, semantic_controller, protocol_controller,
    midi_bytes, audio, persistence, assertion
};
struct ScenarioStepRecord {
    std::string id, description;
    ScenarioInputBoundary boundary{ScenarioInputBoundary::fixture};
    std::map<std::string, std::string> arguments, observations;
    std::uint64_t audio_frame{}, interaction_milliseconds{};
    std::optional<MusicalTick> transport_tick;
    std::string result;
};
struct ScenarioContext {
    std::string name;
    std::uint64_t seed{};
    std::filesystem::path output_directory;
    std::vector<ScenarioStepRecord> steps;
    std::vector<std::size_t> callback_partitions{64};
    std::uint64_t virtual_frame{};
    void step(std::string description);
    void record(ScenarioStepRecord);
    void observe(const ApplicationFixture &, ScenarioInputBoundary,
                 std::string id, std::string description,
                 std::map<std::string, std::string> arguments = {},
                 std::string result = {});
    void require(bool condition, std::string assertion,
                 std::string expected = {}, std::string observed = {});
};

using ScenarioFunction = std::function<void(ScenarioContext &)>;
struct ScenarioDefinition { std::string name, group; ScenarioFunction run; };

class ScenarioRegistry {
  public:
    void add(ScenarioDefinition);
    [[nodiscard]] const std::vector<ScenarioDefinition> &all() const noexcept;
    int run(std::string selection, bool group, std::uint64_t seed,
            const std::filesystem::path &output, bool machine_readable) const;
  private:
    std::vector<ScenarioDefinition> scenarios_;
};

} // namespace neurogenic::testing
