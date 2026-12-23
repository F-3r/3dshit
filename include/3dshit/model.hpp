#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace threedshit {

using PartId = std::uint64_t;

struct Vec3 {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};

    friend bool operator==(const Vec3&, const Vec3&) = default;
};

struct Color {
    float r{1.0F};
    float g{1.0F};
    float b{1.0F};
    float a{1.0F};

    friend bool operator==(const Color&, const Color&) = default;
};

// Renderer-independent surface controls. These values deliberately describe
// material response rather than raylib resources, textures, or shader state.
// The defaults are a restrained soft-plastic surface: non-metallic, moderately
// rough, and with a low specular response.
struct MaterialStyle {
    float metallic{0.0F};
    float roughness{0.5F};
    float specular{0.25F};
    float opacity{1.0F};
    float emission{0.0F};

    friend bool operator==(const MaterialStyle&, const MaterialStyle&) = default;
};

enum class BlendMode {
    Opaque,
    Cutout,
    AlphaBlend,
};

[[nodiscard]] std::string_view blend_mode_name(BlendMode mode) noexcept;

struct Transform {
    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{1.0F, 1.0F, 1.0F};
    Vec3 pivot{};

    friend bool operator==(const Transform&, const Transform&) = default;
};

enum class Primitive {
    Cube,
    Wedge,
    Cylinder,
    Cone,
    Sphere,
    Plane,
    Torus,
    Capsule,
    Pipe,
    RoundedBox,
    BeveledCylinder,
};

inline constexpr std::size_t primitive_count = static_cast<std::size_t>(Primitive::BeveledCylinder) + 1;

using PrimitiveType = Primitive;
using Vector3 = Vec3;

[[nodiscard]] std::string_view primitive_name(Primitive primitive) noexcept;

// Bounded, renderer-independent geometry controls. Zero means "use the
// primitive default" for family-specific integer controls. The interpreter
// validates the bounds before a Part reaches the document, while the model
// validation keeps the invariant true for programmatic callers as well.
struct PrimitiveParameters {
    std::uint32_t sides{0};
    std::uint32_t rings{0};
    std::uint32_t segments{0};
    float top_radius{0.0F};
    float major_radius{0.0F};
    float tube_radius{0.0F};
    float corner_radius{0.0F};
    std::uint32_t bevel_segments{0};

    friend bool operator==(const PrimitiveParameters&, const PrimitiveParameters&) = default;
};

[[nodiscard]] PrimitiveParameters primitive_default_parameters(Primitive primitive) noexcept;

struct PartDefinition {
    Primitive primitive;
    std::string_view word;
};

class PartCatalog {
public:
    PartCatalog() noexcept;

    [[nodiscard]] const PartDefinition* find(std::string_view word) const noexcept;
    [[nodiscard]] const std::array<PartDefinition, primitive_count>& definitions() const noexcept;

private:
    std::array<PartDefinition, primitive_count> definitions_;
};

struct Part {
    PartId id{};
    Primitive primitive{Primitive::Cube};
    std::string name{};
    std::vector<std::string> group_path{};
    Transform transform{};
    PrimitiveParameters parameters{};
    Color color{};
    float opacity{1.0F};
    BlendMode blend{BlendMode::Opaque};
    // Reserved for future per-part material words. It is intentionally
    // optional so the global document default remains the common path.
    std::optional<MaterialStyle> material_override{};

    friend bool operator==(const Part&, const Part&) = default;
};

struct ModelDiagnostic {
    std::string message;
    std::size_t part_index{};
    bool global{false};
};

class ModelDocument {
public:
    [[nodiscard]] const std::vector<Part>& parts() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] const Part* find(PartId id) const noexcept;
    [[nodiscard]] const MaterialStyle& material_default() const noexcept;

    // Assigns a stable, monotonically increasing ID owned by this model.
    PartId add(Part part);
    void set_material_default(MaterialStyle style) noexcept;
    void clear() noexcept;
    void swap(ModelDocument& other) noexcept;

    [[nodiscard]] std::vector<ModelDiagnostic> validate() const;

private:
    std::vector<Part> parts_;
    PartId next_id_{1};
    MaterialStyle material_default_{};
};

void swap(ModelDocument& left, ModelDocument& right) noexcept;

} // namespace threedshit

namespace shit3d = threedshit;
