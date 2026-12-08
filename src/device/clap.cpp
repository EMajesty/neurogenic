#include "neurogenic/device/clap.hpp"

#include <clap/clap.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/ext/note-ports.h>
#include <clap/plugin-features.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <dlfcn.h>
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <thread>
#include <unordered_set>
#include <limits>
#include <unistd.h>

namespace neurogenic::clap {
namespace {

bool compatible(clap_version_t v) { return v.major == 1 && v.minor <= supported_minor; }

std::vector<std::filesystem::path> candidates(
    const std::vector<std::filesystem::path> &roots, const Limits &limits,
    bool &truncated) {
    std::vector<std::filesystem::path> found;
    std::size_t entries = 0;
    const auto root_count = std::min(roots.size(), limits.maximum_roots);
    if (roots.size() > root_count) truncated = true;
    for (std::size_t root_index = 0; root_index < root_count; ++root_index) {
        const auto &root = roots[root_index];
        if (root.empty() || !std::filesystem::is_directory(root)) continue;
        std::error_code ec;
        std::filesystem::recursive_directory_iterator it(
            root, std::filesystem::directory_options::skip_permission_denied, ec), end;
        for (; it != end; it.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            if (++entries > limits.maximum_entries) { truncated = true; break; }
            if (it.depth() > static_cast<int>(limits.maximum_depth)) { it.disable_recursion_pending(); continue; }
            if (found.size() >= limits.maximum_files) { truncated = true; break; }
            if (it->is_regular_file(ec) && it->path().extension() == ".clap") found.push_back(it->path());
        }
        if (found.size() >= limits.maximum_files || entries > limits.maximum_entries) { truncated = true; break; }
    }
    std::sort(found.begin(), found.end());
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}

bool parse_line(std::string line, const std::filesystem::path &path,
                PluginIdentity &result, std::string &error) {
    std::array<std::string, 6> fields;
    std::size_t start = 0;
    std::size_t field_count = 0;
    while (field_count < fields.size()) {
        const auto index = field_count++;
        auto &field = fields[index];
        const auto tab = line.find('\t', start);
        field = line.substr(start, tab == std::string::npos ? std::string::npos : tab - start);
        if (tab == std::string::npos) {
            start = line.size(); break;
        }
        start = tab + 1;
    }
    if (start != line.size() || line.find('\t', start) != std::string::npos) {
        error = "wrong scanner field count"; return false;
    }
    if (field_count != fields.size()) { error = "wrong scanner field count"; return false; }
    const auto has_control = [](const std::string &value) {
        return std::any_of(value.begin(), value.end(), [](unsigned char c) {
            return c < 0x20U || c == 0x7fU;
        });
    };
    if (std::any_of(fields.begin(), fields.end(), has_control)) {
        error = "control character in scanner metadata"; return false;
    }
    if (fields[0] != "CLAP1" || fields[1].empty() || fields[2].empty() || fields[4].empty() ||
        fields[1].size() > 512 || fields[2].size() > 512 || fields[3].size() > 512 || fields[4].size() > 128) {
        error = "malformed scanner metadata"; return false;
    }
    std::uint32_t version[3]{};
    std::size_t pos = 0;
    for (std::size_t component = 0; component != 3; ++component) {
        const auto end = fields[5].find('.', pos);
        if (component == 2 && end != std::string::npos) {
            error = "invalid CLAP version"; return false;
        }
        const auto token = fields[5].substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        if (token.empty()) { error = "invalid CLAP version"; return false; }
        auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), version[component]);
        if (ec != std::errc{} || ptr != token.data() + token.size()) { error = "invalid CLAP version"; return false; }
        if (end == std::string::npos) {
            if (component != 2) { error = "invalid CLAP version"; return false; }
            pos = fields[5].size();
        } else {
            pos = end + 1;
        }
    }
    if (pos != fields[5].size()) { error = "invalid CLAP version"; return false; }
    if (version[0] != 1 || version[1] > supported_minor) { error = "incompatible CLAP version"; return false; }
    result = {std::string(format_id), fields[1], path, fields[4],
               static_cast<std::uint32_t>(version[0]), static_cast<std::uint32_t>(version[1]),
               static_cast<std::uint32_t>(version[2]), fields[2], fields[3], false};
    return true;
}

