#include "3dshit/interpreter.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>

namespace threedshit {
namespace {

enum class TokenKind { Number, String, Word };

struct Token {
    TokenKind kind;
    std::string text;
    double number{};
    std::size_t line{};
    std::size_t column{};
};

enum class TokenRole { Executable, ConstantName };

struct Program {
    static constexpr std::size_t no_index = static_cast<std::size_t>(-1);
    std::vector<Token> tokens;
    std::vector<TokenRole> roles;
    // For an opening control word, match stores its closing marker. For `if`,
    // alternate stores `else` when present. These are built once by preflight
    // and are the sole control-boundary source used during execution.
    std::vector<std::size_t> match;
    std::vector<std::size_t> alternate;
};

using Value = std::variant<double, std::string, Part>;

enum class BuiltinWordId {
    Primitive,
    Begin,
    Commit,
    Name,
    Position,
    Rotation,
    Scale,
    Pivot,
    Color,
    Add,
    Dup,
    Plus,
    Minus,
    Multiply,
    Divide,
    Times,
    LoopIndex,
    End,
    Words,
    Describe,
    Validate,
    Constant,
    Group,
    EndGroup,
    If,
    Else,
    Then,
    CameraMode,
    LightDirection,
    LightIntensity,
};

struct BuiltinWord {
    std::string_view name;
    std::string_view stack_effect;
    std::string_view description;
    BuiltinWordId id;
    Primitive primitive{Primitive::Cube};
};

class BuiltinWordRegistry {
public:
    [[nodiscard]] const BuiltinWord* find(std::string_view name) const noexcept {
        for (const BuiltinWord& word : words_) {
            if (word.name == name) return &word;
        }
        return nullptr;
    }

