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
#include <limits>
#include <unistd.h>

namespace neurogenic::testing {
namespace {
#ifndef NEUROGENIC_TEST_BUILD_REVISION
#define NEUROGENIC_TEST_BUILD_REVISION "unknown"
#endif
std::atomic<std::uint64_t> fixture_identity{1};
constexpr std::uint32_t minimum_sample_rate = 8'000;
constexpr std::uint32_t maximum_sample_rate = 384'000;
constexpr std::size_t maximum_block_size = 8'192;
constexpr std::uint64_t maximum_advance_frames = 48'000ULL * 60ULL * 10ULL;
ApplicationFixture::Configuration validated(ApplicationFixture::Configuration value) {
    if (value.sample_rate < minimum_sample_rate || value.sample_rate > maximum_sample_rate)
        throw std::invalid_argument("scenario sample rate is outside 8000..384000 Hz");
    if (!value.engine_block_size || value.engine_block_size > maximum_block_size)
        throw std::invalid_argument("scenario engine block size is outside 1..8192 frames");
    if (value.callback_partitions.empty()) value.callback_partitions = {value.engine_block_size};
    if (value.callback_partitions.size() > 256)
        throw std::invalid_argument("scenario callback partition list exceeds 256 entries");
    for (const auto partition : value.callback_partitions)
        if (!partition || partition > maximum_block_size)
            throw std::invalid_argument("scenario callback partitions must be 1..8192 frames");
    return value;
}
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
        switch (static_cast<unsigned char>(c)) {
        case '"': result += "\\\""; break;
        case '\\': result += "\\\\"; break;
        case '\b': result += "\\b"; break;
        case '\f': result += "\\f"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                std::ostringstream escaped;
                escaped << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                        << static_cast<unsigned>(static_cast<unsigned char>(c));
                result += escaped.str();
            } else result.push_back(c);
        }
    }
    return result;
}
const char *boundary_name(ScenarioInputBoundary boundary) noexcept {
    switch (boundary) {
    case ScenarioInputBoundary::fixture: return "fixture";
    case ScenarioInputBoundary::application_command: return "application-command";
    case ScenarioInputBoundary::semantic_controller: return "semantic-controller";
    case ScenarioInputBoundary::protocol_controller: return "protocol-controller";
    case ScenarioInputBoundary::midi_bytes: return "midi-bytes";
    case ScenarioInputBoundary::audio: return "audio";
    case ScenarioInputBoundary::persistence: return "persistence";
    case ScenarioInputBoundary::assertion: return "assertion";
    }
    return "unknown";
}
void json_map(std::ostream &out, const std::map<std::string, std::string> &values) {
    out << '{'; std::size_t index{};
    for (const auto &[key, value] : values)
        out << (index++ ? ",\"" : "\"") << json_escape(key) << "\":\""
            << json_escape(value) << '"';
    out << '}';
}
}

std::uint16_t PcmCapture::channels() const noexcept {
    if (left.empty() && right.empty()) return 0;
    return right.empty() ? 1 : 2;
}
std::size_t PcmCapture::frames() const noexcept {
    return right.empty() ? left.size() :
           (left.size() == right.size() ? left.size() : 0);
}
bool PcmCapture::finite() const noexcept {
    return frames() == left.size() &&
           std::all_of(left.begin(), left.end(), [](float v) { return std::isfinite(v); }) &&
           std::all_of(right.begin(), right.end(), [](float v) { return std::isfinite(v); });
}
double PcmCapture::rms() const noexcept {
    if (!frames()) return 0;
    long double sum{};
    for (std::size_t i = 0; i < frames(); ++i)
        sum += static_cast<long double>(left[i]) * left[i] +
               (right.empty() ? 0.0L : static_cast<long double>(right[i]) * right[i]);
    return std::sqrt(static_cast<double>(sum / (channels() * frames())));
}
float PcmCapture::peak() const noexcept {
    float result{};
    for (float v : left) result = std::max(result, std::abs(v));
    for (float v : right) result = std::max(result, std::abs(v));
    return result;
}
double PcmCapture::channel_energy(bool use_right) const noexcept {
    double result{}; const auto &values = use_right ? right : left;
    for (float value : values) result += static_cast<double>(value) * value;
    return result;
}
double PcmCapture::channel_absolute_sum(bool use_right) const noexcept {
    double result{}; const auto &values = use_right ? right : left;
    for (float value : values) result += std::abs(value);
    return result;
}
std::optional<std::size_t> PcmCapture::first_non_silent(float threshold) const noexcept {
    for (std::size_t i = 0; i < frames(); ++i)
        if (std::abs(left[i]) > threshold ||
            (!right.empty() && std::abs(right[i]) > threshold)) return i;
    return std::nullopt;
}
bool PcmCapture::equals(const PcmCapture &other, float tolerance) const noexcept {
    if (!std::isfinite(tolerance) || tolerance < 0 || !finite() || !other.finite()) return false;
    if (left.size() != other.left.size() || right.size() != other.right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i)
        if (std::abs(left[i] - other.left[i]) > tolerance) return false;
    for (std::size_t i = 0; i < right.size(); ++i)
        if (std::abs(right[i] - other.right[i]) > tolerance) return false;
    return true;
}
bool PcmCapture::write_wav(const std::filesystem::path &path,
                           std::uint32_t rate, std::string &error) const {
    if (!rate || !frames() || !finite() || (channels() != 1 && channels() != 2)) {
        error = "invalid PCM capture for WAV artifact"; return false;
    }
    if (frames() > (std::numeric_limits<std::uint32_t>::max() - 36) /
                       (channels() * sizeof(float))) {
        error = "WAV artifact exceeds RIFF size limit"; return false;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) { error = "cannot create WAV artifact"; return false; }
    const auto channel_count = channels();
    const auto bytes = static_cast<std::uint32_t>(frames() * channel_count * sizeof(float));
    out.write("RIFF", 4); u32(out, 36 + bytes); out.write("WAVEfmt ", 8);
    u32(out, 16); u16(out, 3); u16(out, channel_count); u32(out, rate);
    u32(out, rate * channel_count * sizeof(float));
    u16(out, channel_count * sizeof(float)); u16(out, 32);
    out.write("data", 4); u32(out, bytes);
    for (std::size_t i = 0; i < frames(); ++i) {
        out.write(reinterpret_cast<const char *>(&left[i]), sizeof(float));
        if (channel_count == 2)
            out.write(reinterpret_cast<const char *>(&right[i]), sizeof(float));
    }
    error.clear(); return static_cast<bool>(out);
}