std::string scan_one(const std::filesystem::path &scanner, const std::filesystem::path &plugin,
                     const Limits &limits, std::string &error) {
    int pipefd[2];
    if (pipe(pipefd) != 0) { error = "scanner pipe failed"; return {}; }
    const auto pid = fork();
    if (pid == -1) { close(pipefd[0]); close(pipefd[1]); error = "scanner fork failed"; return {}; }
    if (pid == 0) {
        dup2(pipefd[1], STDOUT_FILENO); close(pipefd[0]); close(pipefd[1]);
        execl(scanner.c_str(), scanner.c_str(), plugin.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    close(pipefd[1]);
    std::string output; output.reserve(limits.maximum_output_bytes);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(limits.timeout_ms);
    std::array<char, 1024> buffer{};
    bool eof = false;
    bool child_reaped = false;
    int status = 0;
    while (!eof || !child_reaped) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (remaining <= 0) { error = "scanner timeout"; break; }
        if (!eof) {
            pollfd p{pipefd[0], static_cast<short>(POLLIN | POLLHUP), 0};
            const auto polled = poll(&p, 1, static_cast<int>(remaining));
            if (polled < 0 && errno == EINTR) continue;
            if (polled < 0) { error = "scanner poll failed"; break; }
            if (polled == 0) { error = "scanner timeout"; break; }
            const auto count = read(pipefd[0], buffer.data(), buffer.size());
            if (count > 0) {
                if (output.size() + static_cast<std::size_t>(count) > limits.maximum_output_bytes) { error = "scanner output limit"; break; }
                output.append(buffer.data(), static_cast<std::size_t>(count));
            } else if (count == 0) eof = true;
            else if (errno != EINTR) { error = "scanner pipe read failed"; break; }
        }
        const auto waited = waitpid(pid, &status, WNOHANG);
        if (waited == pid) child_reaped = true;
        else if (waited < 0 && errno == EINTR) continue;
        else if (waited < 0) { error = "scanner wait failed"; break; }
        // Once stdout is closed there is no descriptor left to poll. Sleep
        // between nonblocking reap checks so an EOF-then-hang cannot spin.
        if (eof && !child_reaped)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    close(pipefd[0]);
    if (!child_reaped) {
        (void)kill(pid, SIGKILL);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    }
    if (!error.empty() || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        if (error.empty()) {
            if (WIFSIGNALED(status)) error = "scanner crashed";
            else if (WIFEXITED(status) && WEXITSTATUS(status) == 6)
                error = "scanner architecture mismatch or module load failure";
            else error = "scanner rejected plugin";
        }
        return {};
    }
    if (!output.empty() && output.back() == '\n') output.pop_back();
    return output;
}

} // namespace

DiscoveryResult discover(const std::vector<std::filesystem::path> &roots,
                         const std::filesystem::path &scanner,
                         const ScanAuthorization &authorization, const Limits &limits) {
    DiscoveryResult result;
    if (!authorization.explicitly_authorized) {
        result.diagnostics.push_back({{}, "scan-unauthorized", "explicit scan authorization required"});
        return result;
    }
    auto files = candidates(roots, limits, result.truncated);
    std::unordered_set<std::string> ambiguous_ids;
    const auto diagnostic = [&](const std::filesystem::path &path, std::string code,
                                std::string detail) {
        if (result.diagnostics.size() < limits.maximum_diagnostics)
            result.diagnostics.push_back({path, std::move(code), std::move(detail)});
        else result.truncated = true;
    };
    for (const auto &path : files) {
        std::string error; const auto output = scan_one(scanner, path, limits, error);
        if (!error.empty()) { diagnostic(path, "scan-failed", error); continue; }
        std::size_t start = 0;
        while (start < output.size()) {
            const auto end = output.find('\n', start);
            PluginIdentity identity; std::string parse_error;
            if (!parse_line(output.substr(start, end == std::string::npos ? std::string::npos : end - start), path, identity, parse_error)) {
                diagnostic(path, "invalid-metadata", parse_error);
            } else if (ambiguous_ids.contains(identity.descriptor_id)) {
                diagnostic(path, "ambiguous-id", identity.descriptor_id);
            } else if (std::none_of(result.plugins.begin(), result.plugins.end(), [&](const auto &p) { return p.descriptor_id == identity.descriptor_id; })) {
                result.plugins.push_back(std::move(identity));
            } else {
                const auto existing = std::find_if(result.plugins.begin(), result.plugins.end(),
                    [&](const auto &p) { return p.descriptor_id == identity.descriptor_id; });
                diagnostic(existing->binary, "ambiguous-id", identity.descriptor_id);
                diagnostic(path, "ambiguous-id", identity.descriptor_id);
                result.plugins.erase(existing);
                ambiguous_ids.insert(identity.descriptor_id);
            }
            if (end == std::string::npos) break;
            start = end + 1;
        }
    }
    std::sort(result.plugins.begin(), result.plugins.end(), [](const auto &a, const auto &b) { return a.descriptor_id < b.descriptor_id; });
    return result;
}

struct PreparedPlugin::Impl {
    static constexpr std::uint32_t request_capacity = 32;
    static constexpr std::uint32_t maximum_enqueue_attempts = 4;
    struct RequestSlot { std::atomic<std::uint32_t> sequence{0}; HostRequest value{}; };
    void *module{};
    const clap_plugin_entry_t *entry{};
    const clap_plugin_t *plugin{};
    bool initialized{};
    clap_host_t host{};
    DeviceInstanceState state;
    DevicePrepareSpecification spec;
    bool active{}, processing{};
    std::thread::id control_thread{std::this_thread::get_id()};
    bool unusable{};
    std::array<RequestSlot, request_capacity> requests{};
    std::atomic<std::uint32_t> request_write{};
    std::atomic<std::uint32_t> request_read{};
    std::atomic<std::uint32_t> rejected_events{};
    std::atomic<std::uint32_t> rejected_requests{};
    std::thread::id audio_thread{};
    static void enqueue(Impl *self, HostRequestType type) noexcept {
        auto position = self->request_write.load(std::memory_order_relaxed);
        for (std::uint32_t attempt = 0; attempt != maximum_enqueue_attempts; ++attempt) {
            auto &slot = self->requests[position % request_capacity];
            const auto sequence = slot.sequence.load(std::memory_order_acquire);
            const auto difference = static_cast<std::int32_t>(sequence - position);
            if (difference == 0) {
                if (self->request_write.compare_exchange_weak(position, position + 1,
                        std::memory_order_relaxed, std::memory_order_relaxed)) {
                    slot.value = {type, false};
                    slot.sequence.store(position + 1, std::memory_order_release);
                    return;
                }
            } else if (difference < 0) {
                self->rejected_requests.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            else position = self->request_write.load(std::memory_order_relaxed);
        }
        self->rejected_requests.fetch_add(1, std::memory_order_relaxed);
    }
    static void restart(const clap_host_t *host) noexcept {
        enqueue(static_cast<Impl *>(host->host_data), HostRequestType::restart);
    }
    static void process_request(const clap_host_t *host) noexcept {
        enqueue(static_cast<Impl *>(host->host_data), HostRequestType::process);
    }
    static void callback_request(const clap_host_t *host) noexcept {
        enqueue(static_cast<Impl *>(host->host_data), HostRequestType::callback);
    }
    static const void *extension(const clap_host_t *, const char *) noexcept { return nullptr; }
    static bool reject_output_event(const clap_output_events_t *list,
                                    const clap_event_header_t *event) noexcept {
        if (!event || event->size < sizeof(clap_event_header_t)) return false;
        auto *self = static_cast<Impl *>(const_cast<clap_output_events_t *>(list)->ctx);
        self->rejected_events.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    clap_output_events_t output_events{this, &Impl::reject_output_event};
    InstrumentTopology topology_{};
    std::vector<ParameterInfo> parameters_;
    union EventStorage { clap_event_note_t note; clap_event_param_value_t parameter; EventStorage() {} };
    std::array<EventStorage, 256> events{};
    std::uint32_t event_count{};
    static std::uint32_t event_size(const clap_input_events_t *list) noexcept {
        return static_cast<Impl *>(list->ctx)->event_count;
    }
    static const clap_event_header_t *event_get(const clap_input_events_t *list, std::uint32_t i) noexcept {
        auto *self = static_cast<Impl *>(list->ctx);
        return i < self->event_count ? &self->events[i].note.header : nullptr;
    }
    clap_input_events_t input_events{this, &Impl::event_size, &Impl::event_get};
    Impl() {
        for (std::uint32_t i = 0; i != request_capacity; ++i) requests[i].sequence.store(i, std::memory_order_relaxed);
    }
};

PreparedPlugin::PreparedPlugin() : impl_(std::make_unique<Impl>()) {}
PreparedPlugin::~PreparedPlugin() {
    // Audio ownership is explicit: the audio side must stop before the main
    // side can deactivate or destroy. Never stop from this (main) thread.
    // A live instance is never destroyed on the audio thread. If a caller
    // violates the quiescence contract, fail closed by retaining the opaque
    // implementation rather than terminating the host or destroying CLAP
    // state while its callback may still be executing.
    if (std::this_thread::get_id() != impl_->control_thread || impl_->processing) {
        (void)impl_.release();
        return;
    }
    deactivate();
    if (impl_->plugin) { impl_->plugin->destroy(impl_->plugin); impl_->plugin = nullptr; }
    if (impl_->entry && impl_->initialized) { impl_->entry->deinit(); impl_->initialized = false; }
    impl_->entry = nullptr;
    if (impl_->module) { dlclose(impl_->module); impl_->module = nullptr; }
}

bool PreparedPlugin::prepare(const DevicePrepareSpecification &, const DeviceInstanceState &, std::string &error) { error = "CLAP requires explicit identity and trust policy"; return false; }

bool PreparedPlugin::prepare_clap(const PluginIdentity &identity, const TrustPolicy &trust,
                                  const DevicePrepareSpecification &spec, const DeviceInstanceState &state,
                                  std::string &error) {
    if (std::this_thread::get_id() != impl_->control_thread || impl_->plugin || impl_->module) { error = "CLAP prepare is out of order or on the wrong thread"; return false; }
    if (!trust.explicitly_trusted || !trust.allow_in_process_dsp) { error = "CLAP in-process DSP requires explicit trust"; return false; }
    if (identity.clap_major != supported_major || identity.clap_minor > supported_minor ||
        spec.sample_rate == 0 || !std::isfinite(static_cast<double>(spec.sample_rate)) ||
        (spec.audio_inputs > 1) || spec.audio_outputs != 2 || spec.maximum_block_size == 0 ||
        spec.maximum_events == 0 || spec.maximum_events > 256) { error = "CLAP adapter requires bounded stereo configuration"; return false; }
    impl_->module = dlopen(identity.binary.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!impl_->module) { error = "unable to load trusted CLAP module"; return false; }
    const auto rollback = [&]() {
        if (impl_->plugin) { impl_->plugin->destroy(impl_->plugin); impl_->plugin = nullptr; }
        if (impl_->entry && impl_->initialized) { impl_->entry->deinit(); impl_->initialized = false; }
        impl_->entry = nullptr;
        if (impl_->module) { dlclose(impl_->module); impl_->module = nullptr; }
    };
    impl_->entry = static_cast<const clap_plugin_entry_t *>(dlsym(impl_->module, "clap_entry"));
    if (!impl_->entry || !compatible(impl_->entry->clap_version) || !impl_->entry->init(identity.binary.c_str())) { error = "CLAP entry initialization failed"; rollback(); return false; }
    impl_->initialized = true;
    const auto *factory = static_cast<const clap_plugin_factory_t *>(impl_->entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    impl_->host = {CLAP_VERSION, impl_.get(), "NEUROGENIC", "NEUROGENIC", "https://neurogenic.invalid", "0.1", &Impl::extension, &Impl::restart, &Impl::process_request, &Impl::callback_request};
    impl_->plugin = factory ? factory->create_plugin(factory, &impl_->host, identity.descriptor_id.c_str()) : nullptr;
    if (!impl_->plugin || !impl_->plugin->init(impl_->plugin)) {
        error = "CLAP plugin initialization failed";
        if (impl_->plugin) impl_->plugin->destroy(impl_->plugin);
        impl_->plugin = nullptr;
        rollback();
        return false;
    }
    const auto *ports = static_cast<const clap_plugin_audio_ports_t *>(
        impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_AUDIO_PORTS));
    clap_audio_port_info_t input_info{}, output_info{};
    const auto *features = impl_->plugin->desc ? impl_->plugin->desc->features : nullptr;
    bool instrument = false;
    if (features) for (auto f = features; *f; ++f) instrument = instrument || std::strcmp(*f, CLAP_PLUGIN_FEATURE_INSTRUMENT) == 0;
    if (instrument) {
        const auto *notes = static_cast<const clap_plugin_note_ports_t *>(
            impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_NOTE_PORTS));
        clap_note_port_info_t note_info{};
        if (!notes || notes->count(impl_->plugin, true) != 1 ||
            notes->count(impl_->plugin, false) != 0 ||
            !notes->get(impl_->plugin, 0, true, &note_info) ||
            (note_info.supported_dialects & CLAP_NOTE_DIALECT_CLAP) == 0 ||
            note_info.preferred_dialect != CLAP_NOTE_DIALECT_CLAP) {
            error = "CLAP instrument note port or dialect is unsupported";
            rollback(); return false;
        }
    }
    const auto input_count = ports ? ports->count(impl_->plugin, true) : 0U;
    const bool stereo = ports && input_count == spec.audio_inputs &&
                        ports->count(impl_->plugin, false) == 1 &&
                        ports->get(impl_->plugin, 0, false, &output_info) &&
                        output_info.channel_count == 2 &&
                        (output_info.flags & CLAP_AUDIO_PORT_IS_MAIN) != 0 &&
                        (instrument || input_count != 0) &&
                        (input_count == 0 || (ports->get(impl_->plugin, 0, true, &input_info) &&
                                              input_info.channel_count == 2 &&
                                              (input_info.flags & CLAP_AUDIO_PORT_IS_MAIN) != 0));
    if (!stereo) {
        error = "CLAP lifecycle preparation rejected unsupported audio ports";
        rollback(); return false;
    }
    impl_->topology_ = {instrument, static_cast<std::uint8_t>(input_count), 2};
    impl_->state = state; impl_->spec = spec;
    if (!discover_parameters(error)) { rollback(); return false; }
    // Apply authored values by stable CLAP ID before activation. This keeps
    // project restoration on the control thread and uses the plugin's normal
    // parameter contract rather than reaching into plugin state.
    if (const auto *params = static_cast<const clap_plugin_params_t *>(
            impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_PARAMS));
        params && params->flush) {
        for (const auto &value : state.parameter_values) {
            if (!value.id.value.starts_with("clap.param.")) continue;
            const auto text = value.id.value.substr(std::strlen("clap.param."));
            std::uint32_t id{};
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), id);
            if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) continue;
            const auto found = std::find_if(impl_->parameters_.begin(), impl_->parameters_.end(),
                [&](const auto &parameter) { return parameter.id == id; });
            if (found == impl_->parameters_.end() ||
                (found->flags & CLAP_PARAM_IS_READONLY) != 0) continue;
            impl_->event_count = 1;
            auto &event = impl_->events[0].parameter;
            event = {};
            event.header = {sizeof(clap_event_param_value_t), 0,
                            CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
            event.param_id = id;
            event.value = (found->flags & CLAP_PARAM_IS_STEPPED) != 0
                ? std::round(std::clamp(value.value, static_cast<float>(found->min_value),
                                        static_cast<float>(found->max_value)))
                : std::clamp(static_cast<double>(value.value), found->min_value,
                             found->max_value);
            params->flush(impl_->plugin, &impl_->input_events, &impl_->output_events);
            impl_->event_count = 0;
        }
    }
    if (!state.opaque.empty() && !restore_state(state, error)) { rollback(); return false; }
    if (!impl_->plugin->activate(impl_->plugin, spec.sample_rate, 1,
                                 spec.maximum_block_size)) {
        error = "CLAP activation failed"; rollback(); return false;
    }
    impl_->active = true;
    impl_->state = state;
    error.clear(); return true;
}

