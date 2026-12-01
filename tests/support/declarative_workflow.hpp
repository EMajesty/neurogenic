#pragma once

#include "scenario_harness.hpp"
#include <chrono>
#include <filesystem>
#include <optional>

namespace neurogenic::testing {

inline constexpr std::string_view workflow_schema_v1 = "neurogenic.workflow.v1";

struct WorkflowBounds {
    std::size_t maximum_file_bytes{256 * 1024};
    std::size_t maximum_nesting{16};
    std::size_t maximum_steps{1024};
    std::uint64_t maximum_advance_frames{48'000ULL * 60 * 10};
    std::size_t maximum_generated_frames{48'000 * 60};
    std::size_t maximum_capture_frames{48'000 * 60};
    std::uint64_t maximum_total_audio_frames{48'000ULL * 60 * 20};
    std::uint64_t maximum_generated_asset_bytes{64ULL * 1024 * 1024};
    std::uint64_t maximum_retained_pcm_bytes{64ULL * 1024 * 1024};
    std::uint64_t maximum_control_cycles{100'000};
    std::uint64_t maximum_synchronization_cycles{100'000};
    std::uint64_t maximum_trace_bytes{16ULL * 1024 * 1024};
    std::uint64_t maximum_artifact_bytes{16ULL * 1024 * 1024};
    std::chrono::milliseconds maximum_execution_time{60'000};
};

struct WorkflowStep {
    std::string id;
    std::string operation;
    std::map<std::string, ApplicationValue> arguments;
};

struct DeclarativeWorkflow {
    std::filesystem::path source;
    std::string identity, name, description, group;
    std::uint64_t seed{1};
    ApplicationFixture::Configuration fixture;
    std::optional<std::string> controller_personality;
    std::map<std::string, MidiPortId> midi_endpoints;
    std::vector<std::string> expected_unsupported;
    bool failure_audio_artifact{};
    WorkflowBounds bounds;
    std::vector<WorkflowStep> steps;
};

struct WorkflowDiagnostic {
    std::filesystem::path file;
    std::optional<std::size_t> step;
    std::string path, reason;
    [[nodiscard]] std::string message() const;
};

struct WorkflowRunResult {
    std::string identity;
    bool passed{};
    std::size_t operations{}, assertions{};
    std::string diagnostic;
    std::filesystem::path artifact;
};

bool load_workflow(const std::filesystem::path &, DeclarativeWorkflow &,
                   WorkflowDiagnostic &, WorkflowBounds = {});
std::vector<std::filesystem::path> discover_workflows(
    const std::filesystem::path &, std::string &error);
WorkflowRunResult run_workflow(const DeclarativeWorkflow &,
    const std::filesystem::path &output_directory,
    std::optional<std::uint64_t> seed_override = {},
    std::optional<std::vector<std::size_t>> partition_override = {});

} // namespace neurogenic::testing