    [[nodiscard]] const auto& words() const noexcept { return words_; }

private:
    const std::array<BuiltinWord, 38> words_{{
        {"cube", "( -- part )", "Create a cube.", BuiltinWordId::Primitive, Primitive::Cube},
        {"wedge", "( -- part )", "Create a wedge.", BuiltinWordId::Primitive, Primitive::Wedge},
        {"cylinder", "( -- part )", "Create a cylinder.", BuiltinWordId::Primitive, Primitive::Cylinder},
        {"cone", "( -- part )", "Create a cone.", BuiltinWordId::Primitive, Primitive::Cone},
        {"sphere", "( -- part )", "Create a sphere.", BuiltinWordId::Primitive, Primitive::Sphere},
        {"plane", "( -- part )", "Create a plane.", BuiltinWordId::Primitive, Primitive::Plane},
        {"begin", "( -- )", "Begin a model transaction.", BuiltinWordId::Begin},
        {"commit", "( -- )", "Commit a model transaction.", BuiltinWordId::Commit},
        {"name", "( part string -- part )", "Set the part name.", BuiltinWordId::Name},
        {"position", "( part x y z -- part )", "Set the part position.", BuiltinWordId::Position},
        {"rotation", "( part x y z -- part )", "Set the part rotation.", BuiltinWordId::Rotation},
        {"scale", "( part x y z -- part )", "Set the part scale.", BuiltinWordId::Scale},
        {"pivot", "( part x y z -- part )", "Set the part pivot.", BuiltinWordId::Pivot},
        {"color", "( part color -- part )", "Set the part color.", BuiltinWordId::Color},
        {"add", "( part -- )", "Append a part to the model.", BuiltinWordId::Add},
        {"dup", "( value -- value value )", "Duplicate the top stack value.", BuiltinWordId::Dup},
        {"+", "( a b -- sum )", "Add two numbers.", BuiltinWordId::Plus},
        {"-", "( a b -- difference )", "Subtract b from a.", BuiltinWordId::Minus},
        {"*", "( a b -- product )", "Multiply two numbers.", BuiltinWordId::Multiply},
        {"/", "( a b -- quotient )", "Divide a by b.", BuiltinWordId::Divide},
        {"times", "( count -- )", "Repeat a block count times.", BuiltinWordId::Times},
        {"i", "( -- index )", "Push the current loop index.", BuiltinWordId::LoopIndex},
        {"end", "( -- )", "End a repetition block.", BuiltinWordId::End},
        {"words", "( -- )", "List all words available in this evaluation.", BuiltinWordId::Words},
        {"describe", "( string -- )", "Describe a built-in or user-defined word.", BuiltinWordId::Describe},
        {"validate", "( -- )", "Validate the model built so far.", BuiltinWordId::Validate},
        {"constant", "( value -- )", "Bind a number or string to the following word name.", BuiltinWordId::Constant},
        {"group", "( string -- )", "Begin a named part group.", BuiltinWordId::Group},
        {"end-group", "( -- )", "End the innermost part group.", BuiltinWordId::EndGroup},
        {"if", "( condition -- )", "Execute a conditional branch.", BuiltinWordId::If},
        {"else", "( -- )", "Begin the false conditional branch.", BuiltinWordId::Else},
        {"then", "( -- )", "End a conditional.", BuiltinWordId::Then},
        {"camera-perspective", "( -- )", "Use the orbiting perspective viewport camera.", BuiltinWordId::CameraMode},
        {"camera-orthographic", "( -- )", "Use the orbiting orthographic viewport camera.", BuiltinWordId::CameraMode},
        {"camera-fixed-perspective", "( -- )", "Use a fixed perspective viewport camera.", BuiltinWordId::CameraMode},
        {"camera-fixed-orthographic", "( -- )", "Use a fixed orthographic viewport camera.", BuiltinWordId::CameraMode},
        {"light-direction", "( x y z -- )", "Set the sun direction toward the model.", BuiltinWordId::LightDirection},
        {"light-intensity", "( intensity -- )", "Set the sun intensity from 0 to 1.", BuiltinWordId::LightIntensity},
    }};
};

const BuiltinWordRegistry& builtin_words() {
    static const BuiltinWordRegistry registry;
    return registry;
}

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::optional<std::vector<Token>> tokenize(std::string_view source,
                                           const InterpreterLimits& limits,
                                           const CancellationToken& cancellation,
                                           Diagnostic& error) {
    std::vector<Token> tokens;
    std::size_t i = 0;
    std::size_t line = 1;
    std::size_t column = 1;

    if (cancellation.is_cancelled()) {
        error = {1, 1, "evaluation cancelled"};
        return std::nullopt;
    }
    if (source.size() > limits.max_source_bytes) {
        error = {1, 1, "source limit exceeded"};
        return std::nullopt;
    }

    auto advance = [&] {
        if (source[i] == '\n') {
            ++line;
            column = 1;
        } else {
            ++column;
        }
        ++i;
    };
    auto emit = [&](Token token) {
        if (tokens.size() >= limits.max_tokens) {
            error = {token.line, token.column, "token limit exceeded"};
            return false;
        }
        tokens.push_back(std::move(token));
        return true;
    };

    while (i < source.size()) {
        if (cancellation.is_cancelled()) {
            error = {line, column, "evaluation cancelled"};
            return std::nullopt;
        }
        if (is_space(source[i])) {
            advance();
            continue;
        }
        // Forth-style backslash comments, shell-style comments, and // comments.
        if (source[i] == '\\' || source[i] == '#' ||
            (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '/')) {
            while (i < source.size() && source[i] != '\n') {
                if (cancellation.is_cancelled()) {
                    error = {line, column, "evaluation cancelled"};
                    return std::nullopt;
                }
                advance();
            }
            continue;
        }

        const std::size_t token_line = line;
        const std::size_t token_column = column;
        if (source[i] == '"') {
            advance();
            std::string value;
            bool closed = false;
            while (i < source.size()) {
                if (cancellation.is_cancelled()) {
                    error = {line, column, "evaluation cancelled"};
                    return std::nullopt;
                }
                if (source[i] == '"') {
                    advance();
                    closed = true;
                    break;
                }
                if (source[i] == '\n' || source[i] == '\r') {
                    error = {token_line, token_column, "unterminated string"};
                    return std::nullopt;
                }
                if (source[i] == '\\') {
                    advance();
                    if (i >= source.size()) break;
                    const char escaped = source[i];
                    if (escaped == 'n') value.push_back('\n');
                    else if (escaped == 't') value.push_back('\t');
                    else if (escaped == '"' || escaped == '\\') value.push_back(escaped);
                    else {
                        error = {line, column, "unsupported string escape"};
                        return std::nullopt;
                    }
                    advance();
                } else {
                    value.push_back(source[i]);
                    advance();
                }
                if (value.size() > limits.max_string_bytes) {
                    error = {token_line, token_column, "string limit exceeded"};
                    return std::nullopt;
                }
            }
            if (!closed) {
                error = {token_line, token_column, "unterminated string"};
                return std::nullopt;
            }
            if (!emit({TokenKind::String, std::move(value), 0.0, token_line, token_column}))
                return std::nullopt;
            continue;
        }

        const std::size_t start = i;
        while (i < source.size() && !is_space(source[i]) && source[i] != '"' &&
               source[i] != '\\' && source[i] != '#') {
            if (cancellation.is_cancelled()) {
                error = {line, column, "evaluation cancelled"};
                return std::nullopt;
            }
            if (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '/') break;
            advance();
        }
        if (cancellation.is_cancelled()) {
            error = {line, column, "evaluation cancelled"};
            return std::nullopt;
        }
        if (start == i) continue;
        std::string text(source.substr(start, i - start));
        char* end = nullptr;
        errno = 0;
        const double number = std::strtod(text.c_str(), &end);
        const bool numeric = end == text.c_str() + text.size();
        if (numeric) {
            if (errno == ERANGE || !std::isfinite(number)) {
                error = {token_line, token_column, "number is out of range"};
                return std::nullopt;
            }
            if (!emit({TokenKind::Number, std::move(text), number, token_line, token_column}))
                return std::nullopt;
        } else if (!emit({TokenKind::Word, std::move(text), 0.0, token_line, token_column})) {
            return std::nullopt;
        }
    }
    return tokens;
}

std::optional<Color> parse_hex_color(const std::string& text) {
    if (text.size() != 7 && text.size() != 9) return std::nullopt;
    if (text.front() != '#') return std::nullopt;
    auto byte = [&](std::size_t offset) -> std::optional<unsigned> {
        unsigned result = 0;
        const char* begin = text.data() + offset;
        if (std::from_chars(begin, begin + 2, result, 16).ec != std::errc{}) return std::nullopt;
        return result;
    };
    auto r = byte(1), g = byte(3), b = byte(5);
    auto a = text.size() == 9 ? byte(7) : std::optional<unsigned>{255};
    if (!r || !g || !b || !a) return std::nullopt;
    constexpr float divisor = 255.0F;
    return Color{*r / divisor, *g / divisor, *b / divisor, *a / divisor};
}

} // namespace

CancellationToken::CancellationToken()
    : requested_(std::make_shared<std::atomic_bool>(false)) {}

void CancellationToken::request_cancel() const noexcept {
    requested_->store(true, std::memory_order_relaxed);
}

bool CancellationToken::is_cancelled() const noexcept {
    return requested_->load(std::memory_order_relaxed);
}

Interpreter::Interpreter(InterpreterLimits limits) : limits_(limits) {}

std::string_view viewport_camera_mode_name(ViewportCameraMode mode) noexcept {
    switch (mode) {
    case ViewportCameraMode::OrbitPerspective: return "orbit-perspective";
    case ViewportCameraMode::OrbitOrthographic: return "orbit-orthographic";
    case ViewportCameraMode::FixedPerspective: return "fixed-perspective";
    case ViewportCameraMode::FixedOrthographic: return "fixed-orthographic";
    }
    return "orbit-perspective";
}

const InterpreterLimits& Interpreter::limits() const noexcept { return limits_; }

EvaluationResult Interpreter::evaluate(std::string_view source, ModelDocument& output) const {
    return evaluate(source, output, CancellationToken{});
}

EvaluationResult Interpreter::evaluate(std::string_view source, ModelDocument& output,
                                       const CancellationToken& cancellation) const {
    EvaluationResult result;
    Diagnostic token_error;
    auto token_list = tokenize(source, limits_, cancellation, token_error);
    if (!token_list) {
        result.diagnostics.push_back(std::move(token_error));
        return result;
    }

    auto fail = [&](const Token& token, std::string message) {
        result.diagnostics.push_back({token.line, token.column, std::move(message)});
        return false;
    };
    auto fail_if_cancelled = [&](const Token& token) {
        if (!cancellation.is_cancelled()) return false;
        fail(token, "evaluation cancelled");
        return true;
    };

    // Classify syntactic data and precompute every control boundary before
    // execution. Malformed markers are therefore deterministic even in a
    // skipped branch, and execution cannot disagree with preflight about a
    // control-looking constant name.
    auto prepare_program = [&](std::vector<Token> tokens) -> std::optional<Program> {
        enum class BlockKind { Conditional, Repetition };
        struct Block {
            std::size_t opening;
            BlockKind kind;
            std::size_t else_index{Program::no_index};
        };
        Program prepared;
        prepared.tokens = std::move(tokens);
        prepared.roles.assign(prepared.tokens.size(), TokenRole::Executable);
        prepared.match.assign(prepared.tokens.size(), Program::no_index);
        prepared.alternate.assign(prepared.tokens.size(), Program::no_index);
        bool expect_constant_name = false;
        for (std::size_t index = 0; index < prepared.tokens.size(); ++index) {
            const Token& token = prepared.tokens[index];
            if (fail_if_cancelled(token)) return std::nullopt;
            if (expect_constant_name) {
                if (token.kind == TokenKind::Word) {
                    prepared.roles[index] = TokenRole::ConstantName;
                }
                expect_constant_name = false;
                continue;
            }
            if (token.kind == TokenKind::Word && token.text == "constant") {
                expect_constant_name = true;
            }
        }
        std::vector<Block> open;
        for (std::size_t index = 0; index < prepared.tokens.size(); ++index) {
            const Token& token = prepared.tokens[index];
            if (fail_if_cancelled(token)) return std::nullopt;
            if (token.kind != TokenKind::Word) continue;
            if (prepared.roles[index] != TokenRole::Executable) continue;
            if (token.text == "if") {
                if (open.size() >= limits_.max_control_depth) {
                    fail(token, "control depth limit exceeded");
                    return std::nullopt;
                }
                open.push_back({index, BlockKind::Conditional});
            } else if (token.text == "times") {
                if (open.size() >= limits_.max_control_depth) {
                    fail(token, "control depth limit exceeded");
                    return std::nullopt;
                }
                open.push_back({index, BlockKind::Repetition});
            } else if (token.text == "else") {
                if (open.empty() || open.back().kind != BlockKind::Conditional) {
                    fail(token, "unexpected 'else'");
                    return std::nullopt;
                }
                if (open.back().else_index != Program::no_index) {
                    fail(token, "conditional has multiple 'else' markers");
                    return std::nullopt;
                }
                open.back().else_index = index;
            } else if (token.text == "then") {
                if (open.empty() || open.back().kind != BlockKind::Conditional) {
                    fail(token, "unexpected 'then'");
                    return std::nullopt;
                }
                const Block block = open.back();
                prepared.match[block.opening] = index;
                prepared.alternate[block.opening] = block.else_index;
                open.pop_back();
            } else if (token.text == "end") {
                if (open.empty() || open.back().kind != BlockKind::Repetition) {
                    fail(token, "unexpected 'end'");
                    return std::nullopt;
                }
                prepared.match[open.back().opening] = index;
                open.pop_back();
            }
        }
        if (!open.empty()) {
            fail(prepared.tokens[open.back().opening],
                open.back().kind == BlockKind::Conditional
                    ? "'if' is missing 'then'"
                    : "'times' is missing 'end'");
            return std::nullopt;
        }
        return prepared;
    };

    // The declaration is optional for compatibility with pre-versioning files.
    // When present, `3dshit N` must precede all executable tokens and definitions.
    // The directive is reserved everywhere, so a misplaced occurrence is
    // rejected even when it appears in a definition or a zero-iteration block.
    std::size_t source_begin = 0;
    if (!token_list->empty() && token_list->front().kind == TokenKind::Word &&
        token_list->front().text == "3dshit") {
        const Token& directive = token_list->front();
        if (token_list->size() < 2) {
            fail(directive, "'3dshit' expects a non-negative integer language version");
            return result;
        }
        const Token& version = (*token_list)[1];
        if (version.kind != TokenKind::Number ||
            std::trunc(version.number) != version.number || version.number < 0.0) {
            fail(version, "'3dshit' expects a non-negative integer language version");
            return result;
        }
        if (version.number != static_cast<double>(current_language_version)) {
            fail(version, "unsupported 3dshit language version " + version.text +
                              "; supported version is " +
                              std::to_string(current_language_version));
            return result;
        }
        result.language_version = static_cast<std::size_t>(version.number);
        source_begin = 2;
    }

    for (std::size_t i = source_begin; i < token_list->size(); ++i) {
        const Token& token = (*token_list)[i];
        if (fail_if_cancelled(token)) return result;
        if (token.kind == TokenKind::Word && token.text == "3dshit") {
            const bool reserved_name = i > source_begin &&
                (*token_list)[i - 1].kind == TokenKind::Word &&
                ((*token_list)[i - 1].text == ":" ||
                 (*token_list)[i - 1].text == "constant");
            fail(token, reserved_name
                ? "'3dshit' is reserved for the language version directive"
                : "language version declaration must be first");
            return result;
        }
    }
    if (!result.language_version) result.language_version = current_language_version;

    std::unordered_map<std::string, Program> definitions;
    std::vector<Token> program;
    for (std::size_t i = source_begin; i < token_list->size(); ++i) {
        const Token& token = (*token_list)[i];
        if (fail_if_cancelled(token)) return result;
        if (token.kind == TokenKind::Word && token.text == ":") {
            if (i + 1 >= token_list->size() || (*token_list)[i + 1].kind != TokenKind::Word ||
                (*token_list)[i + 1].text == ":" || (*token_list)[i + 1].text == ";") {
                fail(token, "':' expects a word name");
                return result;
            }
            const Token& name = (*token_list)[++i];
            if (name.text == "3dshit") {
                fail(name, "'3dshit' is reserved for the language version directive");
                return result;
            }
            if (builtin_words().find(name.text)) {
                fail(name, "cannot redefine built-in word '" + name.text + "'");
                return result;
            }
            if (definitions.contains(name.text)) {
                fail(name, "duplicate definition '" + name.text + "'");
                return result;
            }

            std::vector<Token> body;
            bool closed = false;
            for (++i; i < token_list->size(); ++i) {
                const Token& body_token = (*token_list)[i];
                if (fail_if_cancelled(body_token)) return result;
                if (body_token.kind == TokenKind::Word && body_token.text == ":") {
                    fail(body_token, "nested definitions are not allowed");
                    return result;
                }
                if (body_token.kind == TokenKind::Word && body_token.text == ";") {
                    closed = true;
                    break;
                }
                body.push_back(body_token);
            }
            if (!closed) {
                fail(token, "definition '" + name.text + "' is missing ';'");
                return result;
            }
            auto prepared = prepare_program(std::move(body));
            if (!prepared) return result;
            definitions.emplace(name.text, std::move(*prepared));
        } else if (token.kind == TokenKind::Word && token.text == ";") {
            fail(token, "unexpected ';'");
            return result;
        } else {
            program.push_back(token);
        }
    }
    auto prepared_program = prepare_program(std::move(program));
    if (!prepared_program) return result;

    ModelDocument candidate;
    ViewportCameraMode candidate_camera_mode = ViewportCameraMode::OrbitPerspective;
    ViewportLighting candidate_lighting;
    using ConstantValue = std::variant<double, std::string>;
    std::unordered_map<std::string, ConstantValue> constants;
    std::vector<std::pair<std::size_t, std::size_t>> part_locations;
    std::vector<std::string> group_path;
    std::vector<Value> stack;
    auto require_part = [&](const Token& token) -> Part* {
        if (stack.empty() || !std::holds_alternative<Part>(stack.back())) {
            fail(token, "'" + token.text + "' requires an unfinished primitive");
            return nullptr;
        }
        return &std::get<Part>(stack.back());
    };
    auto pop_vec3 = [&](const Token& token, Vec3& value) {
        if (stack.size() < 4 || !std::holds_alternative<Part>(stack[stack.size() - 4]) ||
            !std::holds_alternative<double>(stack[stack.size() - 3]) ||
            !std::holds_alternative<double>(stack[stack.size() - 2]) ||
            !std::holds_alternative<double>(stack[stack.size() - 1])) {
            fail(token, "'" + token.text + "' expects: primitive x y z");
            return false;
        }
        value = {static_cast<float>(std::get<double>(stack[stack.size() - 3])),
                 static_cast<float>(std::get<double>(stack[stack.size() - 2])),
                 static_cast<float>(std::get<double>(stack[stack.size() - 1]))};
        stack.erase(stack.end() - 3, stack.end());
        return true;
    };
    auto pop_number_vec3 = [&](const Token& token, Vec3& value) {
        if (stack.size() < 3 ||
            !std::holds_alternative<double>(stack[stack.size() - 3]) ||
            !std::holds_alternative<double>(stack[stack.size() - 2]) ||
            !std::holds_alternative<double>(stack[stack.size() - 1])) {
            fail(token, "'light-direction' expects: x y z");
            return false;
        }
        const double x = std::get<double>(stack[stack.size() - 3]);
        const double y = std::get<double>(stack[stack.size() - 2]);
        const double z = std::get<double>(stack[stack.size() - 1]);
        const double length = std::hypot(std::hypot(x, y), z);
        if (!std::isfinite(length) || length <= 1.0e-12) {
            fail(token, "'light-direction' expects a non-zero vector");
            return false;
        }
        value = {static_cast<float>(x / length), static_cast<float>(y / length),
                 static_cast<float>(z / length)};
        stack.erase(stack.end() - 3, stack.end());
        return true;
    };

    std::size_t instruction_count = 0;
    std::vector<std::size_t> loop_indices;
    std::function<bool(const Program&, std::size_t, std::size_t, std::size_t)>
        execute;
    execute = [&](const Program& program_to_run, std::size_t begin_index,
                  std::size_t end_index, std::size_t call_depth) {
        const std::vector<Token>& tokens = program_to_run.tokens;
        for (std::size_t token_index = begin_index; token_index < end_index; ++token_index) {
            const Token& token = tokens[token_index];
            if (fail_if_cancelled(token)) return false;
            if (++instruction_count > limits_.max_instructions) {
                return fail(token, "instruction limit exceeded");
            }
            if (token.kind == TokenKind::Number) {
                stack.emplace_back(token.number);
            } else if (token.kind == TokenKind::String) {
                stack.emplace_back(token.text);
            } else if (const auto definition = definitions.find(token.text);
                       definition != definitions.end()) {
                if (call_depth >= limits_.max_call_depth) {
                    return fail(token, "call depth limit exceeded");
                }
                if (!execute(definition->second, 0, definition->second.tokens.size(),
                             call_depth + 1)) return false;
            } else if (const auto constant = constants.find(token.text);
                       constant != constants.end()) {
                if (std::holds_alternative<double>(constant->second)) {
                    stack.emplace_back(std::get<double>(constant->second));
                } else {
                    stack.emplace_back(std::get<std::string>(constant->second));
                }
            } else {
                const BuiltinWord* word = builtin_words().find(token.text);
                if (!word) return fail(token, "unknown word '" + token.text + "'");

                switch (word->id) {
                case BuiltinWordId::Primitive:
                    stack.emplace_back(Part{0, word->primitive});
                    break;
                case BuiltinWordId::Begin:
                case BuiltinWordId::Commit:
                    if (!stack.empty()) {
                        return fail(token, "'" + token.text + "' requires an empty stack");
                    }
                    break;
                case BuiltinWordId::Name:
                    if (stack.size() < 2 ||
                        !std::holds_alternative<Part>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<std::string>(stack.back())) {
                        return fail(token, "'name' expects: primitive \"name\"");
                    }
                    std::get<Part>(stack[stack.size() - 2]).name =
                        std::move(std::get<std::string>(stack.back()));
                    stack.pop_back();
                    break;
                case BuiltinWordId::Position:
                case BuiltinWordId::Rotation:
                case BuiltinWordId::Scale:
                case BuiltinWordId::Pivot: {
                    Vec3 value;
                    if (!pop_vec3(token, value)) return false;
                    Part* part = require_part(token);
                    if (!part) return false;
                    if (word->id == BuiltinWordId::Position) part->transform.position = value;
                    else if (word->id == BuiltinWordId::Rotation) part->transform.rotation = value;
                    else if (word->id == BuiltinWordId::Scale) part->transform.scale = value;
                    else part->transform.pivot = value;
                    break;
                }
                case BuiltinWordId::Color:
                    if (stack.size() >= 2 &&
                        std::holds_alternative<Part>(stack[stack.size() - 2]) &&
                        std::holds_alternative<std::string>(stack.back())) {
                        auto color = parse_hex_color(std::get<std::string>(stack.back()));
                        if (!color) {
                            return fail(token, "color string must be #RRGGBB or #RRGGBBAA");
                        }
                        std::get<Part>(stack[stack.size() - 2]).color = *color;
                        stack.pop_back();
                    } else {
                        Vec3 rgb;
                        if (!pop_vec3(token, rgb)) return false;
                        Part* part = require_part(token);
                        if (!part) return false;
                        part->color = {rgb.x, rgb.y, rgb.z, 1.0F};
                    }
                    break;
                case BuiltinWordId::Add: {
                    Part* part = require_part(token);
                    if (!part) return false;
                    if (candidate.size() >= limits_.max_parts) {
                        return fail(token, "part limit exceeded");
                    }
                    part->group_path = group_path;
                    candidate.add(std::move(*part));
                    part_locations.emplace_back(token.line, token.column);
                    stack.pop_back();
                    break;
                }
                case BuiltinWordId::Dup:
                    if (stack.empty()) return fail(token, "'dup' requires a value");
                    stack.push_back(stack.back());
                    break;
                case BuiltinWordId::Plus:
                case BuiltinWordId::Minus:
                case BuiltinWordId::Multiply:
                case BuiltinWordId::Divide: {
                    if (stack.size() < 2 ||
                        !std::holds_alternative<double>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects: number number");
                    }
                    const double left = std::get<double>(stack[stack.size() - 2]);
                    const double right = std::get<double>(stack.back());
                    if (word->id == BuiltinWordId::Divide && right == 0.0) {
                        return fail(token, "'/' division by zero");
                    }
                    double value = 0.0;
                    if (word->id == BuiltinWordId::Plus) value = left + right;
                    else if (word->id == BuiltinWordId::Minus) value = left - right;
                    else if (word->id == BuiltinWordId::Multiply) value = left * right;
                    else value = left / right;
                    if (!std::isfinite(value)) {
                        return fail(token, "'" + token.text +
                            "' produced a non-finite result");
                    }
                    stack.pop_back();
                    stack.back() = value;
                    break;
                }
                case BuiltinWordId::Times: {
                    const std::size_t block_end = program_to_run.match[token_index];
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'times' expects a non-negative integer");
                    }
                    const double requested = std::get<double>(stack.back());
                    if (requested < 0.0 || std::trunc(requested) != requested) {
                        return fail(token, "'times' expects a non-negative integer");
                    }
                    if (requested > static_cast<double>(limits_.max_loop_iterations)) {
                        return fail(token, "repetition limit exceeded");
                    }
                    if (loop_indices.size() >= limits_.max_loop_depth) {
                        return fail(token, "loop depth limit exceeded");
                    }
                    stack.pop_back();
                    const auto count = static_cast<std::size_t>(requested);
                    for (std::size_t iteration = 0; iteration < count; ++iteration) {
                        if (fail_if_cancelled(token)) return false;
                        loop_indices.push_back(iteration);
                        const bool ok = execute(program_to_run, token_index + 1,
                                                block_end, call_depth);
                        loop_indices.pop_back();
                        if (!ok) return false;
                    }
                    token_index = block_end;
                    break;
                }
                case BuiltinWordId::LoopIndex:
                    if (loop_indices.empty()) {
                        return fail(token, "'i' requires an active loop");
                    }
                    stack.emplace_back(static_cast<double>(loop_indices.back()));
                    break;
                case BuiltinWordId::End:
                    return fail(token, "unexpected 'end'");
                case BuiltinWordId::Words: {
                    std::string listing;
                    for (const BuiltinWord& available : builtin_words().words()) {
                        if (!listing.empty()) listing += ' ';
                        listing += available.name;
                    }
                    std::vector<std::string_view> user_words;
                    user_words.reserve(definitions.size());
                    for (const auto& [name, unused] : definitions) {
                        (void)unused;
                        user_words.push_back(name);
                    }
                    std::sort(user_words.begin(), user_words.end());
                    for (const std::string_view name : user_words) {
                        if (!listing.empty()) listing += ' ';
                        listing += name;
                    }
                    std::vector<std::string_view> constant_names;
                    constant_names.reserve(constants.size());
                    for (const auto& [name, unused] : constants) {
                        (void)unused;
                        constant_names.push_back(name);
                    }
                    std::sort(constant_names.begin(), constant_names.end());
                    for (const std::string_view name : constant_names) {
                        if (!listing.empty()) listing += ' ';
                        listing += name;
                    }
                    result.output.push_back(std::move(listing));
                    break;
                }
                case BuiltinWordId::Describe: {
                    if (stack.empty() || !std::holds_alternative<std::string>(stack.back())) {
                        return fail(token, "'describe' expects a word name string");
                    }
                    std::string name = std::move(std::get<std::string>(stack.back()));
                    stack.pop_back();
                    if (const BuiltinWord* described = builtin_words().find(name)) {
                        result.output.push_back(std::string(described->name) + " " +
                            std::string(described->stack_effect) + " " +
                            std::string(described->description));
                    } else if (definitions.contains(name)) {
                        result.output.push_back(name + " ( user-defined )");
                    } else if (const auto constant = constants.find(name);
                               constant != constants.end()) {
                        result.output.push_back(name +
                            (std::holds_alternative<double>(constant->second)
                                ? " ( -- number ) Numeric constant."
                                : " ( -- string ) String constant."));
                    } else {
                        return fail(token, "unknown word '" + name + "'");
                    }
                    break;
                }
                case BuiltinWordId::Validate: {
                    const auto diagnostics = candidate.validate();
                    if (diagnostics.empty()) {
                        result.output.push_back("valid model: " +
                            std::to_string(candidate.size()) +
                            (candidate.size() == 1 ? " part" : " parts"));
                        break;
                    }
                    for (const ModelDiagnostic& diagnostic : diagnostics) {
                        const auto location = part_locations[diagnostic.part_index];
                        result.diagnostics.push_back({location.first, location.second,
                            "invalid part " + std::to_string(diagnostic.part_index + 1) +
                            ": " + diagnostic.message});
                    }
                    return false;
                }
                case BuiltinWordId::Constant: {
                    if (stack.empty() ||
                        (!std::holds_alternative<double>(stack.back()) &&
                         !std::holds_alternative<std::string>(stack.back()))) {
                        return fail(token, "'constant' expects a number or string value");
                    }
                    if (token_index + 1 >= end_index ||
                        tokens[token_index + 1].kind != TokenKind::Word) {
                        return fail(token, "'constant' expects a following word name");
                    }
                    const Token& name = tokens[++token_index];
                    if (name.text == "3dshit") {
                        return fail(name,
                            "'3dshit' is reserved for the language version directive");
                    }
                    if (builtin_words().find(name.text) || definitions.contains(name.text) ||
                        constants.contains(name.text)) {
                        return fail(name, "cannot define constant '" + name.text + "'");
                    }
                    if (std::holds_alternative<double>(stack.back())) {
                        constants.emplace(name.text, std::get<double>(stack.back()));
                    } else {
                        constants.emplace(name.text,
                                          std::move(std::get<std::string>(stack.back())));
                    }
                    stack.pop_back();
                    break;
                }
                case BuiltinWordId::Group:
                    if (stack.empty() || !std::holds_alternative<std::string>(stack.back())) {
                        return fail(token, "'group' expects a name string");
                    }
                    if (std::get<std::string>(stack.back()).empty()) {
                        return fail(token, "group name must not be empty");
                    }
                    if (group_path.size() >= limits_.max_group_depth) {
                        return fail(token, "group depth limit exceeded");
                    }
                    group_path.push_back(std::move(std::get<std::string>(stack.back())));
                    stack.pop_back();
                    break;
                case BuiltinWordId::EndGroup:
                    if (group_path.empty()) {
                        return fail(token, "unexpected 'end-group'");
                    }
                    group_path.pop_back();
                    break;
                case BuiltinWordId::If: {
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'if' expects a numeric condition");
                    }
                    const bool condition = std::get<double>(stack.back()) != 0.0;
                    stack.pop_back();

                    const std::size_t branch_else =
                        program_to_run.alternate[token_index];
                    const std::size_t branch_then = program_to_run.match[token_index];
                    const std::size_t selected_begin = condition
                        ? token_index + 1
                        : (branch_else == Program::no_index ? branch_then : branch_else + 1);
                    const std::size_t selected_end = condition &&
                                                     branch_else != Program::no_index
                        ? branch_else
                        : branch_then;
                    if (!execute(program_to_run, selected_begin, selected_end, call_depth)) {
                        return false;
                    }
                    token_index = branch_then;
                    break;
                }
                case BuiltinWordId::Else:
                    return fail(token, "unexpected 'else'");
                case BuiltinWordId::Then:
                    return fail(token, "unexpected 'then'");
                case BuiltinWordId::CameraMode:
                    if (token.text == "camera-orthographic") {
                        candidate_camera_mode = ViewportCameraMode::OrbitOrthographic;
                    } else if (token.text == "camera-fixed-perspective") {
                        candidate_camera_mode = ViewportCameraMode::FixedPerspective;
                    } else if (token.text == "camera-fixed-orthographic") {
                        candidate_camera_mode = ViewportCameraMode::FixedOrthographic;
                    } else {
                        candidate_camera_mode = ViewportCameraMode::OrbitPerspective;
                    }
                    break;
                case BuiltinWordId::LightDirection: {
                    Vec3 direction;
                    if (!pop_number_vec3(token, direction)) return false;
                    candidate_lighting.direction = direction;
                    break;
                }
                case BuiltinWordId::LightIntensity:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'light-intensity' expects a number in [0,1]");
                    }
                    if (const double intensity = std::get<double>(stack.back());
                        intensity < 0.0 || intensity > 1.0 || !std::isfinite(intensity)) {
                        return fail(token, "'light-intensity' expects a number in [0,1]");
                    } else {
                        candidate_lighting.intensity = static_cast<float>(intensity);
                        stack.pop_back();
                    }
                    break;
                }
            }

