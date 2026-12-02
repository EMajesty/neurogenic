#include "support/declarative_workflow.hpp"
#include <chrono>
#include <fstream>
#include <iostream>

using namespace neurogenic::testing;
namespace {
struct Suite {
    std::size_t passed{};
    void require(bool value, std::string_view message) {
        if (!value) throw std::runtime_error(std::string(message)); ++passed;
    }
};
std::filesystem::path write(const std::filesystem::path &root, std::string name,
                            std::string_view body) {
    const auto path = root / std::move(name); std::ofstream out(path); out << body; return path;
}
constexpr std::string_view valid = R"({
  "schema":"neurogenic.workflow.v1","id":"test.valid","name":"Valid",
  "group":"declarative-commit","seed":7,
  "fixture":{"sample_rate":48000,"engine_block_size":64,"callback_partitions":[31,7,64]},
  "steps":[
    {"id":"new","op":"application.command","action":"project.new.v1","name":"Declarative"},
    {"id":"advance","op":"audio.advance_frames","frames":128},
    {"id":"assert","op":"assert.state","field":"project_name","equals":"Declarative"}
  ]
})";
}
int main() try {
    Suite suite; const auto root = std::filesystem::temp_directory_path() /
        ("neurogenic-workflow-tests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    DeclarativeWorkflow workflow; WorkflowDiagnostic diagnostic;
    suite.require(load_workflow(write(root, "valid.json", valid), workflow, diagnostic) &&
                  workflow.steps.size() == 3, "valid bounded workflow parses");
    auto invalid = [&](std::string name, std::string body) {
        DeclarativeWorkflow candidate; WorkflowDiagnostic problem;
        return !load_workflow(write(root, std::move(name), body), candidate, problem) && !problem.message().empty();
    };
    suite.require(invalid("schema.json", std::string(valid).replace(std::string(valid).find("neurogenic.workflow.v1"), 22, "future.workflow.v9")), "unknown schema rejected");
    suite.require(invalid("operation.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.op","name":"Bad","steps":[{"id":"bad","op":"shell.execute"}]})"), "unknown operation rejected");
    suite.require(invalid("partition.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.partition","name":"Bad","fixture":{"callback_partitions":[0]},"steps":[]})"), "zero partition rejected");
    suite.require(invalid("advance.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.advance","name":"Bad","steps":[{"id":"huge","op":"audio.advance_frames","frames":999999999}]})"), "excessive advance rejected");
    suite.require(invalid("duplicate.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.duplicate","name":"Bad","steps":[{"id":"same","op":"control.cycle"},{"id":"same","op":"control.cycle"}]})"), "duplicate step rejected");
    suite.require(invalid("field.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.field","name":"Bad","steps":[{"id":"advance","op":"audio.advance_frames","frames":1,"framse":1}]})"), "unknown operation field rejected");
    suite.require(invalid("path.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.path","name":"Bad","steps":[{"id":"save","op":"project.save","path":"../outside.ngp"}]})"), "unsafe output path rejected");
    suite.require(invalid("audio-export-path.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.audio-export","name":"Bad","steps":[{"id":"export","op":"audio.export","capture":"capture","path":"../outside.wav"}]})"), "unsafe audio export path rejected before execution");
    suite.require(invalid("duplicate-key.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.key","id":"bad.key2","name":"Bad","steps":[]})"), "duplicate object key rejected");
    suite.require(invalid("escape.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.escape","name":"Bad\q","steps":[]})"), "invalid escape rejected");
    suite.require(invalid("surrogate.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.unicode","name":"Bad\uD800","steps":[]})"), "unpaired unicode surrogate rejected");
    DeclarativeWorkflow unicode_workflow; WorkflowDiagnostic unicode_diagnostic;
    suite.require(load_workflow(write(root, "unicode.json", R"({"schema":"neurogenic.workflow.v1","id":"unicode.valid","name":"Music \uD834\uDD1E","steps":[]})"), unicode_workflow, unicode_diagnostic) &&
        unicode_workflow.name == "Music \xF0\x9D\x84\x9E", "unicode surrogate pair decoded");
    suite.require(invalid("control.json", std::string("{\"schema\":\"neurogenic.workflow.v1\",\"id\":\"bad.control\",\"name\":\"Bad\nname\",\"steps\":[]}")), "unescaped control rejected");
    suite.require(invalid("number.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.number","name":"Bad","seed":01,"steps":[]})"), "invalid number syntax rejected");
    suite.require(invalid("integer-overflow.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.integer","name":"Bad","seed":18446744073709551616,"steps":[]})"), "integer overflow rejected");
    suite.require(invalid("float-overflow.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.float","name":"Bad","steps":[{"id":"advance","op":"audio.advance_beats","beats":1e999}]})"), "floating-point overflow rejected");
    WorkflowBounds shallow; shallow.maximum_nesting = 2;
    DeclarativeWorkflow nested_workflow; WorkflowDiagnostic nested_diagnostic;
    suite.require(!load_workflow(write(root, "nesting.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.nesting","name":"Bad","steps":[{"id":"cycle","op":"control.cycle"}]})"), nested_workflow, nested_diagnostic, shallow), "excessive nesting rejected");
    WorkflowBounds tiny_file; tiny_file.maximum_file_bytes = 16;
    DeclarativeWorkflow large_workflow; WorkflowDiagnostic large_diagnostic;
    suite.require(!load_workflow(write(root, "large.json", valid), large_workflow, large_diagnostic, tiny_file), "excessive file size rejected");
    WorkflowBounds one_step; one_step.maximum_steps = 1;
    DeclarativeWorkflow step_workflow; WorkflowDiagnostic step_diagnostic;
    suite.require(!load_workflow(write(root, "steps.json", valid), step_workflow, step_diagnostic, one_step), "excessive step count rejected");
    suite.require(invalid("control-id.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.control-id","name":"Bad","peripherals":{"controller":{"personality":"baseline-1.3"}},"steps":[{"id":"tap","op":"controller.tap","control":"encoder.above-screen.1"}]})"), "invalid controller identity rejected");
    suite.require(invalid("personality.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.personality","name":"Bad","peripherals":{"controller":{"personality":"future-9.9"}},"steps":[]})"), "invalid peripheral personality rejected");
    WorkflowBounds aggregate; aggregate.maximum_total_audio_frames = 100;
    DeclarativeWorkflow aggregate_workflow; WorkflowDiagnostic aggregate_diagnostic;
    suite.require(!load_workflow(write(root, "aggregate.json", R"({"schema":"neurogenic.workflow.v1","id":"bad.aggregate","name":"Bad","steps":[{"id":"a","op":"audio.advance_frames","frames":60},{"id":"b","op":"audio.advance_frames","frames":60}]})"), aggregate_workflow, aggregate_diagnostic, aggregate), "aggregate audio budget enforced");
    const auto output = root / "artifacts"; const auto result = run_workflow(workflow, output);
    suite.require(result.passed && result.operations == 3 && result.assertions == 1,
                  "typed workflow executes production fixture");
    DeclarativeWorkflow failing;
    const auto loaded_failure = load_workflow(write(root, "failure.json",
        "{\"schema\":\"neurogenic.workflow.v1\",\"id\":\"test.failure\",\"name\":\"Failure\","
        "\"fixture\":{\"callback_partitions\":[31,7,64]},\"steps\":[{\"id\":\"assert\","
        "\"op\":\"assert.state\",\"field\":\"project_name\",\"equals\":\"unusual\\\"\\nfield\"}]}"),
        failing, diagnostic);
    const auto failure_result = loaded_failure ? run_workflow(failing, output) : WorkflowRunResult{};
    std::ifstream artifact(output / "test.failure.failure.json");
    const std::string artifact_text((std::istreambuf_iterator<char>(artifact)), {});
    suite.require(loaded_failure && !failure_result.passed && artifact.is_open() &&
        artifact_text.find("\"callback_partitions\":[31,7,64]") != std::string::npos &&
        artifact_text.find("unusual\\\"\\nfield") != std::string::npos,
        "failure artifact retains partitions and escaped diagnostics");
    std::error_code ignored; std::filesystem::remove_all(root, ignored);
    std::cout << "neurogenic.declarative-workflow-tests.v1 passed=" << suite.passed << '\n';
    return suite.passed == 25 ? 0 : 1;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n'; return 1;
}
