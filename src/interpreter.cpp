#include "3dshit/interpreter.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <fstream>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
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
    std::size_t offset{};
    std::size_t end_offset{};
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

struct ComponentInstance {
    std::string name;
    Transform transform{};
    std::vector<std::variant<double, std::string>> arguments;
};

using Value = std::variant<double, std::string, Part, ComponentInstance, PointLight>;

enum class BuiltinWordId {
    Primitive,
    PointSource,
    PointIntensity,
    PointRange,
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
    Drop,
    Swap,
    Over,
    Rot,
    Plus,
    Minus,
    Multiply,
    Divide,
    Equal,
    Less,
    Greater,
    LessEqual,
    GreaterEqual,
    Not,
    And,
    Or,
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
    FillColor,
    FillIntensity,
    RimColor,
    RimIntensity,
    RimPower,
    EffectColor,
    OutlineWidth,
    ShadowOpacity,
    ShadowSoftness,
    CastShadow,
    Occlusion,
    PrimitiveParameter,
    MirrorX,
    MirrorY,
    MirrorZ,
    RadialAdd,
    PlanarAdd,
    Opacity,
    Metallic,
    Roughness,
    Specular,
    Emission,
    BlendMode,
    CameraVector,
    CameraFov,
    CameraZoom,
    CameraOrbit,
    Capture,
    FrameMode,
    FramePadding,
    FrameAnchor,
    MixColor,
    LightenColor,
    DarkenColor,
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
    const std::array<BuiltinWord, 107> words_{{
        {"cube", "( -- part )", "Create a cube.", BuiltinWordId::Primitive, Primitive::Cube},
        {"wedge", "( -- part )", "Create a wedge.", BuiltinWordId::Primitive, Primitive::Wedge},
        {"cylinder", "( -- part )", "Create a cylinder.", BuiltinWordId::Primitive, Primitive::Cylinder},
        {"cone", "( -- part )", "Create a cone.", BuiltinWordId::Primitive, Primitive::Cone},
        {"sphere", "( -- part )", "Create a sphere.", BuiltinWordId::Primitive, Primitive::Sphere},
        {"plane", "( -- part )", "Create a plane.", BuiltinWordId::Primitive, Primitive::Plane},
        {"torus", "( -- part )", "Create a torus.", BuiltinWordId::Primitive, Primitive::Torus},
        {"capsule", "( -- part )", "Create a capsule.", BuiltinWordId::Primitive, Primitive::Capsule},
        {"pipe", "( -- part )", "Create a pipe ring.", BuiltinWordId::Primitive, Primitive::Pipe},
        {"rounded-box", "( -- part )", "Create a rounded box.", BuiltinWordId::Primitive, Primitive::RoundedBox},
        {"beveled-cylinder", "( -- part )", "Create a centered cylinder with rounded rims.", BuiltinWordId::Primitive, Primitive::BeveledCylinder},
        {"point-light", "( -- light )", "Create a local light.", BuiltinWordId::PointSource},
        {"intensity", "( light number -- light )", "Set point light intensity from 0 to 16.", BuiltinWordId::PointIntensity},
        {"range", "( light number -- light )", "Set point light range from 0.001 to 256.", BuiltinWordId::PointRange},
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
        {"drop", "( value -- )", "Discard the top stack value.", BuiltinWordId::Drop},
        {"swap", "( a b -- b a )", "Exchange the top two stack values.", BuiltinWordId::Swap},
        {"over", "( a b -- a b a )", "Copy the second stack value to the top.", BuiltinWordId::Over},
        {"rot", "( a b c -- b c a )", "Rotate the third stack value to the top.", BuiltinWordId::Rot},
        {"+", "( a b -- sum )", "Add two numbers.", BuiltinWordId::Plus},
        {"-", "( a b -- difference )", "Subtract b from a.", BuiltinWordId::Minus},
        {"*", "( a b -- product )", "Multiply two numbers.", BuiltinWordId::Multiply},
        {"/", "( a b -- quotient )", "Divide a by b.", BuiltinWordId::Divide},
        {"=", "( a b -- flag )", "Compare two numbers for equality.", BuiltinWordId::Equal},
        {"<", "( a b -- flag )", "Test whether a is less than b.", BuiltinWordId::Less},
        {">", "( a b -- flag )", "Test whether a is greater than b.", BuiltinWordId::Greater},
        {"<=", "( a b -- flag )", "Test whether a is less than or equal to b.", BuiltinWordId::LessEqual},
        {">=", "( a b -- flag )", "Test whether a is greater than or equal to b.", BuiltinWordId::GreaterEqual},
        {"not", "( value -- flag )", "Return 1 for zero and 0 for non-zero.", BuiltinWordId::Not},
        {"and", "( a b -- flag )", "Return 1 when both numeric values are non-zero.", BuiltinWordId::And},
        {"or", "( a b -- flag )", "Return 1 when either numeric value is non-zero.", BuiltinWordId::Or},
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
        {"sky-color", "( color -- )", "Set the hemispherical sky fill color.", BuiltinWordId::FillColor},
        {"ground-color", "( color -- )", "Set the hemispherical ground fill color.", BuiltinWordId::FillColor},
        {"fill-intensity", "( intensity -- )", "Set fill intensity from 0 to 1.", BuiltinWordId::FillIntensity},
        {"rim-color", "( color -- )", "Set the view-dependent rim-light color.", BuiltinWordId::RimColor},
        {"rim-intensity", "( intensity -- )", "Set rim intensity from 0 to 1.", BuiltinWordId::RimIntensity},
        {"rim-power", "( power -- )", "Set rim falloff power from 1 to 16.", BuiltinWordId::RimPower},
        {"outline-color", "( color -- )", "Set the silhouette outline color.", BuiltinWordId::EffectColor},
        {"outline-width", "( width -- )", "Set outline width from 0 to 0.25.", BuiltinWordId::OutlineWidth},
        {"shadow-color", "( color -- )", "Set the contact-shadow color.", BuiltinWordId::EffectColor},
        {"shadow-opacity", "( opacity -- )", "Set contact-shadow opacity from 0 to 1.", BuiltinWordId::ShadowOpacity},
        {"shadow-softness", "( softness -- )", "Set contact-shadow softness from 0 to 1.", BuiltinWordId::ShadowSoftness},
        {"cast-shadow", "( strength -- )", "Set directional shadow strength from 0 to 1.", BuiltinWordId::CastShadow},
        {"occlusion", "( strength -- )", "Set screen-space ambient occlusion from 0 to 1.", BuiltinWordId::Occlusion},
        {"sides", "( part integer -- part )", "Set a bounded polygon side count.", BuiltinWordId::PrimitiveParameter},
        {"rings", "( part integer -- part )", "Set a bounded ring count.", BuiltinWordId::PrimitiveParameter},
        {"segments", "( part integer -- part )", "Set a bounded segment count.", BuiltinWordId::PrimitiveParameter},
        {"top-radius", "( part number -- part )", "Set a cone top radius.", BuiltinWordId::PrimitiveParameter},
        {"major-radius", "( part number -- part )", "Set a torus or pipe major radius.", BuiltinWordId::PrimitiveParameter},
        {"tube-radius", "( part number -- part )", "Set a torus, pipe, or capsule tube radius.", BuiltinWordId::PrimitiveParameter},
        {"corner-radius", "( part number -- part )", "Set the bevel radius relative to the shortest side.", BuiltinWordId::PrimitiveParameter},
        {"bevel-segments", "( part integer -- part )", "Set the bevel subdivision count.", BuiltinWordId::PrimitiveParameter},
        {"mirror-x", "( part -- part )", "Mirror a part across local X.", BuiltinWordId::MirrorX},
        {"mirror-y", "( part -- part )", "Mirror a part across local Y.", BuiltinWordId::MirrorY},
        {"mirror-z", "( part -- part )", "Mirror a part across local Z.", BuiltinWordId::MirrorZ},
        {"radial-add", "( part count degrees -- )", "Add bounded Y-axis radial copies.", BuiltinWordId::RadialAdd},
        {"planar-add", "( part x-count z-count spacing -- )", "Add a bounded X/Z grid of copies.", BuiltinWordId::PlanarAdd},
        {"opacity", "( part number -- part )", "Set per-part opacity from 0 to 1.", BuiltinWordId::Opacity},
        {"metallic", "( part number -- part )", "Set per-part metallic response from 0 to 1.", BuiltinWordId::Metallic},
        {"roughness", "( part number -- part )", "Set per-part roughness from 0 to 1.", BuiltinWordId::Roughness},
        {"specular", "( part number -- part )", "Set per-part specular response from 0 to 1.", BuiltinWordId::Specular},
        {"emission", "( part number -- part )", "Set self-light and bloom from 0 to 1.", BuiltinWordId::Emission},
        {"opaque", "( part -- part )", "Use opaque depth-tested blending.", BuiltinWordId::BlendMode},
        {"cutout", "( part -- part )", "Use alpha cutout blending.", BuiltinWordId::BlendMode},
        {"alpha-blend", "( part -- part )", "Use sorted alpha blending.", BuiltinWordId::BlendMode},
        {"camera-position", "( x y z -- )", "Set the explicit camera position.", BuiltinWordId::CameraVector},
        {"camera-target", "( x y z -- )", "Set the explicit camera target.", BuiltinWordId::CameraVector},
        {"camera-up", "( x y z -- )", "Set the explicit camera up vector.", BuiltinWordId::CameraVector},
        {"camera-fov", "( degrees -- )", "Set perspective field of view.", BuiltinWordId::CameraFov},
        {"camera-zoom", "( value -- )", "Set orthographic zoom.", BuiltinWordId::CameraZoom},
        {"camera-orbit", "( yaw pitch distance -- )", "Set an explicit orbit camera pose.", BuiltinWordId::CameraOrbit},
        {"capture", "( -- )", "Record a deterministic model/camera checkpoint.", BuiltinWordId::Capture},
        {"frame-fit", "( -- )", "Fit capture framing to model bounds.", BuiltinWordId::FrameMode},
        {"anchor-center", "( -- )", "Frame around the model center.", BuiltinWordId::FrameAnchor},
        {"anchor-bottom", "( -- )", "Frame around the model bottom center.", BuiltinWordId::FrameAnchor},
        {"anchor-custom", "( x y z -- )", "Frame around a custom anchor point.", BuiltinWordId::FrameAnchor},
        {"frame-padding", "( value -- )", "Set frame padding in [1,4].", BuiltinWordId::FramePadding},
        {"mix", "( color color amount -- color )", "Mix two hexadecimal colors with a clamped amount.", BuiltinWordId::MixColor},
        {"lighten", "( color amount -- color )", "Blend a hexadecimal color toward white.", BuiltinWordId::LightenColor},
        {"darken", "( color amount -- color )", "Blend a hexadecimal color toward black.", BuiltinWordId::DarkenColor},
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
        const std::size_t token_start = i;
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
            if (!emit({TokenKind::String, std::move(value), 0.0, token_line, token_column,
                       token_start, i}))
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
            if (!emit({TokenKind::Number, std::move(text), number, token_line, token_column,
                       start, i}))
                return std::nullopt;
        } else if (!emit({TokenKind::Word, std::move(text), 0.0, token_line, token_column,
                          start, i})) {
            return std::nullopt;
        }
    }
    return tokens;
}

