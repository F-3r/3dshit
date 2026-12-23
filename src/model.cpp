#include "3dshit/model.hpp"

#include <cmath>
#include <limits>
#include <utility>

namespace threedshit {

std::string_view primitive_name(Primitive primitive) noexcept {
    switch (primitive) {
    case Primitive::Cube: return "cube";
    case Primitive::Wedge: return "wedge";
    case Primitive::Cylinder: return "cylinder";
    case Primitive::Cone: return "cone";
    case Primitive::Sphere: return "sphere";
    case Primitive::Plane: return "plane";
    case Primitive::Torus: return "torus";
    case Primitive::Capsule: return "capsule";
    case Primitive::Pipe: return "pipe";
    case Primitive::RoundedBox: return "rounded-box";
    case Primitive::BeveledCylinder: return "beveled-cylinder";
    }
    return "unknown";
}

std::string_view blend_mode_name(BlendMode mode) noexcept {
    switch (mode) {
    case BlendMode::Opaque: return "opaque";
    case BlendMode::Cutout: return "cutout";
    case BlendMode::AlphaBlend: return "alpha-blend";
    }
    return "opaque";
}

PrimitiveParameters primitive_default_parameters(Primitive primitive) noexcept {
    switch (primitive) {
    case Primitive::Cone:
        return {20, 0, 0, 0.0F, 0.0F, 0.0F, 0.0F, 0};
    case Primitive::Cylinder:
        return {20, 0, 0, 0.0F, 0.0F, 0.0F, 0.0F, 0};
    case Primitive::Sphere:
        return {0, 16, 16, 0.0F, 0.0F, 0.0F, 0.0F, 0};
    case Primitive::Torus:
        return {24, 12, 0, 0.0F, 0.65F, 0.22F, 0.0F, 0};
    case Primitive::Capsule:
        return {16, 8, 0, 0.0F, 0.0F, 0.28F, 0.0F, 0};
    case Primitive::Pipe:
        return {20, 0, 0, 0.0F, 0.55F, 0.18F, 0.0F, 0};
    case Primitive::BeveledCylinder:
        return {24, 0, 0, 0.0F, 0.0F, 0.0F, 0.14F, 3};
    case Primitive::RoundedBox:
        return {0, 0, 0, 0.0F, 0.0F, 0.0F, 0.18F, 2};
    case Primitive::Cube:
    case Primitive::Wedge:
    case Primitive::Plane:
        return {};
    }
    return {};
}

PartCatalog::PartCatalog() noexcept
    : definitions_{{
          {Primitive::Cube, "cube"},
          {Primitive::Wedge, "wedge"},
          {Primitive::Cylinder, "cylinder"},
          {Primitive::Cone, "cone"},
          {Primitive::Sphere, "sphere"},
          {Primitive::Plane, "plane"},
          {Primitive::Torus, "torus"},
          {Primitive::Capsule, "capsule"},
          {Primitive::Pipe, "pipe"},
          {Primitive::RoundedBox, "rounded-box"},
          {Primitive::BeveledCylinder, "beveled-cylinder"},
      }} {}

const PartDefinition* PartCatalog::find(std::string_view word) const noexcept {
    for (const PartDefinition& definition : definitions_) {
        if (definition.word == word) return &definition;
    }
    return nullptr;
}

const std::array<PartDefinition, primitive_count>& PartCatalog::definitions() const noexcept {
    return definitions_;
}

const std::vector<Part>& ModelDocument::parts() const noexcept { return parts_; }
std::size_t ModelDocument::size() const noexcept { return parts_.size(); }
bool ModelDocument::empty() const noexcept { return parts_.empty(); }

const Part* ModelDocument::find(PartId id) const noexcept {
    for (const Part& part : parts_) {
        if (part.id == id) return &part;
    }
    return nullptr;
}

const MaterialStyle& ModelDocument::material_default() const noexcept {
    return material_default_;
}

PartId ModelDocument::add(Part part) {
    if (next_id_ == std::numeric_limits<PartId>::max()) return 0;
    part.id = next_id_++;
    parts_.push_back(std::move(part));
    return parts_.back().id;
}

void ModelDocument::set_material_default(MaterialStyle style) noexcept {
    material_default_ = style;
}

void ModelDocument::clear() noexcept {
    parts_.clear();
    next_id_ = 1;
    material_default_ = {};
}

void ModelDocument::swap(ModelDocument& other) noexcept {
    parts_.swap(other.parts_);
    std::swap(next_id_, other.next_id_);
    std::swap(material_default_, other.material_default_);
}

std::vector<ModelDiagnostic> ModelDocument::validate() const {
    std::vector<ModelDiagnostic> diagnostics;
    auto finite = [](float value) { return std::isfinite(value); };
    auto finite_vec = [&](const Vec3& value) {
        return finite(value.x) && finite(value.y) && finite(value.z);
    };
    const auto valid_material = [&](const MaterialStyle& material) {
        return finite(material.metallic) && finite(material.roughness) &&
               finite(material.specular) && finite(material.opacity) &&
               material.metallic >= 0.0F &&
               material.metallic <= 1.0F && material.roughness >= 0.0F &&
               material.roughness <= 1.0F && material.specular >= 0.0F &&
               material.specular <= 1.0F && material.opacity >= 0.0F &&
               material.opacity <= 1.0F && finite(material.emission) &&
               material.emission >= 0.0F && material.emission <= 1.0F;
    };
    const auto valid_parameters = [](const Part& part) {
        const PrimitiveParameters defaults = primitive_default_parameters(part.primitive);
        const auto bounded_count = [](std::uint32_t value) {
            return value == 0 || (value >= 3 && value <= 64);
        };
        const auto finite_nonnegative = [](float value) {
            return std::isfinite(value) && value >= 0.0F && value <= 4.0F;
        };
        if (!bounded_count(part.parameters.sides) ||
            !bounded_count(part.parameters.rings) ||
            !bounded_count(part.parameters.segments) ||
            part.parameters.bevel_segments > 8 || part.parameters.corner_radius > 0.5F ||
            !finite_nonnegative(part.parameters.top_radius) ||
            !finite_nonnegative(part.parameters.major_radius) ||
            !finite_nonnegative(part.parameters.tube_radius) ||
            !finite_nonnegative(part.parameters.corner_radius)) {
            return false;
        }
        if (part.parameters == PrimitiveParameters{}) return true;
        // Family-specific defaults are accepted as a compact representation;
        // a zero field means the renderer should use this primitive's default.
        (void)defaults;
        return true;
    };

    if (!valid_material(material_default_)) {
        diagnostics.push_back({"material defaults must be finite and in [0, 1]", 0, true});
    }

    PartId expected_id = 1;
    for (std::size_t i = 0; i < parts_.size(); ++i) {
        const Part& part = parts_[i];
        if (part.id != expected_id++) {
            diagnostics.push_back({"part IDs are not contiguous and stable", i});
        }
        for (const std::string& group_name : part.group_path) {
            if (group_name.empty()) {
                diagnostics.push_back({"group names must not be empty", i});
                break;
            }
        }
        if (!finite_vec(part.transform.position) ||
            !finite_vec(part.transform.rotation) ||
            !finite_vec(part.transform.scale) ||
            !finite_vec(part.transform.pivot)) {
            diagnostics.push_back({"transform contains a non-finite value", i});
        }
        if (!valid_parameters(part)) {
            diagnostics.push_back({"primitive parameters are out of bounds", i});
        }
        if (!finite(part.opacity) || part.opacity < 0.0F || part.opacity > 1.0F) {
            diagnostics.push_back({"opacity must be finite and in [0, 1]", i});
        }
        if (!finite(part.color.r) || !finite(part.color.g) ||
            !finite(part.color.b) || !finite(part.color.a) ||
            part.color.r < 0.0F || part.color.r > 1.0F ||
            part.color.g < 0.0F || part.color.g > 1.0F ||
            part.color.b < 0.0F || part.color.b > 1.0F ||
            part.color.a < 0.0F || part.color.a > 1.0F) {
            diagnostics.push_back({"color components must be finite and in [0, 1]", i});
        }
        if (part.material_override && !valid_material(*part.material_override)) {
            diagnostics.push_back({"material components must be finite and in [0, 1]", i});
        }
    }
    return diagnostics;
}

void swap(ModelDocument& left, ModelDocument& right) noexcept { left.swap(right); }

} // namespace threedshit