void PreparedPlugin::activate() noexcept {
    if (!impl_->plugin || !impl_->active || impl_->unusable) return;
    // PreparedDeviceGraph::activate() is callback-bound. The first callback
    // activation claims the audio owner; a control-thread activation is only
    // a lifecycle no-op and must not silently appoint the wrong owner.
    if (std::this_thread::get_id() != impl_->control_thread) {
        impl_->audio_thread = std::this_thread::get_id();
        std::string ignored;
        (void)start_processing(ignored);
    }
}
bool PreparedPlugin::start_processing(std::string &error) noexcept {
    const auto set_error = [&error](const char *message) noexcept {
        error.clear();
        // Audio error reporting must never allocate. Callers that need the
        // text reserve the bounded message before entering the audio phase.
        if (error.capacity() >= std::strlen(message)) error.append(message);
    };
    if (!impl_->plugin || !impl_->active || impl_->processing || impl_->unusable ||
        std::this_thread::get_id() != impl_->audio_thread) {
        set_error("CLAP start_processing is out of order"); return false;
    }
    if (!impl_->plugin->start_processing(impl_->plugin)) {
        set_error("CLAP start_processing failed"); return false;
    }
    impl_->processing = true; error.clear(); return true;
}

bool PreparedPlugin::discover_parameters(std::string &error) {
    if (!impl_->plugin || std::this_thread::get_id() != impl_->control_thread || impl_->active || impl_->processing || impl_->unusable) {
        error = "CLAP parameter discovery requires a prepared, inactive control-thread instance"; return false;
    }
    const auto *params = static_cast<const clap_plugin_params_t *>(
        impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_PARAMS));
    if (!params) { error.clear(); return true; }
    const auto count = params->count(impl_->plugin);
    if (count > DeviceInstanceState::maximum_parameters) { error = "CLAP parameter count exceeds bounded limit"; return false; }
    std::vector<ParameterInfo> discovered;
    discovered.reserve(count);
    std::unordered_set<std::uint32_t> ids;
    for (std::uint32_t i = 0; i != count; ++i) {
        clap_param_info_t info{};
        if (!params->get_info(impl_->plugin, i, &info) || !ids.insert(info.id).second || !std::isfinite(info.min_value) ||
            !std::isfinite(info.max_value) || !std::isfinite(info.default_value) ||
            !std::isfinite(info.max_value - info.min_value) ||
            info.min_value > info.max_value || info.default_value < info.min_value || info.default_value > info.max_value) {
            error = "CLAP parameter metadata is malformed or has a duplicate ID"; return false;
        }
        const auto bounded = [](const char *value, std::size_t limit) {
            if (!value) return false;
            for (std::size_t i = 0; i <= limit; ++i) if (value[i] == '\0') return true;
            return false;
        };
        if (!bounded(info.name, 255) || !bounded(info.module, 255)) { error = "CLAP parameter metadata is unbounded"; return false; }
        const bool stepped = (info.flags & CLAP_PARAM_IS_STEPPED) != 0;
        if (((info.flags & (CLAP_PARAM_IS_ENUM | CLAP_PARAM_IS_BYPASS)) != 0 && !stepped) ||
            (stepped && (std::trunc(info.min_value) != info.min_value || std::trunc(info.max_value) != info.max_value ||
                         std::trunc(info.default_value) != info.default_value))) {
            error = "CLAP stepped parameter metadata is malformed"; return false;
        }
        double value = info.default_value;
        if (params->get_value && (!params->get_value(impl_->plugin, info.id, &value) ||
                                  !std::isfinite(value) || value < info.min_value || value > info.max_value ||
                                  (stepped && std::trunc(value) != value))) {
            error = "CLAP parameter value is malformed"; return false;
        }
        discovered.push_back({info.id, info.flags, info.name, info.module,
                                      info.min_value, info.max_value, info.default_value, value});
    }
    // IDs were validated unique above, so an in-place sort is sufficient and
    // avoids libstdc++'s temporary buffer path in allocator-instrumented host
    // tests.
    std::sort(discovered.begin(), discovered.end(),
              [](const auto &a, const auto &b) { return a.id < b.id; });
    impl_->parameters_ = std::move(discovered);
    error.clear(); return true;
}

