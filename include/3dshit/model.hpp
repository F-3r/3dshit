#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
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
};

using PrimitiveType = Primitive;
using Vector3 = Vec3;

[[nodiscard]] std::string_view primitive_name(Primitive primitive) noexcept;

struct PartDefinition {
    Primitive primitive;
    std::string_view word;
};

class PartCatalog {
public:
    PartCatalog() noexcept;

    [[nodiscard]] const PartDefinition* find(std::string_view word) const noexcept;
    [[nodiscard]] const std::array<PartDefinition, 6>& definitions() const noexcept;

private:
    std::array<PartDefinition, 6> definitions_;
};

struct Part {
    PartId id{};
    Primitive primitive{Primitive::Cube};
    std::string name{};
    std::vector<std::string> group_path{};
    Transform transform{};
    Color color{};

    friend bool operator==(const Part&, const Part&) = default;
};

struct ModelDiagnostic {
    std::string message;
    std::size_t part_index{};
};

class ModelDocument {
public:
    [[nodiscard]] const std::vector<Part>& parts() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] const Part* find(PartId id) const noexcept;

    // Assigns a stable, monotonically increasing ID owned by this model.
    PartId add(Part part);
    void clear() noexcept;
    void swap(ModelDocument& other) noexcept;

    [[nodiscard]] std::vector<ModelDiagnostic> validate() const;

private:
    std::vector<Part> parts_;
    PartId next_id_{1};
};

void swap(ModelDocument& left, ModelDocument& right) noexcept;

} // namespace threedshit

namespace shit3d = threedshit;
