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
    return suite.passed == 10 ? 0 : 1;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n'; return 1;
}
