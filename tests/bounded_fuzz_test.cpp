#include "3dshit/interpreter.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace threedshit;

namespace {

// A small fixed-seed generator keeps this property test reproducible without
// pulling a random or fuzzing library into the offline build.
class Generator {
public:
    explicit Generator(std::uint64_t seed) : state_(seed) {}

    std::uint64_t next() noexcept {
        state_ += 0x9e3779b97f4a7c15ULL;
        std::uint64_t value = state_;
        value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
        return value ^ (value >> 31U);
    }

    std::size_t below(std::size_t limit) noexcept {
        return limit == 0 ? 0 : static_cast<std::size_t>(next() % limit);
    }

private:
    std::uint64_t state_;
};

constexpr std::uint64_t kSeed = 0x3d5eed5eed5eed5eULL;
constexpr std::size_t kCaseCount = 2048;
constexpr std::size_t kMaximumSourceBytes = 1024;

constexpr std::array<std::string_view, 39> kWords{{
    "cube", "wedge", "cylinder", "cone", "sphere", "plane", "add", "dup",
    "begin", "commit", "name", "position", "rotation", "scale", "pivot",
    "color", "times", "end", "i", "if", "else", "then", "words", "describe",
    "constant", ":", ";", "camera-perspective", "camera-orthographic",
    "camera-fixed-perspective", "camera-fixed-orthographic", "light-direction",
    "light-intensity", "group", "end-group", "+", "-", "*", "/",
}};

constexpr std::array<std::string_view, 8> kNumbers{{
    "-4", "-1", "0", "0.25", "1", "2", "4", "1e9999",
}};

constexpr std::array<std::string_view, 6> kStrings{{
    "\"\"", "\"seed\"", "\"group\"", "\"#38bdf8\"", "\"bad\\q\"", "\"unterminated",
}};

std::string generated_source(Generator& generator) {
    std::string source;
    source.reserve(kMaximumSourceBytes);
    const std::size_t token_count = 1 + generator.below(64);
    constexpr std::string_view separators = " \n\t\r";
    const auto append_limited = [&](std::string_view value) {
        const std::size_t remaining = kMaximumSourceBytes - source.size();
        source.append(value.substr(0, remaining));
    };

    for (std::size_t token = 0; token < token_count && source.size() < kMaximumSourceBytes;
         ++token) {
        if (!source.empty() && source.size() < kMaximumSourceBytes) {
            source.push_back(separators[generator.below(separators.size())]);
        }
        switch (generator.below(5)) {
        case 0:
        case 1:
            append_limited(kWords[generator.below(kWords.size())]);
            break;
        case 2:
            append_limited(kNumbers[generator.below(kNumbers.size())]);
            break;
        case 3:
            append_limited(kStrings[generator.below(kStrings.size())]);
            break;
        default: {
            // Identifier-like and punctuation-heavy words exercise the
            // tokenizer's bounded unknown-word path as well as built-ins.
            constexpr std::string_view alphabet = "_!?{}[]()=,.:abcdefghijklmnopqrstuvwxyz";
            const std::size_t length = 1 + generator.below(16);
            for (std::size_t index = 0;
                 index < length && source.size() < kMaximumSourceBytes; ++index) {
                source.push_back(alphabet[generator.below(alphabet.size())]);
            }
            break;
        }
        }
        if (generator.below(11) == 0 && source.size() + 2 < kMaximumSourceBytes) {
            constexpr std::array<std::string_view, 3> comments{{
                " \\", " # fuzz comment", " // fuzz comment",
            }};
            const std::string_view comment = comments[generator.below(comments.size())];
            append_limited(comment);
            if (comment.front() == '\\') {
                source.push_back('\n');
            }
        }
    }
    return source;
}

std::string valid_source(std::size_t index) {
    switch (index % 6) {
    case 0:
        return "cube \"valid\" name 0 0 0 position add";
    case 1:
        return "2 times cube i 0.5 * 0 0 position add end";
    case 2:
        return "1 if sphere \"yes\" name add else cone \"no\" name add then";
    case 3:
        return "\\ comments\n# are\n// valid\n\"fuzz\" group cube add end-group";
    case 4:
        return "\"outer\" group \"inner\" group cube add end-group end-group";
    default:
        return "cube 2 3 + 4 * 0 0 position add";
    }
}

std::string repeated(std::string_view word, std::size_t count) {
    std::string source;
    source.reserve(count * (word.size() + 1));
    for (std::size_t index = 0; index < count; ++index) {
        if (index != 0) source.push_back(' ');
        source += word;
    }
    return source;
}

std::string nested(std::string_view opening, std::string_view closing,
                   std::size_t depth) {
    std::string source;
    for (std::size_t index = 0; index < depth; ++index) source += opening;
    source += "cube add";
    for (std::size_t index = 0; index < depth; ++index) source += closing;
    return source;
}

void check_result_invariants(const EvaluationResult& result, const ModelDocument& model) {
    // A successful evaluation has no diagnostics and a valid candidate. A
    // failed evaluation always reports at least one diagnostic, but the
    // interpreter may intentionally return more than one in future.
    if (result.ok()) {
        assert(result.diagnostics.empty());
        assert(model.validate().empty());
    } else {
        assert(!result.diagnostics.empty());
    }
}

} // namespace

