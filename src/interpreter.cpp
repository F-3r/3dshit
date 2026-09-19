#include "3dshit/interpreter.hpp"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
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

using Value = std::variant<double, std::string, Part>;

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::optional<std::vector<Token>> tokenize(std::string_view source,
                                           const InterpreterLimits& limits,
                                           Diagnostic& error) {
    std::vector<Token> tokens;
    std::size_t i = 0;
    std::size_t line = 1;
    std::size_t column = 1;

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
        if (is_space(source[i])) {
            advance();
            continue;
        }
        // Forth-style backslash comments, shell-style comments, and // comments.
        if (source[i] == '\\' || source[i] == '#' ||
            (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '/')) {
            while (i < source.size() && source[i] != '\n') advance();
            continue;
        }

        const std::size_t token_line = line;
        const std::size_t token_column = column;
        if (source[i] == '"') {
            advance();
            std::string value;
            bool closed = false;
            while (i < source.size()) {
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
            if (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '/') break;
            advance();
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

Interpreter::Interpreter(InterpreterLimits limits) : limits_(limits) {}

const InterpreterLimits& Interpreter::limits() const noexcept { return limits_; }

EvaluationResult Interpreter::evaluate(std::string_view source, ModelDocument& output) const {
    EvaluationResult result;
    Diagnostic token_error;
    auto token_list = tokenize(source, limits_, token_error);
    if (!token_list) {
        result.diagnostics.push_back(std::move(token_error));
        return result;
    }

    ModelDocument candidate;
    std::vector<std::pair<std::size_t, std::size_t>> part_locations;
    std::vector<Value> stack;
    auto fail = [&](const Token& token, std::string message) {
        result.diagnostics.push_back({token.line, token.column, std::move(message)});
        return result;
    };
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

    for (const Token& token : *token_list) {
        if (token.kind == TokenKind::Number) stack.emplace_back(token.number);
        else if (token.kind == TokenKind::String) stack.emplace_back(token.text);
        else if (const PartDefinition* definition = catalog_.find(token.text)) {
            stack.emplace_back(Part{0, definition->primitive});
        }
        else if (token.text == "begin" || token.text == "commit") {
            if (!stack.empty()) {
                return fail(token, "'" + token.text + "' requires an empty stack");
            }
        }
        else if (token.text == "name") {
            if (stack.size() < 2 || !std::holds_alternative<Part>(stack[stack.size() - 2]) ||
                !std::holds_alternative<std::string>(stack.back())) {
                return fail(token, "'name' expects: primitive \"name\"");
            }
            std::get<Part>(stack[stack.size() - 2]).name = std::move(std::get<std::string>(stack.back()));
            stack.pop_back();
        } else if (token.text == "position" || token.text == "rotation" ||
                   token.text == "scale" || token.text == "pivot") {
            Vec3 value;
            if (!pop_vec3(token, value)) return result;
            Part* part = require_part(token);
            if (!part) return result;
            if (token.text == "position") part->transform.position = value;
            else if (token.text == "rotation") part->transform.rotation = value;
            else if (token.text == "scale") part->transform.scale = value;
            else part->transform.pivot = value;
        } else if (token.text == "color") {
            if (stack.size() >= 2 && std::holds_alternative<Part>(stack[stack.size() - 2]) &&
                std::holds_alternative<std::string>(stack.back())) {
                auto color = parse_hex_color(std::get<std::string>(stack.back()));
                if (!color) return fail(token, "color string must be #RRGGBB or #RRGGBBAA");
                std::get<Part>(stack[stack.size() - 2]).color = *color;
                stack.pop_back();
            } else {
                Vec3 rgb;
                if (!pop_vec3(token, rgb)) return result;
                Part* part = require_part(token);
                if (!part) return result;
                part->color = {rgb.x, rgb.y, rgb.z, 1.0F};
            }
        } else if (token.text == "add") {
            Part* part = require_part(token);
            if (!part) return result;
            if (candidate.size() >= limits_.max_parts) return fail(token, "part limit exceeded");
            candidate.add(std::move(*part));
            part_locations.emplace_back(token.line, token.column);
            stack.pop_back();
        } else {
            return fail(token, "unknown word '" + token.text + "'");
        }

        if (stack.size() > limits_.max_stack_depth) return fail(token, "stack limit exceeded");
    }

    if (!stack.empty()) {
        const Token& end = token_list->empty() ? Token{TokenKind::Word, "", 0, 1, 1} : token_list->back();
        return fail(end, "evaluation ended with values or an unfinished primitive on the stack");
    }
    for (const ModelDiagnostic& diagnostic : candidate.validate()) {
        const auto location = part_locations[diagnostic.part_index];
        result.diagnostics.push_back({location.first, location.second, "invalid part " +
            std::to_string(diagnostic.part_index + 1) + ": " + diagnostic.message});
    }
    if (result.ok()) output.swap(candidate);
    return result;
}

EvaluationResult evaluate(std::string_view source, ModelDocument& output,
                          InterpreterLimits limits) {
    return Interpreter(limits).evaluate(source, output);
}

} // namespace threedshit
