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
    }
    return "unknown";
}

PartCatalog::PartCatalog() noexcept
    : definitions_{{
          {Primitive::Cube, "cube"},
          {Primitive::Wedge, "wedge"},
          {Primitive::Cylinder, "cylinder"},
          {Primitive::Cone, "cone"},
          {Primitive::Sphere, "sphere"},
          {Primitive::Plane, "plane"},
      }} {}

const PartDefinition* PartCatalog::find(std::string_view word) const noexcept {
    for (const PartDefinition& definition : definitions_) {
        if (definition.word == word) return &definition;
    }
    return nullptr;
}

const std::array<PartDefinition, 6>& PartCatalog::definitions() const noexcept {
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

PartId ModelDocument::add(Part part) {
    if (next_id_ == std::numeric_limits<PartId>::max()) return 0;
    part.id = next_id_++;
    parts_.push_back(std::move(part));
    return parts_.back().id;
}

void ModelDocument::clear() noexcept {
    parts_.clear();
    next_id_ = 1;
}

void ModelDocument::swap(ModelDocument& other) noexcept {
    parts_.swap(other.parts_);
    std::swap(next_id_, other.next_id_);
}

std::vector<ModelDiagnostic> ModelDocument::validate() const {
    std::vector<ModelDiagnostic> diagnostics;
    auto finite = [](float value) { return std::isfinite(value); };
    auto finite_vec = [&](const Vec3& value) {
        return finite(value.x) && finite(value.y) && finite(value.z);
    };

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
        if (!finite(part.color.r) || !finite(part.color.g) ||
            !finite(part.color.b) || !finite(part.color.a) ||
            part.color.r < 0.0F || part.color.r > 1.0F ||
            part.color.g < 0.0F || part.color.g > 1.0F ||
            part.color.b < 0.0F || part.color.b > 1.0F ||
            part.color.a < 0.0F || part.color.a > 1.0F) {
            diagnostics.push_back({"color components must be finite and in [0, 1]", i});
        }
    }
    return diagnostics;
}

void swap(ModelDocument& left, ModelDocument& right) noexcept { left.swap(right); }

} // namespace threedshit
