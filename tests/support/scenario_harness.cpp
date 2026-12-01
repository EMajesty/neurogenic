#include "scenario_harness.hpp"
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace neurogenic::testing {
namespace {
#ifndef NEUROGENIC_TEST_BUILD_REVISION
#define NEUROGENIC_TEST_BUILD_REVISION "unknown"
#endif
std::atomic<std::uint64_t> fixture_identity{1};
void u16(std::ostream &out, std::uint16_t value) {
    out.put(static_cast<char>(value)); out.put(static_cast<char>(value >> 8));
}
void u32(std::ostream &out, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
        out.put(static_cast<char>(value >> shift));
}
std::string json_escape(std::string_view value) {
    std::string result;
    for (const char c : value) {
        if (c == '"' || c == '\\') result.push_back('\\');
        result.push_back(c == '\n' ? ' ' : c);
    }
    return result;
}
}

std::size_t PcmCapture::frames() const noexcept { return std::min(left.size(), right.size()); }
bool PcmCapture::finite() const noexcept {
    return std::all_of(left.begin(), left.end(), [](float v) { return std::isfinite(v); }) &&
           std::all_of(right.begin(), right.end(), [](float v) { return std::isfinite(v); });
}
double PcmCapture::rms() const noexcept {
    if (!frames()) return 0;
    long double sum{};
    for (std::size_t i = 0; i < frames(); ++i)
        sum += left[i] * left[i] + right[i] * right[i];
    return std::sqrt(static_cast<double>(sum / (2 * frames())));
}
float PcmCapture::peak() const noexcept {
    float result{};
    for (float v : left) result = std::max(result, std::abs(v));
    for (float v : right) result = std::max(result, std::abs(v));
    return result;
}
double PcmCapture::channel_energy(bool use_right) const noexcept {
    double result{}; const auto &values = use_right ? right : left;
    for (float value : values) result += std::abs(value);
    return result;
}
std::optional<std::size_t> PcmCapture::first_non_silent(float threshold) const noexcept {
    for (std::size_t i = 0; i < frames(); ++i)
        if (std::abs(left[i]) > threshold || std::abs(right[i]) > threshold) return i;
    return std::nullopt;
}
bool PcmCapture::equals(const PcmCapture &other, float tolerance) const noexcept {
    if (left.size() != other.left.size() || right.size() != other.right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i)
        if (std::abs(left[i] - other.left[i]) > tolerance ||
            std::abs(right[i] - other.right[i]) > tolerance) return false;
    return true;
}
bool PcmCapture::write_wav(const std::filesystem::path &path,
                           std::uint32_t rate, std::string &error) const {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) { error = "cannot create WAV artifact"; return false; }
    const auto bytes = static_cast<std::uint32_t>(frames() * 2 * sizeof(float));
    out.write("RIFF", 4); u32(out, 36 + bytes); out.write("WAVEfmt ", 8);
    u32(out, 16); u16(out, 3); u16(out, 2); u32(out, rate);
    u32(out, rate * 2 * sizeof(float)); u16(out, 2 * sizeof(float)); u16(out, 32);
    out.write("data", 4); u32(out, bytes);
    for (std::size_t i = 0; i < frames(); ++i) {
        out.write(reinterpret_cast<const char *>(&left[i]), sizeof(float));
        out.write(reinterpret_cast<const char *>(&right[i]), sizeof(float));
    }
    error.clear(); return static_cast<bool>(out);
}

