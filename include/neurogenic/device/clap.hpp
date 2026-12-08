#pragma once

#include "neurogenic/device/lifecycle.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace neurogenic::clap {

inline constexpr std::string_view format_id = "clap";
inline constexpr std::uint32_t supported_major = 1;
inline constexpr std::uint32_t supported_minor = 2;

struct Limits {
    std::size_t maximum_depth{8};
    std::size_t maximum_files{256};
    std::size_t maximum_roots{32};
    std::size_t maximum_entries{4096};
    std::size_t maximum_output_bytes{16 * 1024};
    std::size_t maximum_diagnostics{256};
    std::uint32_t timeout_ms{500};
};

struct Diagnostic {
    std::filesystem::path path;
    std::string code;
    std::string detail;
};

struct PluginIdentity {
    std::string format{format_id};
    std::string descriptor_id;
    std::filesystem::path binary;
    std::string binary_version;
    std::uint32_t clap_major{};
    std::uint32_t clap_minor{};
    std::uint32_t clap_revision{};
    std::string name;
    std::string vendor;
    bool trusted{};
};

struct DiscoveryResult {
    std::vector<PluginIdentity> plugins;
    std::vector<Diagnostic> diagnostics;
    bool truncated{};
};

struct ScanAuthorization {
    // Scanning calls untrusted plugin entry points in a separate process.
    // Callers must make that policy decision explicitly.
    bool explicitly_authorized{};
};

// Only explicitly supplied directories are searched. This function never loads
// a plugin; it invokes the separately bounded scanner process for each file.
DiscoveryResult discover(const std::vector<std::filesystem::path> &roots,
                         const std::filesystem::path &scanner,
                         const ScanAuthorization &authorization,
                         const Limits &limits = {});

enum class HostRequestType : std::uint8_t { restart, process, callback };
struct HostRequest {
    HostRequestType type{};
    bool supported{};
};

struct TrustPolicy {
    bool allow_in_process_dsp{};
    bool explicitly_trusted{};
};

[[nodiscard]] std::unique_ptr<DeviceProcessor> prepare_device(
    const DeviceDescriptor &, const DevicePrepareSpecification &,
    const DeviceInstanceState &, std::string &);
[[nodiscard]] bool register_plugin(DeviceRegistry &, const PluginIdentity &,
                                    const TrustPolicy &, std::string &);

struct ParameterInfo {
    std::uint32_t id{};
    std::uint32_t flags{};
    std::string name;
    std::string module;
    double min_value{};
    double max_value{};
    double default_value{};
    double value{};
};

struct InstrumentTopology {
    bool instrument{};
    // The adapter deliberately supports only one main stereo output and, for
    // effects, one main stereo input. Instruments may have no audio input.
    std::uint8_t audio_inputs{};
    std::uint8_t audio_outputs{2};
};

// A prepared, in-process CLAP instance. The object is created, prepared,
// activated, discovered, state-captured/restored, deactivated and destroyed
// by one control thread. The callback-side activate() claims the audio thread;
// start_processing(), stop_processing(), reset() and process() then belong to
// that thread. start_processing() from any other thread is rejected and
// stop_processing from another thread is deliberately a no-op. The owner must
// stop processing on the audio thread before deactivation or destruction.
// process() is callback-only after successful preparation and owns no
// resources.
class PreparedPlugin final : public DeviceProcessor {
  public:
    PreparedPlugin();
    ~PreparedPlugin() override;
    PreparedPlugin(const PreparedPlugin &) = delete;
    PreparedPlugin &operator=(const PreparedPlugin &) = delete;

    bool prepare(const DevicePrepareSpecification &, const DeviceInstanceState &,
                 std::string &) override;
    bool prepare_clap(const PluginIdentity &, const TrustPolicy &,
                      const DevicePrepareSpecification &,
                      const DeviceInstanceState &, std::string &);
    void activate() noexcept override;
    // CLAP start/stop are audio-thread operations. The generic lifecycle keeps
    // these explicit so adapters do not accidentally perform them on prepare.
    bool start_processing(std::string &error) noexcept;
    void stop_processing() noexcept override;
    [[nodiscard]] InstrumentTopology topology() const noexcept;
    [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept;
    bool discover_parameters(std::string &error);
    [[nodiscard]] double normalized_to_plain(std::uint32_t parameter_index,
                                              double normalized) const noexcept;
    [[nodiscard]] double plain_to_normalized(std::uint32_t parameter_index,
                                              double plain) const noexcept;
    std::size_t drain_host_requests(std::span<HostRequest> destination) noexcept;
    [[nodiscard]] std::uint32_t rejected_host_requests() const noexcept;
    [[nodiscard]] std::uint32_t rejected_output_events() const noexcept;
    void process(DeviceProcessContext &) noexcept override;
    void reset() noexcept override;
    void deactivate() noexcept override;
    bool capture_state(DeviceInstanceState &, std::string &) const override;
    bool restore_state(const DeviceInstanceState &, std::string &);
    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] static std::unique_ptr<DeviceProcessor> factory();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace neurogenic::clap
