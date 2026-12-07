#pragma once

#include "neurogenic/device/lifecycle.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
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

// A prepared, in-process CLAP instance. Loading and all lifecycle calls before
// activate happen on the control thread. process() is callback-only after
// successful preparation and owns no resources.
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
    void stop_processing() noexcept;
    std::size_t drain_host_requests(std::span<HostRequest> destination) noexcept;
    [[nodiscard]] std::uint32_t rejected_output_events() const noexcept;
    void process(DeviceProcessContext &) noexcept override;
    void reset() noexcept override;
    void deactivate() noexcept override;
    bool capture_state(DeviceInstanceState &, std::string &) const override;
    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] static std::unique_ptr<DeviceProcessor> factory();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace neurogenic::clap