ApplicationFixture::ApplicationFixture() : ApplicationFixture(Configuration{}) {}
ApplicationFixture::ApplicationFixture(Configuration configuration)
    : configuration_(std::move(configuration)),
      engine_(configuration_.sample_rate, configuration_.engine_block_size),
      samples_(engine_),
      timeline_([this](const Timeline &value, std::string &error) {
          return engine_.queue_timeline(value, error);
      }), application_(engine_, timeline_, samples_) {
    if (configuration_.callback_partitions.empty()) configuration_.callback_partitions = {64};
    if (configuration_.root.empty()) {
        root_ = std::filesystem::temp_directory_path() /
                ("neurogenic-scenario-" + std::to_string(configuration_.seed) + "-" +
                 std::to_string(fixture_identity.fetch_add(1)));
        remove_root_ = true;
    } else root_ = configuration_.root;
    std::filesystem::create_directories(root_);
    controller_ = std::make_unique<ControllerSession>(
        application_, reference_controller_v2_descriptor(),
        reference_controller_v2_profile(), "scenario-reference-v2", 256,
        [this] { return interaction_milliseconds_; });
    std::string ignored;
    if (controller_->valid())
        (void)controller_->configure_gestures(reference_controller_v2_gestures(), ignored);
}
ApplicationFixture::~ApplicationFixture() {
    controller_.reset(); samples_.shutdown();
    if (remove_root_) { std::error_code ignored; std::filesystem::remove_all(root_, ignored); }
}
CommandResult ApplicationFixture::command(
    std::string action, std::map<std::string, ApplicationValue> arguments) {
    return application_.execute({std::move(action), std::move(arguments), "scenario", audio_frame_});
}
bool ApplicationFixture::command_accepted(
    std::string action, std::map<std::string, ApplicationValue> arguments,
    std::string &error) {
    const auto result = command(std::move(action), std::move(arguments));
    error = result.error; return result.accepted;
}
PcmCapture ApplicationFixture::advance_frames(std::uint64_t remaining) {
    PcmCapture result; result.left.reserve(remaining); result.right.reserve(remaining);
    while (remaining) {
        const auto requested = configuration_.callback_partitions[
            partition_index_++ % configuration_.callback_partitions.size()];
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, requested));
        std::vector<float> left(count), right(count);
        engine_.process(left, right);
        result.left.insert(result.left.end(), left.begin(), left.end());
        result.right.insert(result.right.end(), right.begin(), right.end());
        remaining -= count; audio_frame_ += count;
        interaction_milliseconds_ = audio_frame_ * 1000 / configuration_.sample_rate;
    }
    return result;
}
PcmCapture ApplicationFixture::advance_duration(std::chrono::nanoseconds duration) {
    const auto exact = static_cast<long double>(duration.count()) * configuration_.sample_rate /
                       1'000'000'000.0L + duration_frame_remainder_;
    const auto frames = static_cast<std::uint64_t>(std::floor(exact));
    duration_frame_remainder_ = exact - frames;
    return advance_frames(frames);
}
PcmCapture ApplicationFixture::advance_ticks(MusicalTick ticks) {
    const auto state = application_.snapshot();
    const auto exact = static_cast<long double>(ticks) * configuration_.sample_rate * 60.0L /
                       (state.tempo_bpm * ticks_per_quarter) + tick_frame_remainder_;
    const auto frames = static_cast<std::uint64_t>(std::floor(exact));
    tick_frame_remainder_ = exact - frames;
    return advance_frames(frames);
}
PcmCapture ApplicationFixture::advance_beats(double beats) {
    return advance_ticks(static_cast<MusicalTick>(std::llround(beats * ticks_per_quarter)));
}
PcmCapture ApplicationFixture::advance_bars(double bars) {
    const auto state = application_.snapshot();
    const auto beat_ticks = ticks_per_quarter * 4 / state.time_signature_denominator;
    return advance_ticks(static_cast<MusicalTick>(std::llround(
        bars * state.time_signature_numerator * beat_ticks)));
}
std::vector<CommandResult> ApplicationFixture::process_control_cycle() {
    return application_.dispatch_pending();
}
ApplicationState ApplicationFixture::process_publication_cycle() {
    return application_.snapshot();
}
bool ApplicationFixture::pump_until(
    std::string condition, const std::function<bool(const ApplicationState &)> &predicate,
    std::size_t maximum, std::string &diagnostic) {
    for (std::size_t cycle = 0; cycle < maximum; ++cycle) {
        (void)process_control_cycle(); (void)advance_frames(configuration_.engine_block_size);
        const auto state = application_.snapshot();
        if (predicate(state)) { diagnostic.clear(); return true; }
    }
    const auto state = application_.snapshot();
    diagnostic = "bounded wait expired: " + condition + " revision=" +
                 std::to_string(state.revision) + " pending-history=" +
                 std::to_string(state.history_pending) + " project-error=" + state.project_error;
    return false;
}
bool ApplicationFixture::wait_for_idle(std::string &diagnostic, std::size_t maximum) {
    return pump_until("application idle", [](const ApplicationState &state) {
        return !state.project_loading && !state.project_saving && !state.history_pending;
    }, maximum, diagnostic);
}
bool ApplicationFixture::write_sample(std::string_view name,
    std::span<const float> data, std::uint16_t channels,
    std::filesystem::path &path, std::string &error) const {
    if (!channels || data.size() % channels) { error = "invalid generated sample layout"; return false; }
    path = root_ / std::string(name);
    PcmCapture pcm;
    const auto frames = data.size() / channels;
    pcm.left.resize(frames); pcm.right.resize(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        pcm.left[i] = data[i * channels];
        pcm.right[i] = channels == 1 ? pcm.left[i] : data[i * channels + 1];
    }
    return pcm.write_wav(path, configuration_.sample_rate, error);
}
bool ApplicationFixture::generate_sample(std::string_view name, std::size_t frames,
    std::uint16_t channels, float frequency, std::filesystem::path &path,
    std::string &error) const {
    std::vector<float> data(frames * channels);
    for (std::size_t frame = 0; frame < frames; ++frame)
        for (std::uint16_t channel = 0; channel < channels; ++channel)
            data[frame * channels + channel] = 0.4F * std::sin(
                6.283185307F * frequency * frame / configuration_.sample_rate + channel * 0.3F);
    return write_sample(name, data, channels, path, error);
}
bool ApplicationFixture::import_sample(SampleSlotId slot,
    const std::filesystem::path &path, std::string &error) {
    if (!command_accepted("sample.load.v1", {{"slot_id", std::int64_t(slot.value)},
        {"path", path.string()}}, error)) return false;
    samples_.wait_idle();
    return pump_until("sample audio activation", [&, slot](const ApplicationState &) {
        return samples_.status(slot).state == SampleSlotLoadState::loaded;
    }, 256, error);
}
bool ApplicationFixture::save_as(const std::filesystem::path &path,
                                  std::string name, std::string &error) {
    if (!command_accepted("project.save-as.v1", {{"path", path.string()},
        {"name", std::move(name)}}, error)) return false;
    return wait_for_idle(error);
}
bool ApplicationFixture::open(const std::filesystem::path &path, std::string &error) {
    std::jthread audio([this](std::stop_token stop) {
        std::array<float, 64> left{}, right{};
        while (!stop.stop_requested()) { engine_.process(left, right); std::this_thread::yield(); }
    });
    const auto accepted = command_accepted("project.open.v1", {{"path", path.string()}}, error);
    audio.request_stop(); audio.join();
    return accepted && wait_for_idle(error);
}
bool ApplicationFixture::controller_input(std::string id, double value,
                                          bool pressed, std::string &error) {
    if (!controller_ || !controller_->valid()) { error = "controller session unavailable"; return false; }
    return controller_->input({std::move(id), value, 0.0, pressed,
        input_sequence_++, 1}, error);
}
ControllerSessionState ApplicationFixture::controller_state() const {
    return controller_ ? controller_->state() : ControllerSessionState{};
}