ApplicationFixture::ApplicationFixture() : ApplicationFixture(Configuration{}) {}
ApplicationFixture::ApplicationFixture(Configuration configuration)
    : configuration_(validated(std::move(configuration))),
      engine_(configuration_.sample_rate, configuration_.engine_block_size),
      samples_(engine_),
      timeline_([this](const Timeline &value, std::string &error) {
          return engine_.queue_timeline(value, error);
      }), application_(engine_, timeline_, samples_) {
    if (configuration_.root.empty()) {
        root_ = std::filesystem::temp_directory_path() /
                ("neurogenic-scenario-" + std::to_string(::getpid()) + "-" +
                 std::to_string(configuration_.seed) + "-" +
                 std::to_string(fixture_identity.fetch_add(1)));
        remove_root_ = true;
    } else root_ = configuration_.root;
    if (!std::filesystem::create_directories(root_) && !std::filesystem::is_directory(root_))
        throw std::runtime_error("cannot create scenario fixture root: " + root_.string());
    controller_ = std::make_unique<ControllerSession>(
        application_, reference_controller_v2_descriptor(),
        reference_controller_v2_profile(), "scenario-reference-v2", 256,
        [this] { return interaction_milliseconds_; });
    if (!controller_->valid()) throw std::runtime_error("scenario controller session is invalid");
    std::string gesture_error;
    if (!controller_->configure_gestures(reference_controller_v2_gestures(), gesture_error))
        throw std::runtime_error("scenario controller gestures are invalid: " + gesture_error);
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
    if (remaining > maximum_advance_frames)
        throw std::invalid_argument("single scenario advance exceeds ten minutes");
    PcmCapture result; result.sample_rate = configuration_.sample_rate;
    result.absolute_frame_origin = audio_frame_;
    result.left.reserve(remaining); result.right.reserve(remaining);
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
    if (duration.count() < 0) throw std::invalid_argument("scenario duration cannot be negative");
    const auto exact = static_cast<long double>(duration.count()) * configuration_.sample_rate /
                       1'000'000'000.0L + duration_frame_remainder_;
    const auto frames = static_cast<std::uint64_t>(std::floor(exact));
    duration_frame_remainder_ = exact - frames;
    return advance_frames(frames);
}
PcmCapture ApplicationFixture::advance_ticks(MusicalTick ticks) {
    if (ticks < 0) throw std::invalid_argument("scenario musical ticks cannot be negative");
    const auto state = application_.snapshot();
    const auto exact = static_cast<long double>(ticks) * configuration_.sample_rate * 60.0L /
                       (state.tempo_bpm * ticks_per_quarter) + tick_frame_remainder_;
    if (!std::isfinite(exact) || exact > maximum_advance_frames)
        throw std::invalid_argument("scenario musical advance exceeds bounded duration");
    const auto frames = static_cast<std::uint64_t>(std::floor(exact));
    tick_frame_remainder_ = exact - frames;
    return advance_frames(frames);
}
PcmCapture ApplicationFixture::advance_beats(double beats) {
    if (!std::isfinite(beats) || beats < 0 || beats > 1'000'000)
        throw std::invalid_argument("invalid beat advance");
    return advance_ticks(static_cast<MusicalTick>(std::llround(beats * ticks_per_quarter)));
}
PcmCapture ApplicationFixture::advance_bars(double bars) {
    if (!std::isfinite(bars) || bars < 0 || bars > 1'000'000)
        throw std::invalid_argument("invalid bar advance");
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
    if (!maximum) { diagnostic = "bounded wait cycle limit is zero: " + condition; return false; }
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
    if ((channels != 1 && channels != 2) || data.empty() || data.size() % channels ||
        !std::all_of(data.begin(), data.end(), [](float value) { return std::isfinite(value); })) {
        error = "invalid generated mono/stereo sample layout"; return false;
    }
    const std::filesystem::path relative{name};
    if (relative.empty() || relative.is_absolute() || relative.has_parent_path()) {
        error = "generated sample name must be one filename"; return false;
    }
    path = root_ / relative;
    PcmCapture pcm;
    const auto frames = data.size() / channels;
    pcm.left.resize(frames); if (channels == 2) pcm.right.resize(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        pcm.left[i] = data[i * channels];
        if (channels == 2) pcm.right[i] = data[i * channels + 1];
    }
    return pcm.write_wav(path, configuration_.sample_rate, error);
}
bool ApplicationFixture::generate_sample(std::string_view name, std::size_t frames,
    std::uint16_t channels, float frequency, std::filesystem::path &path,
    std::string &error) const {
    if (!frames || frames > maximum_advance_frames || (channels != 1 && channels != 2) ||
        !std::isfinite(frequency) || frequency < 0 || frequency > configuration_.sample_rate / 2.0F) {
        error = "invalid generated sample request"; return false;
    }
    std::vector<float> data(frames * channels);
    for (std::size_t frame = 0; frame < frames; ++frame)
        for (std::uint16_t channel = 0; channel < channels; ++channel)
            data[frame * channels + channel] = 0.4F * std::sin(
                6.283185307F * frequency * (channel == 0 ? 1.0F : 1.5F) *
                    frame / configuration_.sample_rate);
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
    std::atomic<std::uint64_t> pumped{};
    std::jthread audio([this, &pumped](std::stop_token stop) {
        std::vector<float> left(configuration_.engine_block_size), right(configuration_.engine_block_size);
        while (!stop.stop_requested()) {
            engine_.process(left, right);
            pumped.fetch_add(configuration_.engine_block_size, std::memory_order_relaxed);
            std::this_thread::yield();
        }
    });
    const auto accepted = command_accepted("project.open.v1", {{"path", path.string()}}, error);
    audio.request_stop(); audio.join();
    const auto synchronized = pumped.load(std::memory_order_relaxed);
    audio_frame_ += synchronized; synchronization_frames_ += synchronized;
    interaction_milliseconds_ = audio_frame_ * 1000 / configuration_.sample_rate;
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

void ScenarioContext::step(std::string description) {
    record({"step-" + std::to_string(steps.size() + 1), std::move(description)});
}
void ScenarioContext::record(ScenarioStepRecord value) { steps.push_back(std::move(value)); }
void ScenarioContext::observe(const ApplicationFixture &fixture,
    ScenarioInputBoundary boundary, std::string id, std::string description,
    std::map<std::string, std::string> arguments, std::string result) {
    const auto state = fixture.application().snapshot();
    callback_partitions = fixture.configuration().callback_partitions;
    virtual_frame = fixture.audio_frame();
    record({std::move(id), std::move(description), boundary, std::move(arguments),
            {{"revision", std::to_string(state.revision)},
             {"history_pending", state.history_pending ? "true" : "false"}},
            fixture.audio_frame(), fixture.interaction_milliseconds(),
            state.transport_tick, std::move(result)});
}
void ScenarioContext::require(bool condition, std::string assertion,
                              std::string expected, std::string observed) {
    if (condition) return;
    record({"assertion-" + std::to_string(steps.size() + 1), assertion,
            ScenarioInputBoundary::assertion, {{"expected", expected}},
            {{"observed", observed}}, virtual_frame, 0, {}, "failed"});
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
                << ",\"callback_partitions\":[";
            for (std::size_t i = 0; i < context.callback_partitions.size(); ++i)
                out << (i ? "," : "") << context.callback_partitions[i];
            out << "],\"failed_assertion\":\""
                << json_escape(failure.what()) << "\",\"steps\":[";
            for (std::size_t i = 0; i < context.steps.size(); ++i) {
                const auto &step = context.steps[i];
                out << (i ? ",{" : "{") << "\"id\":\"" << json_escape(step.id)
                    << "\",\"description\":\"" << json_escape(step.description)
                    << "\",\"input_boundary\":\"" << boundary_name(step.boundary)
                    << "\",\"arguments\":"; json_map(out, step.arguments);
                out << ",\"audio_frame\":" << step.audio_frame
                    << ",\"interaction_ms\":" << step.interaction_milliseconds;
                if (step.transport_tick) out << ",\"transport_tick\":" << *step.transport_tick;
                out << ",\"result\":\"" << json_escape(step.result)
                    << "\",\"observations\":"; json_map(out, step.observations); out << '}';
            }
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
