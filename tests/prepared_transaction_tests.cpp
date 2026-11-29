#include "neurogenic/audio/engine.hpp"
#include <array>
#include <atomic>
#include <barrier>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

using namespace neurogenic;
namespace {
void require(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
Timeline timeline_fixture() {
    Timeline timeline;
    Track track;
    track.id = 11;
    track.instrument_id = std::string(subtractive_instrument_id);
    track.instrument_instance_id = 1;
    MusicalEvent event;
    event.id = 1;
    event.pitch = 60;
    event.duration = ticks_per_quarter;
    track.pattern.events.push_back(event);
    timeline.tracks.push_back(track);
    return timeline;
}
MixerConfiguration mixer_fixture(std::uint64_t revision, bool muted = false) {
    MixerConfiguration mixer;
    mixer.revision = revision;
    mixer.track_count = 1;
    mixer.tracks[0].track = 11;
    mixer.tracks[0].mute = muted;
    return mixer;
}
}

int main() {
    AudioEngine engine;
    engine.set_project_generation(3);
    auto timeline = timeline_fixture();
    auto mixer = mixer_fixture(7, true);
    ModulationConfiguration modulation;
    std::uint64_t transaction{};
    std::string error;
    require(engine.publish_prepared_transaction(
                timeline, mixer, modulation, 3, 0,
                VoiceTransitionPolicy::stop_outgoing, transaction, error),
            error);
    require(transaction != 0 &&
                engine.prepared_transaction_status(transaction).state ==
                    AudioEngine::PreparedPublicationStatus::State::queued,
            "prepared transaction was not observably queued");
    std::array<float, 64> left{}, right{};
    engine.process(left, right);
    require(engine.prepared_transaction_status(transaction).state ==
                AudioEngine::PreparedPublicationStatus::State::activated,
            "coordinated domains were not acknowledged at one callback boundary");
    require(engine.finalize_prepared_transaction(transaction) &&
                engine.mixer_state().configuration.revision == 7 &&
                engine.mixer_state().configuration.tracks[0].mute,
            "coordinated application-visible state was not adopted after acknowledgement");

    const auto active = engine.mixer_state().configuration;
    auto invalid_mixer = mixer;
    invalid_mixer.track_count = invalid_mixer.tracks.size() + 1;
    std::uint64_t rejected{};
    require(!engine.publish_prepared_transaction(
                timeline, invalid_mixer, modulation, 3, 0,
                VoiceTransitionPolicy::preserve, rejected, error) &&
                engine.mixer_state().configuration.revision == active.revision,
            "mixer preparation failure partially changed active state");
    auto invalid_modulation = modulation;
    invalid_modulation.route_count = invalid_modulation.routes.size() + 1;
    require(!engine.publish_prepared_transaction(
                timeline, mixer_fixture(8), invalid_modulation, 3, 0,
                VoiceTransitionPolicy::preserve, rejected, error) &&
                engine.mixer_state().configuration.revision == active.revision,
            "modulation preparation failure partially changed active state");
    auto invalid_timeline = timeline;
    invalid_timeline.tracks.push_back(invalid_timeline.tracks.front());
    require(!engine.publish_prepared_transaction(
                invalid_timeline, mixer_fixture(8), modulation, 3, 0,
                VoiceTransitionPolicy::preserve, rejected, error) &&
                engine.mixer_state().configuration.revision == active.revision,
            "timeline preparation failure partially changed active state");

    engine.reclaim_prepared_transactions();
    std::array<std::uint64_t, 4> queued{};
    std::size_t admitted{};
    while (admitted < queued.size() && engine.publish_prepared_transaction(
               timeline, mixer_fixture(10 + admitted), modulation, 3, 999999,
               VoiceTransitionPolicy::preserve, queued[admitted], error))
        ++admitted;
    require(admitted > 0, "prepared queue pressure fixture admitted nothing");
    require(!engine.publish_prepared_transaction(
                timeline, mixer_fixture(20), modulation, 3, 999999,
                VoiceTransitionPolicy::preserve, rejected, error),
            "prepared publication pressure was not bounded");
    engine.panic();
    engine.reclaim_prepared_transactions();
    for (std::size_t i = 0; i < admitted; ++i)
        require(engine.prepared_transaction_status(queued[i]).state ==
                    AudioEngine::PreparedPublicationStatus::State::queued,
                "cancel request was reclaimed before callback consumption");
    engine.process(left, right);
    for (std::size_t i = 0; i < admitted; ++i)
        require(engine.prepared_transaction_status(queued[i]).state ==
                    AudioEngine::PreparedPublicationStatus::State::cancelled,
                "panic did not cancel queued coordinated publication");
    engine.reclaim_prepared_transactions();
    engine.set_project_generation(4);
    require(engine.publish_prepared_transaction(
                timeline, mixer_fixture(30), modulation, 4, 0,
                VoiceTransitionPolicy::preserve, transaction, error),
            "retry after pressure relief failed: " + error);
    engine.process(left, right);
    require(engine.finalize_prepared_transaction(transaction) &&
                engine.mixer_state().configuration.revision == 30,
            "successful retry did not converge");

    // Terminal acknowledgements remain independently observable until their
    // owner consumes them, even while another transaction is admitted.
    std::array<std::uint64_t, 2> acknowledged{};
    for (std::size_t i = 0; i < acknowledged.size(); ++i) {
        require(engine.publish_prepared_transaction(
                    timeline, mixer_fixture(40 + i), modulation, 4, 0,
                    VoiceTransitionPolicy::preserve, acknowledged[i], error),
                error);
        engine.process(left, right);
    }
    require(engine.prepared_transaction_status(acknowledged[0]).state ==
                AudioEngine::PreparedPublicationStatus::State::activated &&
            engine.prepared_transaction_status(acknowledged[1]).state ==
                AudioEngine::PreparedPublicationStatus::State::activated,
            "delayed acknowledgements were lost or aliased");
    require(engine.finalize_prepared_transaction(acknowledged[0]) &&
                engine.finalize_prepared_transaction(acknowledged[1]),
            "independent acknowledgements were not consumable");

    require(engine.publish_prepared_transaction(
                timeline, mixer_fixture(50), modulation, 4, 0,
                VoiceTransitionPolicy::preserve, transaction, error), error);
    engine.set_project_generation(5);
    engine.process(left, right);
    require(engine.prepared_transaction_status(transaction).state ==
                AudioEngine::PreparedPublicationStatus::State::cancelled &&
            engine.mixer_state().configuration.revision != 50,
            "old-project transaction became active after replacement");
    engine.reclaim_prepared_transactions();

    // Ordinary domain publications queued before the callback are drained
    // first; the coordinated transaction is the final state at that boundary.
    require(engine.publish_mixer(mixer_fixture(60), error), error);
    require(engine.publish_prepared_transaction(
                timeline, mixer_fixture(61), modulation, 5, 0,
                VoiceTransitionPolicy::preserve, transaction, error), error);
    engine.process(left, right);
    require(engine.finalize_prepared_transaction(transaction) &&
                engine.mixer_state().configuration.revision == 61,
            "same-boundary ordinary publication overwrote its later coordinated transaction");
    // A publication admitted after activation is observed on the next block.
    require(engine.publish_mixer(mixer_fixture(62), error), error);
    engine.process(left, right);
    require(engine.mixer_state().configuration.revision == 62,
            "later ordinary publication did not supersede the activated transaction");

    // Exercise the actual SPSC producer/callback boundary. Cancellation and
    // activation are both valid outcomes, but every admitted identity must
    // reach one independently consumable terminal state without slot aliasing.
    std::barrier callback_start{2};
    std::barrier callback_complete{2};
    std::thread callback([&] {
        std::array<float, 17> callback_left{}, callback_right{};
        for (std::uint64_t iteration = 0; iteration < 64; ++iteration) {
            callback_start.arrive_and_wait();
            engine.process(callback_left, callback_right);
            callback_complete.arrive_and_wait();
        }
    });
    for (std::uint64_t iteration = 0; iteration < 64; ++iteration) {
        require(engine.publish_prepared_transaction(
                    timeline, mixer_fixture(100 + iteration), modulation, 5, 0,
                    VoiceTransitionPolicy::preserve, transaction, error),
                "concurrent admission failed: " + error);
        callback_start.arrive_and_wait();
        (void)engine.cancel_prepared_transaction(transaction);
        callback_complete.arrive_and_wait();
        auto status = engine.prepared_transaction_status(transaction);
        require(status.state ==
                    AudioEngine::PreparedPublicationStatus::State::activated ||
                status.state ==
                    AudioEngine::PreparedPublicationStatus::State::cancelled,
                "concurrent transaction did not reach a terminal state");
        if (status.state ==
            AudioEngine::PreparedPublicationStatus::State::activated)
            require(engine.finalize_prepared_transaction(transaction),
                    "concurrent acknowledgement was not consumable");
        else
            engine.reclaim_prepared_transactions();
    }
    callback.join();

    std::cout << "prepared transaction tests passed\n";
}