void ScenarioContext::step(std::string description) { steps.push_back(std::move(description)); }
void ScenarioContext::require(bool condition, std::string assertion,
                              std::string expected, std::string observed) {
    if (condition) return;
    std::ostringstream message; message << assertion;
    if (!expected.empty() || !observed.empty())
        message << " expected=" << expected << " observed=" << observed;
    throw std::runtime_error(message.str());
}
void ScenarioRegistry::add(ScenarioDefinition scenario) { scenarios_.push_back(std::move(scenario)); }
const std::vector<ScenarioDefinition> &ScenarioRegistry::all() const noexcept { return scenarios_; }
int ScenarioRegistry::run(std::string selection, bool group, std::uint64_t seed,
    const std::filesystem::path &output, bool machine) const {
    std::filesystem::create_directories(output);
    std::size_t passed{}, selected{};
    for (const auto &scenario : scenarios_) {
        if (selection != "all" && (group ? scenario.group != selection : scenario.name != selection)) continue;
        ++selected; ScenarioContext context{scenario.name, seed, output};
        std::error_code ignored;
        std::filesystem::remove(output / (scenario.name + ".failure.json"), ignored);
        try {
            scenario.run(context); ++passed;
            if (machine) std::cout << "{\"schema\":\"neurogenic.scenario-result.v1\",\"scenario\":\""
                << json_escape(scenario.name) << "\",\"seed\":" << seed << ",\"status\":\"passed\",\"steps\":" << context.steps.size() << "}\n";
        } catch (const std::exception &failure) {
            const auto artifact = output / (scenario.name + ".failure.json");
            std::ofstream out(artifact);
            out << "{\"schema\":\"neurogenic.scenario-failure.v1\",\"scenario\":\""
                << json_escape(scenario.name) << "\",\"seed\":" << seed
                << ",\"build_revision\":\"" << NEUROGENIC_TEST_BUILD_REVISION << "\""
                << ",\"callback_partitions\":[64],\"failed_assertion\":\""
                << json_escape(failure.what()) << "\",\"steps\":[";
            for (std::size_t i = 0; i < context.steps.size(); ++i)
                out << (i ? ",\"" : "\"") << json_escape(context.steps[i]) << "\"";
            out << "]}\n";
            std::cerr << "SCENARIO FAILURE " << scenario.name << ": " << failure.what()
                      << " artifact=" << artifact << '\n';
        }
    }
    if (!selected) { std::cerr << "unknown scenario selection: " << selection << '\n'; return 2; }
    std::cout << "neurogenic.scenario.summary.v1 passed=" << passed
              << " selected=" << selected << '\n';
    return passed == selected ? 0 : 1;
}
} // namespace neurogenic::testing
