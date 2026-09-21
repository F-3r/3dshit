#include "3dshit/interpreter.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace threedshit;

namespace {

bool close(float actual, float expected, float epsilon = 0.0001F) {
    return std::abs(actual - expected) <= epsilon;
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path);
    assert(input && "adversarial fixture must be readable");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void expect_failure_preserves_model(const std::string& source,
                                    InterpreterLimits limits,
                                    std::string_view expected_message) {
    ModelDocument model;
    assert(evaluate("camera-fixed-orthographic cube \"seed\" name add", model));
    const std::vector<Part> before = model.parts();

    const EvaluationResult result = Interpreter(limits).evaluate(source, model);
    assert(!result.ok());
    assert(result.diagnostics.size() == 1);
    assert(result.diagnostics.front().message == expected_message);
    assert(model.parts() == before);
}

void expect_fixture_failure(const char* name, std::size_t expected_line,
                           std::size_t expected_column, std::string_view expected_message) {
    ModelDocument model;
    assert(evaluate("camera-fixed-orthographic cube \"seed\" name add", model));
    const std::vector<Part> before = model.parts();

    const EvaluationResult result = Interpreter{}.evaluate(
        read_file(std::filesystem::path("tests/fixtures/adversarial") / name), model);
    assert(!result.ok());
    assert(result.diagnostics.size() == 1);
    assert(result.diagnostics.front().line == expected_line);
    assert(result.diagnostics.front().column == expected_column);
    assert(result.diagnostics.front().message == expected_message);
    assert(model.parts() == before);
}

void checks_malformed_fixtures_atomically() {
    expect_fixture_failure("unterminated-string.3dshit", 1, 6, "unterminated string");
    expect_fixture_failure("unsupported-escape.3dshit", 1, 6, "unsupported string escape");
    expect_fixture_failure("number-range.3dshit", 1, 1, "number is out of range");
    expect_fixture_failure("mismatched-control.3dshit", 1, 15, "unexpected 'end'");
    expect_fixture_failure("missing-definition-end.3dshit", 1, 1,
                           "definition 'recursive' is missing ';'");
    expect_fixture_failure("misplaced-version.3dshit", 1, 6,
                           "language version declaration must be first");
    expect_fixture_failure("unclosed-group.3dshit", 1, 23,
                           "'group' is missing 'end-group'");
    expect_fixture_failure("unknown-word.3dshit", 1, 10, "unknown word 'not-a-word'");
}

void checks_every_interpreter_limit() {
    InterpreterLimits limits;

    limits.max_tokens = 3;
    expect_failure_preserves_model("cube add cube add", limits, "token limit exceeded");

    limits = {};
    limits.max_stack_depth = 2;
    expect_failure_preserves_model("1 2 3", limits, "stack limit exceeded");

    limits = {};
    limits.max_parts = 1;
    expect_failure_preserves_model("cube add cube add", limits, "part limit exceeded");

    limits = {};
    limits.max_string_bytes = 4;
    expect_failure_preserves_model("\"12345\"", limits, "string limit exceeded");

    limits = {};
    limits.max_instructions = 3;
    expect_failure_preserves_model("cube add cube add", limits,
                                   "instruction limit exceeded");

    limits = {};
    limits.max_call_depth = 2;
    expect_failure_preserves_model(": recursive recursive ; recursive", limits,
                                   "call depth limit exceeded");

    limits = {};
    limits.max_loop_iterations = 2;
    expect_failure_preserves_model("3 times cube add end", limits,
                                   "repetition limit exceeded");

    limits = {};
    limits.max_loop_depth = 1;
    expect_failure_preserves_model("1 times 1 times cube add end end", limits,
                                   "loop depth limit exceeded");

    limits = {};
    limits.max_group_depth = 1;
    expect_failure_preserves_model(
        "\"outer\" group \"inner\" group end-group end-group", limits,
        "group depth limit exceeded");

    limits = {};
    limits.max_control_depth = 1;
    expect_failure_preserves_model("1 if 1 if cube add then then", limits,
                                   "control depth limit exceeded");
}

void checks_atomic_failure_after_partial_execution() {
    ModelDocument model;
    assert(evaluate("cube \"known\" name add", model));
    const std::vector<Part> before = model.parts();

    // The first part is added to the private candidate before the unknown word
    // fails. The caller's document must still contain only the known model.
    const EvaluationResult result = evaluate(
        "sphere \"discarded\" name add 1 times cone add end not-a-word", model);
    assert(!result.ok());
    assert(result.diagnostics.front().message == "unknown word 'not-a-word'");
    assert(model.parts() == before);
}

void checks_valid_renderer_fixture() {
    const std::string source = read_file("development/verification/adversarial-showcase.3dshit");
    ModelDocument model;
    const EvaluationResult result = evaluate(source, model);
    assert(result.ok());
    assert(result.camera_mode == ViewportCameraMode::FixedOrthographic);
    assert(result.lighting.has_value());
    assert(close(result.lighting->intensity, 0.85F));
    assert(close(result.lighting->direction.x, 0.37139067F));
    assert(close(result.lighting->direction.y, 0.74278134F));
    assert(close(result.lighting->direction.z, 0.55708602F));
    assert(model.size() == 6);
    const Part& ground = model.parts().front();
    assert(ground.name == "ground");
    assert(ground.group_path == std::vector<std::string>{"platform"});
    assert(ground.transform.position == (Vec3{0.0F, -0.7F, 0.0F}));
    assert(ground.transform.scale == (Vec3{6.0F, 0.1F, 4.0F}));
    assert(close(ground.color.r, 30.0F / 255.0F));
    assert(close(ground.color.g, 41.0F / 255.0F));
    assert(close(ground.color.b, 59.0F / 255.0F));

    const Part& first_marker = model.parts()[1];
    assert(first_marker.name.empty());
    assert(first_marker.group_path == (std::vector<std::string>{"platform", "markers"}));
    assert(close(first_marker.transform.position.x, -2.2F));
    assert(close(first_marker.transform.rotation.x, 0.0F));
    assert(close(first_marker.transform.scale.x, 0.35F));
    assert(close(first_marker.color.r, 56.0F / 255.0F));
    assert(close(first_marker.color.g, 189.0F / 255.0F));
    assert(close(first_marker.color.b, 248.0F / 255.0F));

    const Part& second_marker = model.parts()[2];
    assert(close(second_marker.transform.position.x, -1.1F));
    assert(close(second_marker.transform.rotation.x, 15.0F));
    assert(close(second_marker.transform.scale.x, 0.5F));
    assert(close(second_marker.color.r, 251.0F / 255.0F));
    assert(close(second_marker.color.g, 113.0F / 255.0F));
    assert(close(second_marker.color.b, 133.0F / 255.0F));

    const Part& last_marker = model.parts().back();
    assert(last_marker.group_path ==
           (std::vector<std::string>{"platform", "markers"}));
    assert(close(last_marker.transform.position.x, 2.2F));
    assert(close(last_marker.transform.rotation.x, 60.0F));
    assert(close(last_marker.transform.scale.x, 0.95F));
    assert(close(last_marker.color.r, 251.0F / 255.0F));
    assert(close(last_marker.color.g, 113.0F / 255.0F));
    assert(close(last_marker.color.b, 133.0F / 255.0F));
}

} // namespace

int main() {
    checks_malformed_fixtures_atomically();
    checks_every_interpreter_limit();
    checks_atomic_failure_after_partial_execution();
    checks_valid_renderer_fixture();
    std::cout << "adversarial script tests passed\n";
}