InstrumentTopology PreparedPlugin::topology() const noexcept { return impl_->topology_; }
std::span<const ParameterInfo> PreparedPlugin::parameters() const noexcept { return impl_->parameters_; }
double PreparedPlugin::normalized_to_plain(std::uint32_t index, double normalized) const noexcept {
    if (index >= impl_->parameters_.size()) return 0.0;
    const auto &p = impl_->parameters_[index];
    const auto range = p.max_value - p.min_value;
    if (!std::isfinite(range)) return p.default_value;
    return p.min_value + std::clamp(normalized, 0.0, 1.0) * range;
}
double PreparedPlugin::plain_to_normalized(std::uint32_t index, double plain) const noexcept {
    if (index >= impl_->parameters_.size()) return 0.0;
    const auto &p = impl_->parameters_[index];
    if (p.max_value == p.min_value) return 0.0;
    const auto range = p.max_value - p.min_value;
    if (!std::isfinite(range)) return 0.0;
    return std::clamp((plain - p.min_value) / range, 0.0, 1.0);
}

namespace {
struct StateWrite { std::array<std::uint8_t, DeviceInstanceState::maximum_opaque_bytes> bytes{}; std::size_t size{}; };
std::int64_t write_state(const clap_ostream_t *stream, const void *data, std::uint64_t size) {
    auto &out = *static_cast<StateWrite *>(stream->ctx);
    if (size > out.bytes.size() - out.size) return -1;
    std::memcpy(out.bytes.data() + out.size, data, static_cast<std::size_t>(size)); out.size += size; return static_cast<std::int64_t>(size);
}
struct StateRead { std::span<const std::uint8_t> bytes; std::size_t offset{}; };
std::int64_t read_state(const clap_istream_t *stream, void *data, std::uint64_t size) {
    auto &in = *static_cast<StateRead *>(stream->ctx);
    const auto amount = std::min<std::size_t>(static_cast<std::size_t>(size), in.bytes.size() - in.offset);
    if (!amount) return 0;
    std::memcpy(data, in.bytes.data() + in.offset, amount); in.offset += amount; return static_cast<std::int64_t>(amount);
}
}

