#include <clap/clap.h>
#include <clap/ext/note-ports.h>
#include <cstring>
#include <thread>
#include <cstdlib>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unistd.h>

#ifndef FIXTURE_ID
#define FIXTURE_ID "org.neurogenic.fixture.gain"
#endif
#ifndef FIXTURE_NAME
#define FIXTURE_NAME "Neurogenic Fixture Gain"
#endif
#ifndef FIXTURE_VERSION
#define FIXTURE_VERSION "1.0.0"
#endif
#ifndef FIXTURE_MODE
#define FIXTURE_MODE 0
#endif
#ifndef FIXTURE_CLAP_MINOR
#define FIXTURE_CLAP_MINOR 2
#endif

static const char *features[] = {
#if FIXTURE_MODE == 5
    CLAP_PLUGIN_FEATURE_INSTRUMENT,
#else
    CLAP_PLUGIN_FEATURE_AUDIO_EFFECT,
#endif
    nullptr};
static clap_plugin_descriptor_t descriptor{
    {1, FIXTURE_CLAP_MINOR, 0}, FIXTURE_ID, FIXTURE_NAME, "NEUROGENIC", "", "", "", FIXTURE_VERSION,
    "deterministic local fixture", features};
struct FixtureInstance {
    clap_plugin_t plugin{};
    const clap_host_t *host{};
    double parameter{0.0};
    bool note_active{};
    double phase{};
    bool requests_sent{};
};
static FixtureInstance *instance(const clap_plugin_t *plugin) {
    return static_cast<FixtureInstance *>(plugin->plugin_data);
}
// The fixture is exercised from a host test thread after the lifecycle owner
// has been claimed. Keep its tiny test-only state independent of the caller
// thread so the host can probe wrong-thread lifecycle calls without entering
// the plugin with a null fixture instance.
static FixtureInstance *processing_instance{};

static bool init(const clap_plugin_t *) { return true; }
static void destroy(const clap_plugin_t *plugin) { delete instance(plugin); }
static bool activate(const clap_plugin_t *, double, uint32_t, uint32_t) { return true; }
static void deactivate(const clap_plugin_t *) {}
static bool start(const clap_plugin_t *plugin) { processing_instance = instance(plugin); return true; }
static void stop(const clap_plugin_t *) { processing_instance = nullptr; }
static void reset(const clap_plugin_t *) {}
static void main_thread(const clap_plugin_t *) {}
static uint32_t audio_count(const clap_plugin_t *, bool input) {
#if FIXTURE_MODE == 5
    return input ? 0 : 1;
#else
    return 1;
#endif
}
static bool audio_get(const clap_plugin_t *, uint32_t index, bool, clap_audio_port_info_t *info) {
    if (index != 0 || !info) return false;
    std::memset(info, 0, sizeof(*info));
    info->channel_count = 2;
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    return true;
}
static const clap_plugin_audio_ports_t audio_ports{audio_count, audio_get};
#if FIXTURE_MODE == 5
static uint32_t note_count(const clap_plugin_t *, bool input) { return input ? 1 : 0; }
static bool note_get(const clap_plugin_t *, uint32_t index, bool input,
                     clap_note_port_info_t *info) {
    if (!input || index != 0 || !info) return false;
    std::memset(info, 0, sizeof(*info));
    info->id = 1;
    info->supported_dialects = CLAP_NOTE_DIALECT_CLAP;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    std::strncpy(info->name, "Main", sizeof(info->name) - 1);
    return true;
}
static const clap_plugin_note_ports_t note_ports{note_count, note_get};
#endif
static uint32_t parameter_count(const clap_plugin_t *) { return 1; }
static bool parameter_info(const clap_plugin_t *, uint32_t index, clap_param_info_t *info) {
    if (index != 0 || !info) return false;
    std::memset(info, 0, sizeof(*info)); info->id = 42; info->flags = CLAP_PARAM_IS_AUTOMATABLE;
    std::strncpy(info->name, "Gain", sizeof(info->name) - 1); std::strncpy(info->module, "Fixture", sizeof(info->module) - 1);
    info->min_value = -1.0; info->max_value = 1.0; info->default_value = 0.0; return true;
}
static bool parameter_value(const clap_plugin_t *plugin, clap_id id, double *value) { if (id != 42 || !value) return false; *value = instance(plugin)->parameter; return true; }
static void parameter_flush(const clap_plugin_t *plugin, const clap_input_events_t *in, const clap_output_events_t *) {
    if (!in) return;
    for (uint32_t i = 0; i < in->size(in); ++i) { const auto *header = in->get(in, i); if (header && header->type == CLAP_EVENT_PARAM_VALUE) instance(plugin)->parameter = reinterpret_cast<const clap_event_param_value_t *>(header)->value; }
}
static const clap_plugin_params_t params{parameter_count, parameter_info, parameter_value, nullptr, nullptr, parameter_flush};
static int64_t save_state(const clap_plugin_t *plugin, const clap_ostream_t *stream) {
    return stream && stream->write ? stream->write(stream, &instance(plugin)->parameter, sizeof(instance(plugin)->parameter)) == sizeof(instance(plugin)->parameter) : false;
}
static bool load_state(const clap_plugin_t *plugin, const clap_istream_t *stream) {
    double value{}; if (!stream || !stream->read || stream->read(stream, &value, sizeof(value)) != sizeof(value) || !std::isfinite(value) || value < -1.0 || value > 1.0) return false; instance(plugin)->parameter = value; return true;
}
static const clap_plugin_state_t state{[](const clap_plugin_t *p, const clap_ostream_t *s) -> bool { return save_state(p, s) != 0; }, load_state};
static const void *extension(const clap_plugin_t *, const char *id) {
    if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) return &audio_ports;
    if (std::strcmp(id, CLAP_EXT_PARAMS) == 0) return &params;
    if (std::strcmp(id, CLAP_EXT_STATE) == 0) return &state;