struct HexColor {
    unsigned char r{};
    unsigned char g{};
    unsigned char b{};
    unsigned char a{255};
    bool has_alpha{false};
};

std::optional<HexColor> parse_hex_channels(const std::string& text) {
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
    return HexColor{static_cast<unsigned char>(*r), static_cast<unsigned char>(*g),
                    static_cast<unsigned char>(*b), static_cast<unsigned char>(*a),
                    text.size() == 9};
}

std::optional<Color> parse_hex_color(const std::string& text) {
    const auto channels = parse_hex_channels(text);
    if (!channels) return std::nullopt;
    constexpr float divisor = 255.0F;
    return Color{channels->r / divisor, channels->g / divisor,
                 channels->b / divisor, channels->a / divisor};
}

std::string format_hex_color(const HexColor& color, bool with_alpha) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result = "#";
    const auto append = [&](unsigned char value) {
        result.push_back(digits[value >> 4]);
        result.push_back(digits[value & 0x0f]);
    };
    append(color.r);
    append(color.g);
    append(color.b);
    if (with_alpha) append(color.a);
    return result;
}

struct ExpandedSource {
    std::string source;
    std::vector<std::filesystem::path> dependencies;
    std::optional<Diagnostic> error;
};

struct ImportExpander {
    const InterpreterLimits& limits;
    const CancellationToken& cancellation;
    std::filesystem::path project_root;
    std::unordered_set<std::string> loaded;
    std::vector<std::filesystem::path> dependencies;
    std::size_t aggregate_bytes{0};

    static std::filesystem::path canonical_path(const std::filesystem::path& path) {
        std::error_code error;
        const auto result = std::filesystem::weakly_canonical(path, error);
        return error ? path.lexically_normal() : result;
    }

    bool inside_project(const std::filesystem::path& path) const {
        std::error_code error;
        const auto relative = std::filesystem::relative(path, project_root, error);
        if (error) return false;
        for (const auto& component : relative) {
            if (component == "..") return false;
        }
        return relative != "..";
    }

    std::optional<ExpandedSource> load(const std::filesystem::path& requested,
                                       bool root_file,
                                       std::size_t import_line,
                                       std::size_t import_column) {
        if (cancellation.is_cancelled()) {
            return ExpandedSource{{}, dependencies, Diagnostic{import_line, import_column,
                                                               "evaluation cancelled"}};
        }
        const auto path = canonical_path(requested);
        if (!inside_project(path)) {
            return ExpandedSource{{}, dependencies,
                Diagnostic{import_line, import_column,
                    "import path escapes the project tree: " + requested.string()}};
        }
        const std::string key = path.string();
        if (loaded.contains(key)) return ExpandedSource{{}, dependencies, std::nullopt};

        std::ifstream input(path, std::ios::binary);
        if (!input) {
            return ExpandedSource{{}, dependencies, Diagnostic{import_line, import_column,
                "cannot read import '" + path.string() + "'"}};
        }
        const std::string source{std::istreambuf_iterator<char>(input),
                                 std::istreambuf_iterator<char>()};
        if (input.bad()) {
            return ExpandedSource{{}, dependencies, Diagnostic{import_line, import_column,
                "cannot read import '" + path.string() + "'"}};
        }
        if (source.size() > limits.max_source_bytes ||
            aggregate_bytes > limits.max_source_bytes - source.size()) {
            return ExpandedSource{{}, dependencies, Diagnostic{import_line, import_column,
                "aggregate imported source limit exceeded"}};
        }

        loaded.insert(key);
        dependencies.push_back(path);
        aggregate_bytes += source.size();

        Diagnostic token_error;
        auto tokens = tokenize(source, limits, cancellation, token_error);
        if (!tokens) {
            token_error.message = "in '" + path.string() + "': " + token_error.message;
            return ExpandedSource{{}, dependencies, std::move(token_error)};
        }

        std::string expanded;
        expanded.reserve(source.size());
        std::size_t cursor = 0;
        for (std::size_t index = 0; index < tokens->size(); ++index) {
            const Token& token = (*tokens)[index];
            if (token.kind != TokenKind::Word || token.text != "import") continue;
            if (index + 1 >= tokens->size() ||
                (*tokens)[index + 1].kind != TokenKind::String) {
                return ExpandedSource{{}, dependencies,
                    Diagnostic{token.line, token.column,
                        "'import' expects a string path"}};
            }
            const Token& import_path = (*tokens)[++index];
            expanded.append(source, cursor, token.offset - cursor);
            const std::filesystem::path requested_path{import_path.text};
            if (requested_path.is_absolute()) {
                return ExpandedSource{{}, dependencies,
                    Diagnostic{token.line, token.column,
                        "import path must be project-relative"}};
            }
            const auto child_path = path.parent_path() / requested_path;
            auto child = load(child_path, false, token.line, token.column);
            if (!child) return std::nullopt;
            if (child->error) return std::move(*child);
            expanded += child->source;
            cursor = import_path.end_offset;
        }
        expanded.append(source, cursor, std::string::npos);
        if (root_file && expanded.empty()) expanded = source;
        return ExpandedSource{std::move(expanded), dependencies, std::nullopt};
    }
};

