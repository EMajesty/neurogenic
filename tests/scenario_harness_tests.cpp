#include "support/scenario_harness.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace neurogenic::testing;
namespace {
void require(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}
template <class Function> void rejected(Function function, const char *message) {
    try { function(); } catch (const std::invalid_argument &) { return; }
    throw std::runtime_error(message);
}
std::string read(const std::filesystem::path &path) {
    std::ifstream input(path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
}
int main() try {
    rejected([] { ApplicationFixture fixture({.sample_rate = 0}); },
             "zero sample rate accepted");
    rejected([] { ApplicationFixture fixture({.engine_block_size = 0}); },
             "zero block accepted");
    rejected([] { ApplicationFixture fixture({.callback_partitions = {64, 0}}); },
             "zero callback partition accepted");
    ApplicationFixture fixture({.callback_partitions = {31, 7}, .seed = 77});
    rejected([&] { (void)fixture.advance_frames(48'000ULL * 60ULL * 10ULL + 1); },
             "unbounded frame advance accepted");
    rejected([&] { (void)fixture.advance_duration(std::chrono::nanoseconds(-1)); },
             "negative duration accepted");
    rejected([&] { (void)fixture.advance_beats(std::numeric_limits<double>::quiet_NaN()); },
             "non-finite beat advance accepted");

    PcmCapture mono{{1.0F, -2.0F}, {}};
    require(mono.channels() == 1 && mono.frames() == 2, "mono layout lost");
    require(mono.channel_energy(false) == 5.0, "channel energy is not sum of squares");
    require(mono.channel_absolute_sum(false) == 3.0, "absolute sum is incorrect");
    require(!mono.equals(mono, -1.0F), "negative equality tolerance accepted");
    auto invalid = mono; invalid.left[0] = std::numeric_limits<float>::quiet_NaN();
    require(!invalid.equals(invalid, 0), "non-finite PCM compared equal");
    PcmCapture malformed{{1.0F}, {1.0F, 2.0F}};
    require(!malformed.finite(), "inconsistent channel lengths accepted");

    const auto artifacts = fixture.root() / "artifact-test";
    ScenarioRegistry registry;
    registry.add({"unusual-name", "test", [](ScenarioContext &context) {
        context.callback_partitions = {31, 7};
        context.record({"quoted\nstep", "tab\tand quote \"", ScenarioInputBoundary::midi_bytes,
                        {{"bytes", "00\nff"}}, {{"state", "bad\rvalue"}},
                        123, 4, 9, "rejected"});
        context.require(false, "deliberate\nfailure", "expected\tvalue", "observed\"value");
    }});
    require(registry.run("unusual-name", false, 9, artifacts, false) == 1,
            "deliberate failure did not fail");
    const auto json = read(artifacts / "unusual-name.failure.json");
    require(json.find("\"callback_partitions\":[31,7]") != std::string::npos,
            "artifact omitted actual callback partitions");
    require(json.find("quoted\\nstep") != std::string::npos &&
            json.find("expected\\tvalue") != std::string::npos,
            "artifact JSON control escaping is incorrect");
    require(json.find("\"input_boundary\":\"midi-bytes\"") != std::string::npos,
            "artifact omitted structured input boundary");
    std::cout << "neurogenic.scenario-harness-tests.v1 passed=16\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << "scenario harness test failure: " << error.what() << '\n';
    return 1;
}