#if FIXTURE_MODE == 5
    if (std::strcmp(id, CLAP_EXT_NOTE_PORTS) == 0) return &note_ports;
#endif
    return nullptr;
}
static clap_process_status process(const clap_plugin_t *, const clap_process_t *p) {
    if (!p || p->audio_inputs_count > 1 || p->audio_outputs_count != 1 || !p->audio_outputs) return CLAP_PROCESS_ERROR;
#if FIXTURE_MODE != 5
    if (p->audio_inputs_count != 1 || !p->audio_inputs) return CLAP_PROCESS_ERROR;
    auto &in = p->audio_inputs[0];
#endif
    auto &out = p->audio_outputs[0];
#if FIXTURE_MODE == 4
    if (!processing_instance->requests_sent) {
        processing_instance->requests_sent = true;
        clap_event_header_t event{sizeof(clap_event_header_t), 0, CLAP_EVENT_NOTE_ON, 0};
        if (!p->out_events || p->out_events->try_push(p->out_events, &event)) return CLAP_PROCESS_ERROR;
        auto *host = processing_instance->host;
        host->request_restart(host);
        host->request_process(host);
        host->request_callback(host);
        std::array<std::thread, 33> request_threads;
        for (std::size_t i = 0; i != 11; ++i) {
            request_threads[i] = std::thread([host] { host->request_restart(host); });
            request_threads[11 + i] = std::thread([host] { host->request_process(host); });
            request_threads[22 + i] = std::thread([host] { host->request_callback(host); });
        }
        for (auto &request_thread : request_threads) request_thread.join();
    }
#endif
#if FIXTURE_MODE == 5
    uint32_t event_index = 0;
    for (uint32_t i = 0; i < p->frames_count; ++i) {
        while (p->in_events && event_index < p->in_events->size(p->in_events)) {
            const auto *header = p->in_events->get(p->in_events, event_index);
            if (!header || header->time > i) break;
            if (header->type == CLAP_EVENT_NOTE_ON) processing_instance->note_active = true;
            if (header->type == CLAP_EVENT_NOTE_OFF) processing_instance->note_active = false;
            if (header->type == CLAP_EVENT_PARAM_VALUE)
                processing_instance->parameter = reinterpret_cast<const clap_event_param_value_t *>(header)->value;
            ++event_index;
        }
        const auto sample = processing_instance->note_active ? static_cast<float>(std::sin(processing_instance->phase) * (0.5 + 0.5 * processing_instance->parameter)) : 0.0F;
        processing_instance->phase += 0.1;
        out.data32[0][i] = out.data32[1][i] = sample;
    }
#else
    uint32_t event_index = 0;
    for (uint32_t i = 0; i < p->frames_count; ++i) {
        while (p->in_events && event_index < p->in_events->size(p->in_events)) {
            const auto *header = p->in_events->get(p->in_events, event_index);
            if (!header || header->time > i) break;
            if (header->type == CLAP_EVENT_PARAM_VALUE)
                processing_instance->parameter = reinterpret_cast<const clap_event_param_value_t *>(header)->value;
            ++event_index;
        }
        const auto gain = 0.5F + 0.5F * static_cast<float>(processing_instance->parameter);
        out.data32[0][i] = in.data32[0][i] * gain;
        out.data32[1][i] = in.data32[1][i] * gain;
    }
#endif
    return CLAP_PROCESS_CONTINUE;
}

static const clap_plugin_t *create(const clap_plugin_factory_t *, const clap_host_t *host, const char *id) {
    if (std::strcmp(id, FIXTURE_ID) != 0) return nullptr;
    auto *created = new FixtureInstance;
    created->plugin = {&descriptor, created, init, destroy, activate, deactivate, start, stop, reset,
                       process, extension, main_thread};
    created->host = host;
    return &created->plugin;
}
static uint32_t count(const clap_plugin_factory_t *) { return 1; }
static const clap_plugin_descriptor_t *describe(const clap_plugin_factory_t *, uint32_t i) { return i == 0 ? &descriptor : nullptr; }
static const clap_plugin_factory_t factory{count, describe, create};

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry{
    CLAP_VERSION,
#if FIXTURE_MODE == 1
    [](const char *) -> bool { std::abort(); },
#elif FIXTURE_MODE == 2
    [](const char *) -> bool { for (;;) {} },
#elif FIXTURE_MODE == 3
    [](const char *) -> bool { close(STDOUT_FILENO); for (;;) {} },
#else
    [](const char *) -> bool { return true; },
#endif
    []() {}, [](const char *id) -> const void * { return std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) == 0 ? &factory : nullptr; }};