std::optional<ExpandedSource> expand_imports(const std::filesystem::path& path,
                                             const InterpreterLimits& limits,
                                             const CancellationToken& cancellation) {
    const auto root = ImportExpander::canonical_path(path);
    ImportExpander expander{limits, cancellation, root.parent_path(), {}, {}, 0};
    return expander.load(root, true, 1, 1);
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
        result.captures.clear();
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
    std::unordered_map<std::string, std::vector<std::string>> parameters;
    std::unordered_map<std::string, std::pair<std::size_t, std::size_t>> definition_locations;
    std::unordered_set<std::string> component_names;
    std::vector<Token> program;
    // Component markers are collected before definitions so a later imported
    // component definition can intentionally replace an earlier one while
    // ordinary duplicate definitions remain errors.
    for (std::size_t i = source_begin; i + 1 < token_list->size(); ++i) {
        if ((*token_list)[i].kind == TokenKind::Word &&
            (*token_list)[i].text == "component" &&
            (*token_list)[i + 1].kind == TokenKind::Word) {
            component_names.insert((*token_list)[i + 1].text);
        }
    }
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
            const bool replacing_component = definitions.contains(name.text) &&
                                             component_names.contains(name.text);
            if (definitions.contains(name.text) && !replacing_component) {
                fail(name, "duplicate definition '" + name.text + "'");
                return result;
            }

            std::vector<std::string> signature;
            if (i + 1 < token_list->size() && (*token_list)[i + 1].text == "{") {
                if (!component_names.contains(name.text)) {
                    fail((*token_list)[i + 1], "parameters require a component definition");
                    return result;
                }
                bool closed_signature = false;
                for (++i; ++i < token_list->size();) {
                    const Token& parameter = (*token_list)[i];
                    if (parameter.text == "}") { closed_signature = true; break; }
                    if (parameter.kind != TokenKind::Word || parameter.text == "{" ||
                        parameter.text == ";" || parameter.text == ":" ||
                        parameter.text == "component" || parameter.text == "constant" ||
                        parameter.text == "3dshit" || builtin_words().find(parameter.text) ||
                        std::find(signature.begin(), signature.end(), parameter.text) != signature.end()) {
                        fail(parameter, "invalid or duplicate component parameter '" + parameter.text + "'");
                        return result;
                    }
                    if (signature.size() >= 16) {
                        fail(parameter, "component parameter limit exceeded (16)");
                        return result;
                    }
                    signature.push_back(parameter.text);
                }
                if (!closed_signature) {
                    fail(name, "component parameter list is missing '}'");
                    return result;
                }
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
            if (replacing_component) {
                result.warnings.push_back("component '" + name.text +
                    "' definition at line " + std::to_string(name.line) +
                    ", column " + std::to_string(name.column) +
                    " replaced the earlier definition at line " +
                    std::to_string(definition_locations[name.text].first) +
                    ", column " +
                    std::to_string(definition_locations[name.text].second));
                definitions[name.text] = std::move(*prepared);
            } else {
                definitions.emplace(name.text, std::move(*prepared));
            }
            definition_locations[name.text] = {name.line, name.column};
            parameters[name.text] = std::move(signature);
        } else if (token.kind == TokenKind::Word && token.text == "component") {
            if (i + 1 >= token_list->size() ||
                (*token_list)[i + 1].kind != TokenKind::Word) {
                fail(token, "'component' expects a definition name");
                return result;
            }
            component_names.insert((*token_list)[++i].text);
        } else if (token.kind == TokenKind::Word && token.text == ";") {
            fail(token, "unexpected ';'");
            return result;
        } else {
            program.push_back(token);
        }
    }
    for (const std::string& component_name : component_names) {
        if (!definitions.contains(component_name)) {
            const Token* location = nullptr;
            for (const Token& token : *token_list) {
                if (token.kind == TokenKind::Word && token.text == component_name) {
                    location = &token;
                    break;
                }
            }
            if (location != nullptr) {
                fail(*location, "component '" + component_name + "' has no definition");
            }
            return result;
        }
    }
    std::vector<std::string> signature_names;
    signature_names.reserve(parameters.size());
    for (const auto& entry : parameters) signature_names.push_back(entry.first);
    std::sort(signature_names.begin(), signature_names.end());
    for (const std::string& component_name : signature_names) {
        for (const std::string& parameter : parameters.at(component_name)) {
            if (!definitions.contains(parameter)) continue;
            const auto [line, column] = definition_locations.at(component_name);
            fail(Token{TokenKind::Word, component_name, 0.0, line, column, 0, 0},
                 "component parameter '" + parameter + "' conflicts with a definition");
            return result;
        }
    }
    auto prepared_program = prepare_program(std::move(program));
    if (!prepared_program) return result;

    ModelDocument candidate;
    ViewportCameraMode candidate_camera_mode = ViewportCameraMode::OrbitPerspective;
    ViewportLighting candidate_lighting;
    ViewportEffects candidate_effects;
    ViewportCameraState candidate_camera;
    AssetFraming candidate_framing;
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
    auto is_construct = [](const Value& value) {
        return std::holds_alternative<Part>(value) ||
               std::holds_alternative<ComponentInstance>(value);
    };
    auto require_target = [&](const Token& token) -> Value* {
        if (stack.empty() || !is_construct(stack.back())) {
            fail(token, "'" + token.text + "' requires an unfinished part or component");
            return nullptr;
        }
        return &stack.back();
    };
    auto pop_vec3 = [&](const Token& token, Vec3& value) {
        if (stack.size() < 4 ||
            (!is_construct(stack[stack.size() - 4]) &&
             !std::holds_alternative<PointLight>(stack[stack.size() - 4])) ||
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

    auto compose_transform = [](const Transform& parent, const Transform& child) {
        Transform result = child;
        constexpr double radians = 3.14159265358979323846 / 180.0;
        // Match the renderer's X, Y, Z local Euler order. Rotate the child
        // origin around the component pivot after the component scale.
        double x = (child.position.x + child.pivot.x - parent.pivot.x) * parent.scale.x;
        double y = (child.position.y + child.pivot.y - parent.pivot.y) * parent.scale.y;
        double z = (child.position.z + child.pivot.z - parent.pivot.z) * parent.scale.z;
        const double ax = parent.rotation.x * radians;
        const double ay = parent.rotation.y * radians;
        const double az = parent.rotation.z * radians;
        const double yx = y * std::cos(ax) - z * std::sin(ax);
        z = y * std::sin(ax) + z * std::cos(ax);
        y = yx;
        const double xx = x * std::cos(ay) + z * std::sin(ay);
        z = -x * std::sin(ay) + z * std::cos(ay);
        x = xx;
        const double xy = x * std::cos(az) - y * std::sin(az);
        y = x * std::sin(az) + y * std::cos(az);
        x = xy;
        result.position = {
            static_cast<float>(parent.position.x + parent.pivot.x + x - child.pivot.x),
            static_cast<float>(parent.position.y + parent.pivot.y + y - child.pivot.y),
            static_cast<float>(parent.position.z + parent.pivot.z + z - child.pivot.z)};
        const float x_sign = parent.scale.y * parent.scale.z < 0.0F ? -1.0F : 1.0F;
        const float y_sign = parent.scale.x * parent.scale.z < 0.0F ? -1.0F : 1.0F;
        const float z_sign = parent.scale.x * parent.scale.y < 0.0F ? -1.0F : 1.0F;
        result.rotation = {parent.rotation.x + child.rotation.x * x_sign,
                           parent.rotation.y + child.rotation.y * y_sign,
                           parent.rotation.z + child.rotation.z * z_sign};
        result.scale = {parent.scale.x * child.scale.x,
                        parent.scale.y * child.scale.y,
                        parent.scale.z * child.scale.z};
        result.pivot = child.pivot;
        return result;
    };
    auto composable_transform = [](const Transform& parent, const Transform& child) {
        const bool child_rotates = child.rotation.x != 0.0F ||
            child.rotation.y != 0.0F || child.rotation.z != 0.0F;
        const bool uniform_parent = std::fabs(parent.scale.x) == std::fabs(parent.scale.y) &&
            std::fabs(parent.scale.y) == std::fabs(parent.scale.z);
        if (child_rotates && !uniform_parent) return false;
        const bool parent_rotates = parent.rotation.x != 0.0F ||
            parent.rotation.y != 0.0F || parent.rotation.z != 0.0F;
        if (parent_rotates && child_rotates) {
            const int parent_axis = parent.rotation.x != 0.0F ? 1 :
                parent.rotation.y != 0.0F ? 2 : 3;
            const int child_axis = child.rotation.x != 0.0F ? 1 :
                child.rotation.y != 0.0F ? 2 : 3;
            const int parent_count = (parent.rotation.x != 0.0F) +
                (parent.rotation.y != 0.0F) + (parent.rotation.z != 0.0F);
            const int child_count = (child.rotation.x != 0.0F) +
                (child.rotation.y != 0.0F) + (child.rotation.z != 0.0F);
            if (parent_count != 1 || child_count != 1 || parent_axis != child_axis)
                return false;
        }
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

    auto pop_camera_vec3 = [&](const Token& token, Vec3& value) {
        if (stack.size() < 3 ||
            !std::holds_alternative<double>(stack[stack.size() - 3]) ||
            !std::holds_alternative<double>(stack[stack.size() - 2]) ||
            !std::holds_alternative<double>(stack.back())) {
            fail(token, "'" + token.text + "' expects: x y z");
            return false;
        }
        const double x = std::get<double>(stack[stack.size() - 3]);
        const double y = std::get<double>(stack[stack.size() - 2]);
        const double z = std::get<double>(stack.back());
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            std::fabs(x) > 250.0 || std::fabs(y) > 250.0 || std::fabs(z) > 250.0) {
            fail(token, "'" + token.text + "' expects finite coordinates in [-250,250]");
            return false;
        }
        value = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
        stack.erase(stack.end() - 3, stack.end());
        return true;
    };

    auto pop_part_number = [&](const Token& token, double& value) {
        if (stack.size() < 2 || !std::holds_alternative<Part>(stack[stack.size() - 2]) ||
            !std::holds_alternative<double>(stack.back())) {
            fail(token, "'" + token.text + "' expects: primitive number");
            return false;
        }
        value = std::get<double>(stack.back());
        stack.pop_back();
        return true;
    };

    auto set_part_material_value = [&](const Token& token, BuiltinWordId material_word) {
        double value = 0.0;
        if (!pop_part_number(token, value)) return false;
        Part* part = require_part(token);
        if (!part) return false;
        if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
            return fail(token, "'" + token.text + "' expects a number in [0,1]");
        }
        MaterialStyle style = part->material_override.value_or(candidate.material_default());
        const float converted = static_cast<float>(value);
        if (material_word == BuiltinWordId::Metallic) style.metallic = converted;
        else if (material_word == BuiltinWordId::Roughness) style.roughness = converted;
        else if (material_word == BuiltinWordId::Emission) style.emission = converted;
        else style.specular = converted;
        part->material_override = style;
        return true;
    };

    auto bounded_integer = [&](const Token& token, double value, std::size_t minimum,
                               std::size_t maximum, const char* label,
                               std::size_t& result_value) {
        if (!std::isfinite(value) || value < static_cast<double>(minimum) ||
            value > static_cast<double>(maximum) || std::trunc(value) != value) {
            fail(token, std::string("'") + token.text + "' expects " + label +
                 " in [" + std::to_string(minimum) + "," + std::to_string(maximum) + "]");
            return false;
        }
        result_value = static_cast<std::size_t>(value);
        return true;
    };

    auto bounded_radius = [&](const Token& token, double value, const char* label,
                              float& result_value) {
        if (!std::isfinite(value) || value < 0.0 || value > 4.0) {
            fail(token, std::string("'") + token.text + "' expects " + label +
                 " in [0,4]");
            return false;
        }
        result_value = static_cast<float>(value);
        return true;
    };

    std::size_t instruction_count = 0;
    std::vector<std::size_t> loop_indices;
    std::vector<Transform> component_transforms;
    std::vector<std::unordered_map<std::string, ConstantValue>> local_scopes;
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
            } else if (!local_scopes.empty() && local_scopes.back().contains(token.text)) {
                const auto& value = local_scopes.back().at(token.text);
                if (std::holds_alternative<double>(value)) stack.emplace_back(std::get<double>(value));
                else stack.emplace_back(std::get<std::string>(value));
            } else if (component_names.contains(token.text)) {
                const auto& signature = parameters.at(token.text);
                if (stack.size() < signature.size()) {
                    return fail(token, "component '" + token.text + "' expects " +
                        std::to_string(signature.size()) + " arguments");
                }
                ComponentInstance instance{token.text, {}, {}};
                const std::size_t first = stack.size() - signature.size();
                for (std::size_t argument = first; argument < stack.size(); ++argument) {
                    if (std::holds_alternative<double>(stack[argument]))
                        instance.arguments.emplace_back(std::get<double>(stack[argument]));
                    else if (std::holds_alternative<std::string>(stack[argument]))
                        instance.arguments.emplace_back(std::get<std::string>(stack[argument]));
                    else return fail(token, "component '" + token.text +
                        "' expects numeric or string arguments");
                }
                stack.erase(stack.begin() + static_cast<std::ptrdiff_t>(first), stack.end());
                stack.emplace_back(std::move(instance));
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
                case BuiltinWordId::PointSource:
                    stack.emplace_back(PointLight{});
                    break;
                case BuiltinWordId::PointIntensity:
                case BuiltinWordId::PointRange: {
                    if (stack.size() < 2 ||
                        !std::holds_alternative<PointLight>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects: point-light number");
                    }
                    const auto value = std::get<double>(stack.back());
                    stack.pop_back();
                    auto& light = std::get<PointLight>(stack.back());
                    if (word->id == BuiltinWordId::PointRange) {
                        if (!(value >= 0.001 && value <= 256.0))
                            return fail(token, "'range' expects a number in [0.001,256]");
                        light.range = static_cast<float>(value);
                    } else {
                        if (!(value >= 0.0 && value <= 16.0))
                            return fail(token, "'intensity' expects a number in [0,16]");
                        light.intensity = static_cast<float>(value);
                    }
                    break;
                }
                case BuiltinWordId::Primitive: {
                    Part part{0, word->primitive};
                    part.parameters = primitive_default_parameters(word->primitive);
                    stack.emplace_back(std::move(part));
                    break;
                }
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
                    if (auto* light = std::get_if<PointLight>(&stack.back())) {
                        if (word->id != BuiltinWordId::Position)
                            return fail(token, "'" + token.text + "' does not apply to point-light");
                        light->position = value;
                        break;
                    }
                    Value* target = require_target(token);
                    if (!target) return false;
                    Transform* transform = nullptr;
                    if (std::holds_alternative<Part>(*target)) {
                        transform = &std::get<Part>(*target).transform;
                    } else {
                        transform = &std::get<ComponentInstance>(*target).transform;
                    }
                    if (word->id == BuiltinWordId::Position) transform->position = value;
                    else if (word->id == BuiltinWordId::Rotation) transform->rotation = value;
                    else if (word->id == BuiltinWordId::Scale) transform->scale = value;
                    else transform->pivot = value;
                    break;
                }
                case BuiltinWordId::Color: {
                    Color color;
                    if (stack.size() >= 2 &&
                        (std::holds_alternative<Part>(stack[stack.size() - 2]) ||
                         std::holds_alternative<PointLight>(stack[stack.size() - 2])) &&
                        std::holds_alternative<std::string>(stack.back())) {
                        const auto parsed = parse_hex_color(std::get<std::string>(stack.back()));
                        if (!parsed) return fail(token, "color string must be #RRGGBB or #RRGGBBAA");
                        color = *parsed;
                        stack.pop_back();
                    } else {
                        Vec3 rgb;
                        if (!pop_vec3(token, rgb)) return false;
                        color = {rgb.x, rgb.y, rgb.z, 1.0F};
                    }
                    if (auto* light = std::get_if<PointLight>(&stack.back())) {
                        const auto valid = [](float c) { return c >= 0 && c <= 1; };
                        if (!valid(color.r) || !valid(color.g) || !valid(color.b))
                            return fail(token, "point-light color channels must be in [0,1]");
                        light->color = color;
                    } else {
                        Part* part = require_part(token);
                        if (!part) return false;
                        part->color = color;
                    }
                    break;
                }
                case BuiltinWordId::MixColor: {
                    if (stack.size() < 3 ||
                        !std::holds_alternative<std::string>(stack[stack.size() - 3]) ||
                        !std::holds_alternative<std::string>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'mix' expects: color color amount");
                    }
                    const auto first = parse_hex_channels(
                        std::get<std::string>(stack[stack.size() - 3]));
                    const auto second = parse_hex_channels(
                        std::get<std::string>(stack[stack.size() - 2]));
                    const double amount = std::get<double>(stack.back());
                    if (!first || !second) {
                        return fail(token, "'mix' expects #RRGGBB or #RRGGBBAA colors");
                    }
                    if (!std::isfinite(amount)) {
                        return fail(token, "'mix' expects a finite amount");
                    }
                    const float t = std::clamp(static_cast<float>(amount), 0.0F, 1.0F);
                    const auto blend = [t](unsigned char left, unsigned char right) {
                        return static_cast<unsigned char>(std::lround(
                            static_cast<float>(left) * (1.0F - t) +
                            static_cast<float>(right) * t));
                    };
                    const bool with_alpha = first->has_alpha || second->has_alpha;
                    const HexColor mixed{blend(first->r, second->r),
                                         blend(first->g, second->g),
                                         blend(first->b, second->b),
                                         blend(first->a, second->a), with_alpha};
                    stack.erase(stack.end() - 3, stack.end());
                    stack.emplace_back(format_hex_color(mixed, with_alpha));
                    break;
                }
                case BuiltinWordId::LightenColor:
                case BuiltinWordId::DarkenColor: {
                    if (stack.size() < 2 ||
                        !std::holds_alternative<std::string>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects: color amount");
                    }
                    const auto color = parse_hex_channels(
                        std::get<std::string>(stack[stack.size() - 2]));
                    const double amount = std::get<double>(stack.back());
                    if (!color) {
                        return fail(token, "'" + token.text +
                            "' expects #RRGGBB or #RRGGBBAA color");
                    }
                    if (!std::isfinite(amount)) {
                        return fail(token, "'" + token.text + "' expects a finite amount");
                    }
                    const float t = std::clamp(static_cast<float>(amount), 0.0F, 1.0F);
                    const auto adjust = [t, lighten = word->id == BuiltinWordId::LightenColor](
                                             unsigned char value) {
                        const float target = lighten ? 255.0F : 0.0F;
                        return static_cast<unsigned char>(std::lround(
                            static_cast<float>(value) * (1.0F - t) + target * t));
                    };
                    const HexColor adjusted{adjust(color->r), adjust(color->g),
                                            adjust(color->b), color->a, color->has_alpha};
                    stack.erase(stack.end() - 2, stack.end());
                    stack.emplace_back(format_hex_color(adjusted, adjusted.has_alpha));
                    break;
                }
                case BuiltinWordId::Add: {
                    if (!stack.empty() && std::holds_alternative<PointLight>(stack.back())) {
                        if (candidate_lighting.point_lights.size() >= max_point_lights)
                            return fail(token, "point-light limit exceeded (" +
                                std::to_string(max_point_lights) + ")");
                        auto light = std::get<PointLight>(stack.back());
                        stack.pop_back();
                        // Apply parents inside out. Range is always in world units.
                        Transform local{};
                        local.position = light.position;
                        for (auto it = component_transforms.rbegin();
                             it != component_transforms.rend(); ++it)
                            local = compose_transform(*it, local);
                        light.position = local.position;
                        if (!std::isfinite(light.position.x) || !std::isfinite(light.position.y) ||
                            !std::isfinite(light.position.z))
                            return fail(token, "point-light position must be finite");
                        candidate_lighting.point_lights.push_back(light);
                        break;
                    }
                    if (stack.empty() || !is_construct(stack.back())) {
                        return fail(token, "'add' requires an unfinished part or component");
                    }
                    if (std::holds_alternative<ComponentInstance>(stack.back())) {
                        const ComponentInstance instance =
                            std::get<ComponentInstance>(stack.back());
                        stack.pop_back();
                        const auto definition = definitions.find(instance.name);
                        if (definition == definitions.end()) {
                            return fail(token, "component '" + instance.name + "' has no definition");
                        }
                        const std::size_t stack_size_before = stack.size();
                        if (call_depth >= limits_.max_call_depth)
                            return fail(token, "call depth limit exceeded");
                        std::unordered_map<std::string, ConstantValue> scope;
                        const auto& signature = parameters.at(instance.name);
                        for (std::size_t argument = 0; argument < signature.size(); ++argument)
                            scope.emplace(signature[argument], instance.arguments[argument]);
                        local_scopes.push_back(std::move(scope));
                        component_transforms.push_back(instance.transform);
                        const bool expanded = execute(definition->second, 0,
                                                      definition->second.tokens.size(),
                                                      call_depth + 1);
                        component_transforms.pop_back();
                        local_scopes.pop_back();
                        if (!expanded) return false;
                        if (stack.size() != stack_size_before) {
                            return fail(token, "component leaves values on the stack");
                        }
                        break;
                    }
                    Part part = std::get<Part>(stack.back());
                    stack.pop_back();
                    if (candidate.size() >= limits_.max_parts) {
                        return fail(token, "part limit exceeded");
                    }
                    if (!component_transforms.empty()) {
                        Transform combined{};
                        for (const Transform& parent : component_transforms) {
                            if (!composable_transform(combined, parent))
                                return fail(token, "component transforms require a representable rotation and scale");
                            combined = compose_transform(combined, parent);
                        }
                        if (!composable_transform(combined, part.transform))
                            return fail(token, "component transforms require a representable rotation and scale");
                        part.transform = compose_transform(combined, part.transform);
                    }
                    part.group_path = group_path;
                    candidate.add(std::move(part));
                    part_locations.emplace_back(token.line, token.column);
                    break;
                }
                case BuiltinWordId::PrimitiveParameter: {
                    double value = 0.0;
                    if (!pop_part_number(token, value)) return false;
                    Part* part = require_part(token);
                    if (!part) return false;
                    const Primitive primitive = part->primitive;
                    const std::string_view parameter = word->name;
                    const bool supported =
                        ((parameter == "corner-radius" || parameter == "bevel-segments") &&
                         (primitive == Primitive::RoundedBox || primitive == Primitive::BeveledCylinder)) ||
                        (parameter == "sides" &&
                         (primitive == Primitive::Cylinder || primitive == Primitive::BeveledCylinder ||
                          primitive == Primitive::Cone ||
                          primitive == Primitive::Torus || primitive == Primitive::Pipe ||
                          primitive == Primitive::Capsule)) ||
                        (parameter == "rings" &&
                         (primitive == Primitive::Sphere || primitive == Primitive::Torus ||
                          primitive == Primitive::Pipe)) ||
                        (parameter == "segments" && primitive == Primitive::Sphere) ||
                        (parameter == "top-radius" && primitive == Primitive::Cone) ||
                        (parameter == "major-radius" &&
                         (primitive == Primitive::Torus || primitive == Primitive::Pipe)) ||
                        (parameter == "tube-radius" &&
                         (primitive == Primitive::Torus || primitive == Primitive::Pipe ||
                          primitive == Primitive::Capsule));
                    if (!supported) {
                        return fail(token, "'" + std::string(parameter) +
                            "' has no effect on " + std::string(primitive_name(primitive)));
                    }
                    std::size_t integer = 0;
                    if (word->name == "sides" || word->name == "rings" ||
                        word->name == "segments") {
                        if (!bounded_integer(token, value, 3, 64, "a count", integer)) {
                            return false;
                        }
                        if (word->name == "sides") part->parameters.sides = integer;
                        else if (word->name == "rings") part->parameters.rings = integer;
                        else part->parameters.segments = integer;
                    } else if (word->name == "bevel-segments") {
                        if (!bounded_integer(token, value, 1, 8, "a count", integer)) {
                            return false;
                        }
                        part->parameters.bevel_segments = integer;
                    } else {
                        float radius = 0.0F;
                        if (parameter == "corner-radius" && !(value > 0.0 && value <= 0.5))
                            return fail(token, "'corner-radius' expects a radius in (0,0.5]");
                        if (!bounded_radius(token, value, "a radius", radius)) return false;
                        if (radius == 0.0F && parameter != "top-radius") {
                            return fail(token, "'" + std::string(parameter) +
                                "' requires a positive radius");
                        }
                        if (word->name == "top-radius") part->parameters.top_radius = radius;
                        else if (word->name == "major-radius") part->parameters.major_radius = radius;
                        else if (word->name == "tube-radius") part->parameters.tube_radius = radius;
                        else part->parameters.corner_radius = radius;
                    }
                    break;
                }
                case BuiltinWordId::MirrorX:
                case BuiltinWordId::MirrorY:
                case BuiltinWordId::MirrorZ: {
                    Value* target = require_target(token);
                    if (!target) return false;
                    Transform* transform = std::holds_alternative<Part>(*target)
                        ? &std::get<Part>(*target).transform
                        : &std::get<ComponentInstance>(*target).transform;
                    if (word->id == BuiltinWordId::MirrorX) transform->scale.x *= -1.0F;
                    else if (word->id == BuiltinWordId::MirrorY) transform->scale.y *= -1.0F;
                    else transform->scale.z *= -1.0F;
                    break;
                }
                case BuiltinWordId::RadialAdd: {
                    if (stack.size() < 3 || !std::holds_alternative<Part>(stack[stack.size() - 3]) ||
                        !std::holds_alternative<double>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'radial-add' expects: primitive count degrees");
                    }
                    const Part base = std::get<Part>(stack[stack.size() - 3]);
                    std::size_t count = 0;
                    if (!bounded_integer(token, std::get<double>(stack[stack.size() - 2]),
                                         1, 64, "a count", count)) return false;
                    const double degrees = std::get<double>(stack.back());
                    if (!std::isfinite(degrees) || degrees == 0.0 || std::fabs(degrees) > 360.0) {
                        return fail(token, "'radial-add' expects a non-zero angle in [-360,360]");
                    }
                    if (candidate.size() + count > limits_.max_parts) {
                        return fail(token, "part limit exceeded");
                    }
                    stack.erase(stack.end() - 3, stack.end());
                    constexpr float radians = 3.14159265358979323846F / 180.0F;
                    for (std::size_t index = 0; index < count; ++index) {
                        Part copy = base;
                        const float angle = static_cast<float>(degrees *
                            static_cast<double>(index) * radians);
                        const float cosine = std::cos(angle);
                        const float sine = std::sin(angle);
                        const Vec3 position = base.transform.position;
                        copy.transform.position = {
                            position.x * cosine + position.z * sine,
                            position.y,
                            -position.x * sine + position.z * cosine};
                        copy.transform.rotation.y += static_cast<float>(degrees * index);
                        if (count > 1) copy.name += "[radial-" + std::to_string(index) + "]";
                        copy.group_path = group_path;
                        candidate.add(std::move(copy));
                        part_locations.emplace_back(token.line, token.column);
                    }
                    break;
                }
                case BuiltinWordId::PlanarAdd: {
                    if (stack.size() < 4 || !std::holds_alternative<Part>(stack[stack.size() - 4]) ||
                        !std::holds_alternative<double>(stack[stack.size() - 3]) ||
                        !std::holds_alternative<double>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'planar-add' expects: primitive x-count z-count spacing");
                    }
                    const Part base = std::get<Part>(stack[stack.size() - 4]);
                    std::size_t x_count = 0;
                    std::size_t z_count = 0;
                    if (!bounded_integer(token, std::get<double>(stack[stack.size() - 3]),
                                         1, 16, "a count", x_count) ||
                        !bounded_integer(token, std::get<double>(stack[stack.size() - 2]),
                                         1, 16, "a count", z_count)) return false;
                    const double spacing = std::get<double>(stack.back());
                    if (!std::isfinite(spacing) || spacing <= 0.0 || spacing > 100.0) {
                        return fail(token, "'planar-add' expects spacing in (0,100]");
                    }
                    if (x_count > limits_.max_parts / z_count ||
                        candidate.size() + x_count * z_count > limits_.max_parts) {
                        return fail(token, "part limit exceeded");
                    }
                    stack.erase(stack.end() - 4, stack.end());
                    for (std::size_t z = 0; z < z_count; ++z) {
                        for (std::size_t x = 0; x < x_count; ++x) {
                            Part copy = base;
                            copy.transform.position.x +=
                                static_cast<float>(x) * static_cast<float>(spacing);
                            copy.transform.position.z +=
                                static_cast<float>(z) * static_cast<float>(spacing);
                            if (x_count * z_count > 1) {
                                copy.name += "[grid-" + std::to_string(x) + "-" +
                                             std::to_string(z) + "]";
                            }
                            copy.group_path = group_path;
                            candidate.add(std::move(copy));
                            part_locations.emplace_back(token.line, token.column);
                        }
                    }
                    break;
                }
                case BuiltinWordId::Opacity: {
                    double value = 0.0;
                    if (!pop_part_number(token, value)) return false;
                    Part* part = require_part(token);
                    if (!part) return false;
                    if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
                        return fail(token, "'opacity' expects a number in [0,1]");
                    }
                    part->opacity = static_cast<float>(value);
                    break;
                }
                case BuiltinWordId::Metallic:
                case BuiltinWordId::Roughness:
                case BuiltinWordId::Emission:
                case BuiltinWordId::Specular:
                    if (!set_part_material_value(token, word->id)) return false;
                    break;
                case BuiltinWordId::BlendMode: {
                    Part* part = require_part(token);
                    if (!part) return false;
                    if (word->name == "opaque") part->blend = BlendMode::Opaque;
                    else if (word->name == "cutout") part->blend = BlendMode::Cutout;
                    else part->blend = BlendMode::AlphaBlend;
                    break;
                }
                case BuiltinWordId::Dup:
                    if (stack.empty()) return fail(token, "'dup' requires a value");
                    stack.push_back(stack.back());
                    break;
                case BuiltinWordId::Drop:
                    if (stack.empty()) return fail(token, "'drop' requires a value");
                    stack.pop_back();
                    break;
                case BuiltinWordId::Swap:
                    if (stack.size() < 2) {
                        return fail(token, "'swap' expects two values");
                    }
                    std::swap(stack[stack.size() - 2], stack.back());
                    break;
                case BuiltinWordId::Over:
                    if (stack.size() < 2) {
                        return fail(token, "'over' expects two values");
                    }
                    stack.push_back(stack[stack.size() - 2]);
                    break;
                case BuiltinWordId::Rot:
                    if (stack.size() < 3) {
                        return fail(token, "'rot' expects three values");
                    }
                    std::rotate(stack.end() - 3, stack.end() - 2, stack.end());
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
                case BuiltinWordId::Equal:
                case BuiltinWordId::Less:
                case BuiltinWordId::Greater:
                case BuiltinWordId::LessEqual:
                case BuiltinWordId::GreaterEqual: {
                    if (stack.size() < 2 ||
                        !std::holds_alternative<double>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects: number number");
                    }
                    const double left = std::get<double>(stack[stack.size() - 2]);
                    const double right = std::get<double>(stack.back());
                    bool matches = false;
                    if (word->id == BuiltinWordId::Equal) matches = left == right;
                    else if (word->id == BuiltinWordId::Less) matches = left < right;
                    else if (word->id == BuiltinWordId::Greater) matches = left > right;
                    else if (word->id == BuiltinWordId::LessEqual) matches = left <= right;
                    else matches = left >= right;
                    stack.pop_back();
                    stack.back() = matches ? 1.0 : 0.0;
                    break;
                }
                case BuiltinWordId::Not: {
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'not' expects: number");
                    }
                    const double value = std::get<double>(stack.back());
                    stack.back() = value == 0.0 ? 1.0 : 0.0;
                    break;
                }
                case BuiltinWordId::And:
                case BuiltinWordId::Or: {
                    if (stack.size() < 2 ||
                        !std::holds_alternative<double>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects: number number");
                    }
                    const double left = std::get<double>(stack[stack.size() - 2]);
                    const double right = std::get<double>(stack.back());
                    const bool matches = word->id == BuiltinWordId::And
                        ? left != 0.0 && right != 0.0
                        : left != 0.0 || right != 0.0;
                    stack.pop_back();
                    stack.back() = matches ? 1.0 : 0.0;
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
                        std::string description = name + " ( user-defined";
                        if (component_names.contains(name)) {
                            description += " component";
                            for (const auto& parameter : parameters.at(name))
                                description += " " + parameter;
                        }
                        result.output.push_back(description + " )");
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
                        if (diagnostic.global) {
                            result.diagnostics.push_back({token.line, token.column,
                                "invalid material defaults: " + diagnostic.message});
                        } else {
                            const auto location = part_locations[diagnostic.part_index];
                            result.diagnostics.push_back({location.first, location.second,
                                "invalid part " + std::to_string(diagnostic.part_index + 1) +
                                ": " + diagnostic.message});
                        }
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
                    if (builtin_words().find(name.text) || definitions.contains(name.text)) {
                        return fail(name, "cannot define constant '" + name.text + "'");
                    }
                    if (std::holds_alternative<double>(stack.back())) {
                        constants[name.text] = std::get<double>(stack.back());
                    } else {
                        constants[name.text] = std::move(std::get<std::string>(stack.back()));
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
                case BuiltinWordId::FillColor: {
                    if (stack.empty() || !std::holds_alternative<std::string>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects a hexadecimal color");
                    }
                    const auto color = parse_hex_color(std::get<std::string>(stack.back()));
                    if (!color) {
                        return fail(token, "'" + token.text + "' expects #RRGGBB or #RRGGBBAA");
                    }
                    if (token.text == "sky-color") candidate_lighting.sky_color = *color;
                    else candidate_lighting.ground_color = *color;
                    stack.pop_back();
                    break;
                }
                case BuiltinWordId::FillIntensity:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'fill-intensity' expects a number in [0,1]");
                    }
                    if (const double intensity = std::get<double>(stack.back());
                        intensity < 0.0 || intensity > 1.0 || !std::isfinite(intensity)) {
                        return fail(token, "'fill-intensity' expects a number in [0,1]");
                    } else {
                        candidate_lighting.fill_intensity = static_cast<float>(intensity);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::RimColor: {
                    if (stack.empty() || !std::holds_alternative<std::string>(stack.back())) {
                        return fail(token, "'rim-color' expects a hexadecimal color");
                    }
                    const auto color = parse_hex_color(std::get<std::string>(stack.back()));
                    if (!color) {
                        return fail(token, "'rim-color' expects #RRGGBB or #RRGGBBAA");
                    }
                    candidate_lighting.rim_color = *color;
                    stack.pop_back();
                    break;
                }
                case BuiltinWordId::RimIntensity:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'rim-intensity' expects a number in [0,1]");
                    }
                    if (const double intensity = std::get<double>(stack.back());
                        intensity < 0.0 || intensity > 1.0 || !std::isfinite(intensity)) {
                        return fail(token, "'rim-intensity' expects a number in [0,1]");
                    } else {
                        candidate_lighting.rim_intensity = static_cast<float>(intensity);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::RimPower:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'rim-power' expects a number in [1,16]");
                    }
                    if (const double power = std::get<double>(stack.back());
                        power < 1.0 || power > 16.0 || !std::isfinite(power)) {
                        return fail(token, "'rim-power' expects a number in [1,16]");
                    } else {
                        candidate_lighting.rim_power = static_cast<float>(power);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::EffectColor: {
                    if (stack.empty() || !std::holds_alternative<std::string>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects a hexadecimal color");
                    }
                    const auto color = parse_hex_color(std::get<std::string>(stack.back()));
                    if (!color) {
                        return fail(token, "'" + token.text + "' expects #RRGGBB or #RRGGBBAA");
                    }
                    if (token.text == "outline-color") candidate_effects.outline_color = *color;
                    else candidate_effects.shadow_color = *color;
                    stack.pop_back();
                    break;
                }
                case BuiltinWordId::OutlineWidth:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'outline-width' expects a number in [0,0.25]");
                    }
                    if (const double width = std::get<double>(stack.back());
                        width < 0.0 || width > 0.25 || !std::isfinite(width)) {
                        return fail(token, "'outline-width' expects a number in [0,0.25]");
                    } else {
                        candidate_effects.outline_width = static_cast<float>(width);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::ShadowOpacity:
                case BuiltinWordId::Occlusion:
                case BuiltinWordId::CastShadow:
                case BuiltinWordId::ShadowSoftness: {
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'" + token.text + "' expects a number in [0,1]");
                    }
                    const double value = std::get<double>(stack.back());
                    if (value < 0.0 || value > 1.0 || !std::isfinite(value)) {
                        return fail(token, "'" + token.text + "' expects a number in [0,1]");
                    }
                    if (word->id == BuiltinWordId::ShadowOpacity) {
                        candidate_effects.shadow_opacity = static_cast<float>(value);
                    } else if (word->id == BuiltinWordId::CastShadow) {
                        candidate_effects.cast_shadow = static_cast<float>(value);
                    } else if (word->id == BuiltinWordId::Occlusion) {
                        candidate_effects.occlusion = static_cast<float>(value);
                    } else {
                        candidate_effects.shadow_softness = static_cast<float>(value);
                    }
                    stack.pop_back();
                    break;
                }
                case BuiltinWordId::CameraVector: {
                    Vec3 value;
                    if (!pop_camera_vec3(token, value)) return false;
                    if (token.text == "camera-position") candidate_camera.position = value;
                    else if (token.text == "camera-target") candidate_camera.target = value;
                    else candidate_camera.up = value;
                    break;
                }
                case BuiltinWordId::CameraFov:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'camera-fov' expects degrees in [1,179]");
                    }
                    if (const double value = std::get<double>(stack.back());
                        !std::isfinite(value) || value < 1.0 || value > 179.0) {
                        return fail(token, "'camera-fov' expects degrees in [1,179]");
                    } else {
                        candidate_camera.fovy = static_cast<float>(value);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::CameraZoom:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'camera-zoom' expects a value in [1,250]");
                    }
                    if (const double value = std::get<double>(stack.back());
                        !std::isfinite(value) || value < 1.0 || value > 250.0) {
                        return fail(token, "'camera-zoom' expects a value in [1,250]");
                    } else {
                        candidate_camera.zoom = static_cast<float>(value);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::CameraOrbit:
                    if (stack.size() < 3 ||
                        !std::holds_alternative<double>(stack[stack.size() - 3]) ||
                        !std::holds_alternative<double>(stack[stack.size() - 2]) ||
                        !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'camera-orbit' expects yaw pitch distance");
                    }
                    if (const double yaw = std::get<double>(stack[stack.size() - 3]),
                        pitch = std::get<double>(stack[stack.size() - 2]),
                        distance = std::get<double>(stack.back());
                        !std::isfinite(yaw) || !std::isfinite(pitch) ||
                        !std::isfinite(distance) || std::fabs(yaw) > 360.0 ||
                        pitch < -89.0 || pitch > 89.0 || distance < 1.0 ||
                        distance > 250.0) {
                        return fail(token, "'camera-orbit' expects yaw [-360,360], pitch [-89,89], distance [1,250]");
                    } else {
                        constexpr double radians = 3.14159265358979323846 / 180.0;
                        const double yaw_radians = yaw * radians;
                        const double pitch_radians = pitch * radians;
                        candidate_camera.position = {
                            candidate_camera.target.x + static_cast<float>(
                                distance * std::cos(pitch_radians) * std::sin(yaw_radians)),
                            candidate_camera.target.y + static_cast<float>(
                                distance * std::sin(pitch_radians)),
                            candidate_camera.target.z + static_cast<float>(
                                distance * std::cos(pitch_radians) * std::cos(yaw_radians))};
                        stack.erase(stack.end() - 3, stack.end());
                    }
                    break;
                case BuiltinWordId::Capture:
                    if (!stack.empty()) {
                        return fail(token, "'capture' requires an empty stack");
                    }
                    if (result.captures.size() >= limits_.max_captures) {
                        return fail(token, "capture limit exceeded");
                    }
                    result.captures.push_back(
                        CaptureSnapshot{candidate, candidate_camera_mode,
                                        candidate_lighting, candidate_effects, candidate_camera,
                                        candidate_framing});
                    break;
                case BuiltinWordId::FrameMode:
                    candidate_framing.fit = true;
                    break;
                case BuiltinWordId::FramePadding:
                    if (stack.empty() || !std::holds_alternative<double>(stack.back())) {
                        return fail(token, "'frame-padding' expects a value in [1,4]");
                    }
                    if (const double value = std::get<double>(stack.back());
                        !std::isfinite(value) || value < 1.0 || value > 4.0) {
                        return fail(token, "'frame-padding' expects a value in [1,4]");
                    } else {
                        candidate_framing.padding = static_cast<float>(value);
                        stack.pop_back();
                    }
                    break;
                case BuiltinWordId::FrameAnchor:
                    if (token.text == "anchor-center") {
                        candidate_framing.anchor = AssetAnchor::Center;
                    } else if (token.text == "anchor-bottom") {
                        candidate_framing.anchor = AssetAnchor::BottomCenter;
                    } else {
                        Vec3 anchor;
                        if (!pop_camera_vec3(token, anchor)) return false;
                        candidate_framing.anchor = AssetAnchor::Custom;
                        candidate_framing.custom_anchor = anchor;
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
            ? Token{TokenKind::Word, "", 0, 1, 1, 0, 0}
            : prepared_program->tokens.back();
        fail(end, "'group' is missing 'end-group'");
        return result;
    }

    if (!stack.empty()) {
        const Token& end = prepared_program->tokens.empty()
            ? Token{TokenKind::Word, "", 0, 1, 1, 0, 0}
            : prepared_program->tokens.back();
        fail(end, "evaluation ended with values or an unfinished primitive on the stack");
        return result;
    }
    for (const ModelDiagnostic& diagnostic : candidate.validate()) {
        if (diagnostic.global) {
            const Token& token = prepared_program->tokens.empty()
                ? Token{TokenKind::Word, "", 0, 1, 1, 0, 0}
                : prepared_program->tokens.back();
            result.diagnostics.push_back({token.line, token.column,
                "invalid material defaults: " + diagnostic.message});
        } else {
            const auto location = part_locations[diagnostic.part_index];
            result.diagnostics.push_back({location.first, location.second, "invalid part " +
                std::to_string(diagnostic.part_index + 1) + ": " + diagnostic.message});
        }
    }
    if (result.ok()) {
        output.swap(candidate);
        result.camera_mode = candidate_camera_mode;
        result.lighting = candidate_lighting;
        result.effects = candidate_effects;
        result.camera = candidate_camera;
        result.framing = candidate_framing;
    }
    return result;
}

EvaluationResult Interpreter::evaluate_file(const std::filesystem::path& path,
                                            ModelDocument& output) const {
    return evaluate_file(path, output, CancellationToken{});
}

EvaluationResult Interpreter::evaluate_file(const std::filesystem::path& path,
                                            ModelDocument& output,
                                            const CancellationToken& cancellation) const {
    EvaluationResult result;
    auto expanded = expand_imports(path, limits_, cancellation);
    if (!expanded) {
        result.diagnostics.push_back({1, 1, "import expansion failed"});
        return result;
    }
    result.dependencies = expanded->dependencies;
    if (expanded->error) {
        result.diagnostics.push_back(std::move(*expanded->error));
        return result;
    }
    EvaluationResult evaluated = evaluate(expanded->source, output, cancellation);
    evaluated.dependencies = std::move(result.dependencies);
    return evaluated;
}

EvaluationResult evaluate(std::string_view source, ModelDocument& output,
                          InterpreterLimits limits) {
    return Interpreter(limits).evaluate(source, output);
}

} // namespace threedshit
