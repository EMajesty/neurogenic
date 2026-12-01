#include "support/scenario_harness.hpp"
#include <iostream>
#include <stdexcept>

using namespace neurogenic;
using namespace neurogenic::testing;
int main() try {
    ApplicationFixture fixture;
    auto accepted = [&](std::string action, std::map<std::string, ApplicationValue> arguments = {}) {
        const auto result = fixture.command(std::move(action), std::move(arguments));
        if (!result.accepted) throw std::runtime_error(result.error);
    };
    accepted("project.new.v1", {{"name", std::string("Pressure")}});
    accepted("track.create.v1", {{"track_id", std::int64_t(1)}, {"name", std::string("Synth")},
        {"length", std::int64_t(ticks_per_quarter * 4)}, {"instrument_id", std::string(subtractive_instrument_id)},
        {"instance_id", std::int64_t(1)}});
    (void)fixture.advance_frames(128);
    accepted("track.select.v1", {{"track_id", std::int64_t(1)}});
    std::size_t admitted{};
    while (fixture.engine().trigger_synth(48, 0.5F, true, 1,
           {1, std::uint64_t(admitted + 1), 1})) ++admitted;
    if (!admitted) throw std::runtime_error("synth trigger queue could not be pressured");
    const auto rejected = fixture.command("instrument.note-on.v1", {{"note", std::int64_t(60)},
        {"velocity", 1.0}, {"instance_id", std::int64_t(1)}});
    if (rejected.accepted || rejected.error.find("queue is full") == std::string::npos)
        throw std::runtime_error("native synth note-on admission failure was not reported");
    (void)fixture.advance_frames(256);
    const auto retry = fixture.command("instrument.note-on.v1", {{"note", std::int64_t(60)},
        {"velocity", 1.0}, {"instance_id", std::int64_t(1)}});
    if (!retry.accepted) throw std::runtime_error("rejected note-on left phantom ownership: " + retry.error);
    accepted("instrument.note-off.v1", {{"note", std::int64_t(60)}, {"instance_id", std::int64_t(1)}});
    accepted("transport.panic.v1");
    (void)fixture.advance_frames(256);
    if (fixture.engine().synth_state().active_voices != 0)
        throw std::runtime_error("PANIC did not retire pressured synth ownership");
    std::cout << "neurogenic.input-ownership-pressure-tests.v1 admitted=" << admitted << '\n';
    return 0;
} catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
