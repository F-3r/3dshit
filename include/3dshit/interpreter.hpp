#pragma once

#include "3dshit/model.hpp"

#include <cstddef>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace threedshit {

inline constexpr std::size_t current_language_version = 1;

struct Diagnostic {
    std::size_t line{1};
    std::size_t column{1};
    std::string message;
};

// A cooperative cancellation request shared by an evaluation caller and the
// interpreter. Cancellation is deliberately cooperative: the interpreter
// checks it at bounded work units and returns a diagnostic without replacing
// the caller's last valid model.
class CancellationToken {
public:
    CancellationToken();

    void request_cancel() const noexcept;
    [[nodiscard]] bool is_cancelled() const noexcept;

private:
    std::shared_ptr<std::atomic_bool> requested_;
};

// Editor/runtime metadata produced by evaluation. This intentionally lives
// beside the interpreter result rather than in ModelDocument: camera state is
// a viewport concern, not part of the authored model format.
enum class ViewportCameraMode {
    OrbitPerspective,
    OrbitOrthographic,
    FixedPerspective,
    FixedOrthographic,
};

[[nodiscard]] std::string_view viewport_camera_mode_name(
    ViewportCameraMode mode) noexcept;

// Renderer metadata produced by evaluation. Like camera state, lighting is
// deliberately kept out of ModelDocument so a model remains portable and
// independent of raylib. The direction points from a surface toward the sun
// and is normalized by the interpreter. The default is the exactly normalized
// overhead direction, which keeps files without lighting words deterministic.
struct ViewportLighting {
    Vec3 direction{0.0F, 1.0F, 0.0F};
    float intensity{1.0F};

    friend bool operator==(const ViewportLighting&, const ViewportLighting&) = default;
};

struct EvaluationResult {
    // Set after language selection succeeds. It is null when tokenization or a
    // language declaration fails before a compatible version can be selected.
    std::optional<std::size_t> language_version;
    std::vector<Diagnostic> diagnostics;
    std::vector<std::string> output;
    // Present only after the complete source evaluates successfully.
    std::optional<ViewportCameraMode> camera_mode;
    // Present only after the complete source evaluates successfully.
    std::optional<ViewportLighting> lighting;

    [[nodiscard]] bool ok() const noexcept { return diagnostics.empty(); }
    explicit operator bool() const noexcept { return ok(); }
};

struct InterpreterLimits {
    std::size_t max_tokens{16'384};
    std::size_t max_stack_depth{1'024};
    std::size_t max_parts{4'096};
    std::size_t max_string_bytes{16'384};
    std::size_t max_instructions{65'536};
    std::size_t max_call_depth{64};
    std::size_t max_loop_iterations{4'096};
    std::size_t max_loop_depth{64};
    std::size_t max_group_depth{64};
    std::size_t max_control_depth{64};
    // Kept last so existing positional limit configurations remain valid.
    std::size_t max_source_bytes{1'048'576};
};

class Interpreter {
public:
    explicit Interpreter(InterpreterLimits limits = {});

    // On success, replaces output with a newly evaluated document. On failure,
    // output is unchanged.
    [[nodiscard]] EvaluationResult evaluate(std::string_view source,
                                            ModelDocument& output) const;
    [[nodiscard]] EvaluationResult evaluate(std::string_view source,
                                            ModelDocument& output,
                                            const CancellationToken& cancellation) const;

    [[nodiscard]] const InterpreterLimits& limits() const noexcept;

private:
    InterpreterLimits limits_;
};

[[nodiscard]] EvaluationResult evaluate(std::string_view source,
                                        ModelDocument& output,
                                        InterpreterLimits limits = {});

} // namespace threedshit