bool PreparedPlugin::restore_state(const DeviceInstanceState &state, std::string &error) {
    if (!impl_->plugin || std::this_thread::get_id() != impl_->control_thread || impl_->active || impl_->processing || impl_->unusable) { error = "CLAP state restore requires an inactive control-thread instance"; return false; }
    if (state.opaque.size() > DeviceInstanceState::maximum_opaque_bytes) { error = "CLAP state exceeds bounded limit"; return false; }
    const auto *extension = static_cast<const clap_plugin_state_t *>(impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_STATE));
    if (!extension || !extension->load) { error = state.opaque.empty() ? "" : "CLAP plugin does not support state"; return state.opaque.empty(); }
    std::array<std::uint8_t, DeviceInstanceState::maximum_opaque_bytes> previous_bytes{};
    std::size_t previous_size{};
    if (extension->save) {
        StateWrite snapshot;
        const clap_ostream_t snapshot_stream{&snapshot, &write_state};
        if (!extension->save(impl_->plugin, &snapshot_stream)) {
            impl_->unusable = true;
            error = "CLAP state snapshot failed";
            return false;
        }
        previous_size = snapshot.size;
        std::copy_n(snapshot.bytes.begin(), previous_size, previous_bytes.begin());
    } else if (!impl_->state.opaque.empty()) {
        impl_->unusable = true;
        error = "CLAP state restore has no rollback snapshot";
        return false;
    }
    StateRead input{state.opaque};
    const clap_istream_t stream{&input, &read_state};
    if (!extension->load(impl_->plugin, &stream) || input.offset != state.opaque.size()) {
        StateRead rollback_input{{previous_bytes.data(), previous_size}};
        const clap_istream_t rollback_stream{&rollback_input, &read_state};
        if (!extension->load(impl_->plugin, &rollback_stream) || rollback_input.offset != previous_size) impl_->unusable = true;
        error = impl_->unusable ? "CLAP state restore failed and rollback failed" : "CLAP state restore failed";
        return false;
    }
    impl_->state.opaque = state.opaque;
    error.clear(); return true;
}
void PreparedPlugin::stop_processing() noexcept {
    if (impl_->plugin && impl_->processing && std::this_thread::get_id() == impl_->audio_thread) {
        impl_->plugin->stop_processing(impl_->plugin); impl_->processing = false;
    }
}
std::size_t PreparedPlugin::drain_host_requests(std::span<HostRequest> destination) noexcept {
    std::size_t count = 0;
    auto read = impl_->request_read.load(std::memory_order_relaxed);
    const auto write = impl_->request_write.load(std::memory_order_acquire);
    while (read != write && count < destination.size()) {
        auto &slot = impl_->requests[read % Impl::request_capacity];
        if (slot.sequence.load(std::memory_order_acquire) != read + 1) break;
        destination[count++] = slot.value;
        slot.sequence.store(read + Impl::request_capacity, std::memory_order_release);
        ++read;
    }
    impl_->request_read.store(read, std::memory_order_release);
    return count;
}
std::uint32_t PreparedPlugin::rejected_host_requests() const noexcept {
    return impl_->rejected_requests.load(std::memory_order_relaxed);
}
std::uint32_t PreparedPlugin::rejected_output_events() const noexcept {
    return impl_->rejected_events.load(std::memory_order_relaxed);
}
void PreparedPlugin::process(DeviceProcessContext &context) noexcept {
    const bool events_valid = std::all_of(context.events.begin(), context.events.end(),
        [&](const auto &event) { return event.frame_offset <= context.output_left.size(); });
    if (!impl_->plugin || !impl_->processing || context.sample_rate != impl_->spec.sample_rate ||
        context.output_left.size() == 0 || context.output_left.size() > impl_->spec.maximum_block_size ||
        context.output_right.size() != context.output_left.size() ||
        (impl_->topology_.audio_inputs == 1 && context.input_left.size() != context.output_left.size()) ||
        (impl_->topology_.audio_inputs == 1 && (context.input_left.size() != context.output_left.size() ||
                                                context.input_right.size() != context.output_left.size())) ||
        context.events.size() > impl_->spec.maximum_events || !events_valid) {
        std::fill(context.output_left.begin(), context.output_left.end(), 0.0F);
        std::fill(context.output_right.begin(), context.output_right.end(), 0.0F);
        return;
    }
    float *out_channels[2] = {context.output_left.data(), context.output_right.data()};
    float *in_channels[2] = {const_cast<float *>(context.input_left.data()), const_cast<float *>(context.input_right.data())};
    clap_audio_buffer_t input{in_channels, nullptr, 2, 0, 0}, output{out_channels, nullptr, 2, 0, 0};
    impl_->event_count = 0;
    std::array<std::uint32_t, 256> order{};
    const auto event_limit = std::min<std::size_t>(context.events.size(), impl_->spec.maximum_events);
    for (std::size_t i = 0; i < event_limit; ++i) {
        const auto value = static_cast<std::uint32_t>(i);
        auto insertion = i;
        while (insertion != 0 && context.events[order[insertion - 1]].frame_offset >
                                      context.events[value].frame_offset) {
            order[insertion] = order[insertion - 1];
            --insertion;
        }
        order[insertion] = value;
    }
    for (std::size_t ordered = 0; ordered < event_limit; ++ordered) {
        const auto &event = context.events[order[ordered]];
        if (impl_->event_count >= impl_->spec.maximum_events) break;
        auto &storage = impl_->events[impl_->event_count];
        if (event.type == DeviceEventType::note_on || event.type == DeviceEventType::note_off) {
            if (event.pitch > 127 || !std::isfinite(static_cast<double>(event.value)))
                continue;
            storage.note = {{sizeof(clap_event_note_t), event.frame_offset, 0,
                event.type == DeviceEventType::note_on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF,
                0}, -1, 0, 0, event.pitch, std::clamp(static_cast<double>(event.value), 0.0, 1.0)};
            ++impl_->event_count;
        } else if (event.type == DeviceEventType::parameter && event.runtime_parameter < impl_->parameters_.size() &&
                   (impl_->parameters_[event.runtime_parameter].flags & CLAP_PARAM_IS_READONLY) == 0 &&
                   std::isfinite(event.value)) {
            const auto &parameter = impl_->parameters_[event.runtime_parameter];
            auto plain = normalized_to_plain(event.runtime_parameter, std::clamp(static_cast<double>(event.value), 0.0, 1.0));
            if ((parameter.flags & CLAP_PARAM_IS_STEPPED) != 0) plain = std::trunc(plain);
            storage.parameter = {{sizeof(clap_event_param_value_t), event.frame_offset, 0, CLAP_EVENT_PARAM_VALUE, 0},
                parameter.id, nullptr, -1, -1, -1, -1,
                plain};
            ++impl_->event_count;
        }
    }
    const auto *input_event_list = &impl_->input_events;
    const clap_process_t process{-1, static_cast<std::uint32_t>(context.output_left.size()), nullptr, &input, &output,
                                 impl_->topology_.audio_inputs, 1, input_event_list, &impl_->output_events};
    if (impl_->plugin->process(impl_->plugin, &process) == CLAP_PROCESS_ERROR) { std::fill(context.output_left.begin(), context.output_left.end(), 0.0F); std::fill(context.output_right.begin(), context.output_right.end(), 0.0F); }
}
void PreparedPlugin::reset() noexcept {
    if (impl_->plugin && impl_->active && ((impl_->processing && std::this_thread::get_id() == impl_->audio_thread) ||
                                            (!impl_->processing && std::this_thread::get_id() == impl_->control_thread)))
        impl_->plugin->reset(impl_->plugin);
}
void PreparedPlugin::deactivate() noexcept {
    if (!impl_->plugin || std::this_thread::get_id() != impl_->control_thread) return;
    // stop_processing belongs to the audio owner and is deliberately not a
    // fallback here. Main-thread deactivation is valid only after that stop.
    if (impl_->processing) return;
    if (impl_->active) { impl_->plugin->deactivate(impl_->plugin); impl_->active = false; }
}
bool PreparedPlugin::capture_state(DeviceInstanceState &state, std::string &error) const {
    if (!impl_->plugin || std::this_thread::get_id() != impl_->control_thread || impl_->processing || impl_->unusable) { error = "CLAP state capture requires an inactive control-thread instance"; return false; }
    const auto *extension = static_cast<const clap_plugin_state_t *>(impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_STATE));
    auto next = impl_->state;
    if (extension && extension->save) {
        StateWrite output;
        const clap_ostream_t stream{&output, &write_state};
        if (!extension->save(impl_->plugin, &stream)) {
            error = "CLAP state save failed"; return false;
        }
        next.opaque.assign(output.bytes.begin(), output.bytes.begin() + output.size);
    }
    next.parameter_values.clear();
    next.parameter_values.reserve(impl_->parameters_.size());
    const auto *params = static_cast<const clap_plugin_params_t *>(
        impl_->plugin->get_extension(impl_->plugin, CLAP_EXT_PARAMS));
    for (const auto &parameter : impl_->parameters_) {
        double value = parameter.value;
        if (params && params->get_value &&
            (!params->get_value(impl_->plugin, parameter.id, &value) ||
             !std::isfinite(value) || value < parameter.min_value ||
             value > parameter.max_value)) {
            error = "CLAP parameter state capture failed";
            return false;
        }
        next.parameter_values.push_back(
            {{"clap.param." + std::to_string(parameter.id)},
             static_cast<float>(value)});
    }
    state = std::move(next); error.clear(); return true;
}
bool PreparedPlugin::ready() const noexcept { return impl_->plugin != nullptr && impl_->active && impl_->processing; }
std::unique_ptr<DeviceProcessor> PreparedPlugin::factory() { return std::make_unique<PreparedPlugin>(); }