int main() {
    InterpreterLimits limits;
    limits.max_tokens = 256;
    limits.max_stack_depth = 128;
    limits.max_parts = 64;
    limits.max_string_bytes = 256;
    limits.max_instructions = 512;
    limits.max_call_depth = 8;
    limits.max_loop_iterations = 16;
    limits.max_loop_depth = 8;
    limits.max_group_depth = 8;
    limits.max_control_depth = 8;
    const Interpreter interpreter(limits);

    ModelDocument seed_model;
    assert(interpreter.evaluate("camera-fixed-orthographic cube \"seed\" name add",
                               seed_model));
    const std::vector<Part> seed_parts = seed_model.parts();

    struct BoundaryCase {
        std::string source;
        InterpreterLimits limits;
        std::string_view expected_message;
    };
    const std::vector<BoundaryCase> boundary_cases{
        {repeated("0", 257), limits, "token limit exceeded"},
        {std::string("\"") + std::string(257, 'x') + "\"", limits,
         "string limit exceeded"},
        {"65 times cube add end", [&] {
             InterpreterLimits case_limits = limits;
             case_limits.max_loop_iterations = 128;
             case_limits.max_instructions = 1024;
             return case_limits;
         }(), "part limit exceeded"},
        {"300 times cube add end", [&] {
             InterpreterLimits case_limits = limits;
             case_limits.max_loop_iterations = 512;
             case_limits.max_parts = 512;
             return case_limits;
         }(), "instruction limit exceeded"},
        {"17 times cube add end", limits, "repetition limit exceeded"},
        {nested("1 times ", " end", 9), [&] {
             InterpreterLimits case_limits = limits;
             case_limits.max_control_depth = 64;
             return case_limits;
         }(), "loop depth limit exceeded"},
        {nested("1 if ", " then", 9), limits, "control depth limit exceeded"},
        {nested("\"g\" group ", " end-group", 9), limits,
         "group depth limit exceeded"},
    };
    for (const BoundaryCase& boundary : boundary_cases) {
        assert(boundary.source.size() <= kMaximumSourceBytes);
        ModelDocument candidate = seed_model;
        const EvaluationResult result = Interpreter(boundary.limits).evaluate(
            boundary.source, candidate);
        assert(!result.ok());
        assert(!result.diagnostics.empty());
        assert(result.diagnostics.front().message == boundary.expected_message);
        assert(candidate.parts() == seed_parts);
    }

    Generator generator(kSeed);
    std::size_t successful_cases = 0;
    std::size_t failed_cases = 0;
    std::size_t largest_source = 0;
    for (std::size_t index = 0; index < kCaseCount; ++index) {
        const std::string source = index < 16 ? valid_source(index) : generated_source(generator);
        assert(source.size() <= kMaximumSourceBytes);
        largest_source = source.size() > largest_source ? source.size() : largest_source;

        ModelDocument candidate = seed_model;
        const EvaluationResult result = interpreter.evaluate(source, candidate);
        check_result_invariants(result, candidate);
        if (result.ok()) {
            ++successful_cases;
        } else {
            ++failed_cases;
            // This is the core property: malformed, bounded input cannot
            // replace a previously valid document, even after partial work.
            assert(candidate.parts() == seed_parts);
        }
    }

    assert(successful_cases > 0);
    assert(failed_cases > 0);
    std::cout << "bounded fuzz passed: seed=0x" << std::hex << kSeed << std::dec
              << " cases=" << kCaseCount << " successful=" << successful_cases
              << " failed=" << failed_cases << " max-source-bytes=" << largest_source << '\n';
}
