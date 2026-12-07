#include <clap/clap.h>
#include <cstring>
#include <cstdlib>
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

static clap_plugin_descriptor_t descriptor{
    {1, FIXTURE_CLAP_MINOR, 0}, FIXTURE_ID, FIXTURE_NAME, "NEUROGENIC", "", "", "", FIXTURE_VERSION,
    "deterministic local fixture", nullptr};
static const clap_host_t *fixture_host{};

static bool init(const clap_plugin_t *) { return true; }
static void destroy(const clap_plugin_t *) {}
static bool activate(const clap_plugin_t *, double, uint32_t, uint32_t) { return true; }
static void deactivate(const clap_plugin_t *) {}
static bool start(const clap_plugin_t *) { return true; }
static void stop(const clap_plugin_t *) {}
static void reset(const clap_plugin_t *) {}
static void main_thread(const clap_plugin_t *) {}
static uint32_t audio_count(const clap_plugin_t *, bool) { return 1; }
static bool audio_get(const clap_plugin_t *, uint32_t index, bool, clap_audio_port_info_t *info) {
    if (index != 0 || !info) return false;
    std::memset(info, 0, sizeof(*info));
    info->channel_count = 2;
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    return true;
}
static const clap_plugin_audio_ports_t audio_ports{audio_count, audio_get};
static const void *extension(const clap_plugin_t *, const char *id) {
    return std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0 ? &audio_ports : nullptr;
}
static clap_process_status process(const clap_plugin_t *, const clap_process_t *p) {
    if (!p || p->audio_inputs_count != 1 || p->audio_outputs_count != 1 || !p->audio_inputs || !p->audio_outputs) return CLAP_PROCESS_ERROR;
    auto &in = p->audio_inputs[0]; auto &out = p->audio_outputs[0];
#if FIXTURE_MODE == 4
    clap_event_header_t event{sizeof(clap_event_header_t), 0, CLAP_EVENT_NOTE_ON, 0};
    if (!p->out_events || p->out_events->try_push(p->out_events, &event)) return CLAP_PROCESS_ERROR;
    fixture_host->request_restart(fixture_host);
    fixture_host->request_process(fixture_host);
    fixture_host->request_callback(fixture_host);
#endif
    for (uint32_t c = 0; c < 2; ++c) for (uint32_t i = 0; i < p->frames_count; ++i)
        out.data32[c][i] = in.data32[c][i] * 0.5F;
    return CLAP_PROCESS_CONTINUE;
}

static clap_plugin_t plugin{
    &descriptor, nullptr, init, destroy, activate, deactivate, start, stop, reset,
    process, extension, main_thread};

static const clap_plugin_t *create(const clap_plugin_factory_t *, const clap_host_t *host, const char *id) {
    fixture_host = host;
    return std::strcmp(id, FIXTURE_ID) == 0 ? &plugin : nullptr;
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