std::unique_ptr<DeviceProcessor> prepare_device(
    const DeviceDescriptor &descriptor, const DevicePrepareSpecification &spec,
    const DeviceInstanceState &state, std::string &error) {
    auto plugin = std::make_unique<PreparedPlugin>();
    PluginIdentity identity;
    identity.format = std::string(format_id);
    identity.descriptor_id = descriptor.external_descriptor_id;
    identity.binary = descriptor.external_binary;
    identity.clap_major = supported_major;
    identity.clap_minor = supported_minor;
    identity.trusted = descriptor.external_trusted;
    TrustPolicy trust{descriptor.external_trusted, descriptor.external_trusted};
    // Effects have one stereo input; instruments have no input. The graph has
    // already selected the bounded topology from the registered descriptor.
    auto clap_spec = spec;
    if (descriptor.category == DeviceCategory::audio_effect)
        clap_spec.audio_inputs = 1;
    if (!plugin->prepare_clap(identity, trust, clap_spec, state, error)) return {};
    return plugin;
}

bool register_plugin(DeviceRegistry &registry, const PluginIdentity &identity,
                     const TrustPolicy &trust, std::string &error) {
    if (identity.format != format_id || identity.descriptor_id.empty() ||
        identity.binary.empty() || !identity.trusted ||
        !trust.explicitly_trusted || !trust.allow_in_process_dsp) {
        error = "CLAP registration requires an explicitly trusted identity";
        return false;
    }
    auto probe = std::make_unique<PreparedPlugin>();
    DevicePrepareSpecification probe_spec;
    probe_spec.maximum_block_size = 2048;
    probe_spec.audio_inputs = 0;
    DeviceInstanceState probe_state;
    probe_state.type.value = "clap.probe";
    if (!probe->prepare_clap(identity, trust, probe_spec, probe_state, error)) {
        probe = std::make_unique<PreparedPlugin>();
        probe_spec.audio_inputs = 1;
        if (!probe->prepare_clap(identity, trust, probe_spec, probe_state, error)) return false;
    }
    const auto topology = probe->topology();
    DeviceDescriptor descriptor;
    descriptor.type.value = "clap." + identity.descriptor_id;
    descriptor.display_name = identity.name.empty() ? identity.descriptor_id : identity.name;
    descriptor.vendor = identity.vendor.empty() ? "CLAP" : identity.vendor;
    descriptor.description = "Explicitly trusted CLAP device";
    descriptor.category = topology.instrument ? DeviceCategory::instrument : DeviceCategory::audio_effect;
    descriptor.backend = DeviceBackend::clap_reserved;
    descriptor.factory = DeviceFactoryBoundary::source_factory_reserved;
    descriptor.source_factory = &PreparedPlugin::factory;
    descriptor.preparation_factory = &prepare_device;
    descriptor.external_binary = identity.binary.string();
    descriptor.external_descriptor_id = identity.descriptor_id;
    descriptor.external_trusted = identity.trusted && trust.explicitly_trusted;
    descriptor.capabilities = DeviceCapability::audio_output | DeviceCapability::state;
    descriptor.ports = {static_cast<std::uint8_t>(topology.instrument ? 0 : 1),
                        static_cast<std::uint8_t>(topology.instrument ? 0 : 2), 2, 2,
                        topology.instrument, false};
    descriptor.state_supported = true;
    if (!topology.instrument) descriptor.capabilities = descriptor.capabilities | DeviceCapability::audio_input;
    else descriptor.capabilities = descriptor.capabilities | DeviceCapability::note_input;
    if (!probe->parameters().empty()) descriptor.capabilities = descriptor.capabilities | DeviceCapability::parameters;
    for (const auto &parameter : probe->parameters()) {
        DeviceParameterDescriptor mapped;
        mapped.id.value = "clap.param." + std::to_string(parameter.id);
        mapped.name = parameter.name;
        mapped.short_label = parameter.name;
        mapped.description = parameter.module;
        mapped.group = parameter.module.empty() ? "Parameters" : parameter.module;
        mapped.group_id = parameter.module.empty() ? "parameters" : parameter.module;
        mapped.page = mapped.group;
        mapped.page_id = mapped.group_id;
        mapped.minimum = static_cast<float>(parameter.min_value);
        mapped.maximum = static_cast<float>(parameter.max_value);
        mapped.default_value = static_cast<float>(parameter.default_value);
        mapped.step = (parameter.flags & CLAP_PARAM_IS_STEPPED) ? 1.0F :
                      (mapped.maximum - mapped.minimum) / 100.0F;
        mapped.kind = (parameter.flags & CLAP_PARAM_IS_ENUM)
            ? DeviceParameterKind::enumeration
            : ((parameter.flags & CLAP_PARAM_IS_STEPPED)
                   ? DeviceParameterKind::integer
                   : DeviceParameterKind::continuous);
        mapped.automatable = (parameter.flags & CLAP_PARAM_IS_AUTOMATABLE) != 0;
        mapped.read_only = (parameter.flags & CLAP_PARAM_IS_READONLY) != 0;
        if (mapped.read_only) mapped.automatable = false;
        mapped.preferred_order = static_cast<std::uint16_t>(
            std::min<std::size_t>(descriptor.parameters.size(),
                                  std::numeric_limits<std::uint16_t>::max()));
        descriptor.parameters.push_back(std::move(mapped));
    }
    return registry.register_device(std::move(descriptor), {}, error);
}

} // namespace neurogenic::clap