            if (stack.size() > limits_.max_stack_depth) {
                return fail(token, "stack limit exceeded");
            }
        }
        return true;
    };

    if (!execute(*prepared_program, 0, prepared_program->tokens.size(), 0)) return result;
    if (!prepared_program->tokens.empty() &&
        fail_if_cancelled(prepared_program->tokens.back())) return result;

    if (!group_path.empty()) {
        const Token& end = prepared_program->tokens.empty()
            ? Token{TokenKind::Word, "", 0, 1, 1}
            : prepared_program->tokens.back();
        fail(end, "'group' is missing 'end-group'");
        return result;
    }

    if (!stack.empty()) {
        const Token& end = prepared_program->tokens.empty()
            ? Token{TokenKind::Word, "", 0, 1, 1}
            : prepared_program->tokens.back();
        fail(end, "evaluation ended with values or an unfinished primitive on the stack");
        return result;
    }
    for (const ModelDiagnostic& diagnostic : candidate.validate()) {
        const auto location = part_locations[diagnostic.part_index];
        result.diagnostics.push_back({location.first, location.second, "invalid part " +
            std::to_string(diagnostic.part_index + 1) + ": " + diagnostic.message});
    }
    if (result.ok()) {
        output.swap(candidate);
        result.camera_mode = candidate_camera_mode;
        result.lighting = candidate_lighting;
    }
    return result;
}

EvaluationResult evaluate(std::string_view source, ModelDocument& output,
                          InterpreterLimits limits) {
    return Interpreter(limits).evaluate(source, output);
}

} // namespace threedshit
