#include "3dshit/live_app.hpp"

#include "3dshit/file_watcher.hpp"
#include "3dshit/evaluation_worker.hpp"
#include "3dshit/viewport_camera.hpp"

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <system_error>
#include <string>
#include <utility>

namespace threedshit {
namespace {

::Color ray_color(const Color& color) {
    auto channel = [](float value) {
        return static_cast<unsigned char>(std::clamp(value, 0.0F, 1.0F) * 255.0F + 0.5F);
    };
    return {channel(color.r), channel(color.g), channel(color.b), channel(color.a)};
}

Vec3 rotate_normal(Vec3 normal, const Vec3& rotation) {
    constexpr float degrees_to_radians = 3.14159265358979323846F / 180.0F;
    const float x = rotation.x * degrees_to_radians;
    const float y = rotation.y * degrees_to_radians;
    const float z = rotation.z * degrees_to_radians;
    const float sin_x = std::sin(x), cos_x = std::cos(x);
    const float sin_y = std::sin(y), cos_y = std::cos(y);
    const float sin_z = std::sin(z), cos_z = std::cos(z);

    // Match the renderer's Z/Y/X transform order for the representative
    // upward-facing surface normal used by the simple flat-color shader.
    const Vec3 after_x{normal.x, normal.y * cos_x - normal.z * sin_x,
                       normal.y * sin_x + normal.z * cos_x};
    const Vec3 after_y{after_x.x * cos_y + after_x.z * sin_y, after_x.y,
                       -after_x.x * sin_y + after_x.z * cos_y};
    return {after_y.x * cos_z - after_y.y * sin_z,
            after_y.x * sin_z + after_y.y * cos_z, after_y.z};
}

::Color shaded_color(const Part& part, const ViewportLighting& lighting) {
    const Vec3 normal = rotate_normal({0.0F, 1.0F, 0.0F}, part.transform.rotation);
    const float dot = normal.x * lighting.direction.x +
                      normal.y * lighting.direction.y +
                      normal.z * lighting.direction.z;
    const float lambert = std::max(0.0F, dot);
    // Keep an ambient floor so zero intensity remains legible while the
    // authored direction and intensity still have a clear visual effect. This
    // is intentionally a deterministic per-part tint using one representative
    // up-facing normal; it is not a full per-face material/light simulation.
    const float shade = 0.25F + 0.75F * lighting.intensity * lambert;
    Color lit = part.color;
    lit.r *= shade;
    lit.g *= shade;
    lit.b *= shade;
    return ray_color(lit);
}

// The immediate-mode raylib helpers rebuild the same unit primitive vertices
// for every part on every frame. Keep one uploaded mesh for each primitive
// whose geometry is already provided by raylib, then reuse it with a per-part
// transform and color. Wedges remain on the immediate path because their
// small custom mesh is defined locally below. This cache owns only renderer
// resources; ModelDocument remains raylib-independent.
class PrimitiveMeshCache {
public:
    PrimitiveMeshCache() = default;
    PrimitiveMeshCache(const PrimitiveMeshCache&) = delete;
    PrimitiveMeshCache& operator=(const PrimitiveMeshCache&) = delete;

    ~PrimitiveMeshCache() { unload(); }

    bool initialize() {
        if (initialized_) return true;

        const auto store = [this](Primitive primitive, Mesh mesh) {
            const std::size_t index = primitive_index(primitive);
            meshes_[index] = mesh;
            // GenMesh* transfers a result to this cache even when GPU upload
            // is incomplete. Keep ownership independent from usability so a
            // partial initialization can release every returned mesh.
            owned_[index] = true;
            usable_[index] = mesh_is_usable(mesh);
            TraceLog(LOG_INFO, "RENDER: primitive mesh upload (%s)",
                     primitive_label(primitive));
        };

        store(Primitive::Cube, GenMeshCube(1.0F, 1.0F, 1.0F));
        store(Primitive::Cylinder, GenMeshCylinder(0.5F, 1.0F, 20));
        store(Primitive::Cone, GenMeshCone(0.5F, 1.0F, 20));
        store(Primitive::Sphere, GenMeshSphere(0.5F, 16, 16));
        store(Primitive::Plane, GenMeshCube(1.0F, 0.02F, 1.0F));

        for (const Primitive primitive : {Primitive::Cube, Primitive::Cylinder,
                                          Primitive::Cone, Primitive::Sphere,
                                          Primitive::Plane}) {
            const std::size_t index = primitive_index(primitive);
            if (usable_[index]) continue;
            TraceLog(LOG_WARNING, "RENDER: primitive mesh unavailable (%s)",
                     primitive_label(primitive));
        }

        material_ = LoadMaterialDefault();
        material_loaded_ = material_.maps != nullptr && material_.shader.id != 0;
        material_owned_ = true;
        initialized_ = true;
        std::size_t loaded_count = 0;
        for (const bool usable : usable_) loaded_count += usable ? 1U : 0U;
        TraceLog(loaded_count == 5U && material_loaded_ ? LOG_INFO : LOG_WARNING,
                 "RENDER: primitive mesh cache ready (%zu reusable meshes)",
                 loaded_count);
        if (loaded_count != 5U || !material_loaded_) {
            unload();
            return false;
        }
        return true;
    }

    void unload() {
        for (std::size_t index = 0; index < meshes_.size(); ++index) {
            if (owned_[index]) {
                TraceLog(LOG_INFO, "RENDER: primitive mesh unload (%zu)", index);
                UnloadMesh(meshes_[index]);
            }
            owned_[index] = false;
            usable_[index] = false;
        }
        if (material_owned_) UnloadMaterial(material_);
        material_owned_ = false;
        material_loaded_ = false;
        initialized_ = false;
    }

    [[nodiscard]] const Mesh* mesh_for(Primitive primitive) const noexcept {
        if (!material_loaded_ || !is_valid_primitive(primitive)) return nullptr;
        const std::size_t index = primitive_index(primitive);
        return usable_[index] ? &meshes_[index] : nullptr;
    }

    [[nodiscard]] Material material_for(::Color color) const noexcept {
        Material material = material_;
        if (material.maps != nullptr) material.maps[MATERIAL_MAP_DIFFUSE].color = color;
        return material;
    }

private:
    static constexpr std::size_t primitive_count = 6;

    static constexpr bool is_valid_primitive(Primitive primitive) noexcept {
        return static_cast<std::size_t>(primitive) < primitive_count;
    }

    static constexpr std::size_t primitive_index(Primitive primitive) noexcept {
        return static_cast<std::size_t>(primitive);
    }

    static bool mesh_is_usable(const Mesh& mesh) noexcept {
        // A VAO is optional in raylib. The VBO fallback is usable when the
        // position buffer exists, so do not reject valid vaoId == 0 meshes.
        return mesh.vertexCount > 0 && mesh.vboId != nullptr &&
               (mesh.vaoId > 0 || mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION] > 0);
    }

    static const char* primitive_label(Primitive primitive) noexcept {
        switch (primitive) {
        case Primitive::Cube: return "cube";
        case Primitive::Cylinder: return "cylinder";
        case Primitive::Cone: return "cone";
        case Primitive::Sphere: return "sphere";
        case Primitive::Plane: return "plane";
        case Primitive::Wedge: break;
        }
        return "unknown";
    }

    std::array<Mesh, primitive_count> meshes_{};
    std::array<bool, primitive_count> owned_{};
    std::array<bool, primitive_count> usable_{};
    Material material_{};
    bool initialized_{false};
    bool material_owned_{false};
    bool material_loaded_{false};
};

Matrix part_transform(const Transform& transform) {
    constexpr float degrees_to_radians = 3.14159265358979323846F / 180.0F;
    Matrix result = MatrixIdentity();
    const auto append = [&result](Matrix next) {
        // rlTranslatef/rlRotatef/rlScalef pre-multiply the current matrix.
        // Preserve that order for DrawMesh, whose transform is supplied as a
        // complete model matrix rather than built on rlgl's matrix stack.
        result = MatrixMultiply(next, result);
    };
    append(MatrixTranslate(transform.position.x, transform.position.y,
                           transform.position.z));
    append(MatrixTranslate(transform.pivot.x, transform.pivot.y, transform.pivot.z));
    append(MatrixRotateZ(transform.rotation.z * degrees_to_radians));
    append(MatrixRotateY(transform.rotation.y * degrees_to_radians));
    append(MatrixRotateX(transform.rotation.x * degrees_to_radians));
    append(MatrixScale(transform.scale.x, transform.scale.y, transform.scale.z));
    append(MatrixTranslate(-transform.pivot.x, -transform.pivot.y, -transform.pivot.z));
    return result;
}

void draw_wedge(::Color color) {
    // Unit triangular prism: a useful low-poly wedge without owning a GPU mesh.
    const ::Vector3 a{-0.5F, -0.5F, -0.5F}, b{0.5F, -0.5F, -0.5F};
    const ::Vector3 c{-0.5F, 0.5F, -0.5F}, d{-0.5F, -0.5F, 0.5F};
    const ::Vector3 e{0.5F, -0.5F, 0.5F}, f{-0.5F, 0.5F, 0.5F};
    DrawTriangle3D(a, c, b, color);
    DrawTriangle3D(d, e, f, color);
    DrawTriangle3D(a, b, e, color); DrawTriangle3D(a, e, d, color);
    DrawTriangle3D(a, d, f, color); DrawTriangle3D(a, f, c, color);
    DrawTriangle3D(c, f, e, color); DrawTriangle3D(c, e, b, color);
}

void draw_part(const Part& part, const ViewportLighting& lighting,
               const PrimitiveMeshCache& mesh_cache) {
    const Transform& t = part.transform;
    const ::Color color = shaded_color(part, lighting);
    if (const Mesh* mesh = mesh_cache.mesh_for(part.primitive)) {
        DrawMesh(*mesh, mesh_cache.material_for(color), part_transform(t));
        return;
    }
    rlPushMatrix();
    rlTranslatef(t.position.x, t.position.y, t.position.z);
    rlTranslatef(t.pivot.x, t.pivot.y, t.pivot.z);
    rlRotatef(t.rotation.z, 0.0F, 0.0F, 1.0F);
    rlRotatef(t.rotation.y, 0.0F, 1.0F, 0.0F);
    rlRotatef(t.rotation.x, 1.0F, 0.0F, 0.0F);
    rlScalef(t.scale.x, t.scale.y, t.scale.z);
    rlTranslatef(-t.pivot.x, -t.pivot.y, -t.pivot.z);
    switch (part.primitive) {
    case Primitive::Cube: DrawCube({}, 1.0F, 1.0F, 1.0F, color); break;
    case Primitive::Wedge: draw_wedge(color); break;
    case Primitive::Cylinder: DrawCylinder({}, 0.5F, 0.5F, 1.0F, 20, color); break;
    case Primitive::Cone: DrawCylinder({}, 0.5F, 0.0F, 1.0F, 20, color); break;
    case Primitive::Sphere: DrawSphere({}, 0.5F, color); break;
    case Primitive::Plane: DrawCube({}, 1.0F, 0.02F, 1.0F, color); break;
    }
    rlPopMatrix();
}

std::string concise_diagnostic(const EvaluationResult& result) {
    if (result.diagnostics.empty()) return {};
    const Diagnostic& diagnostic = result.diagnostics.front();
    std::string text = std::to_string(diagnostic.line) + ":" +
                       std::to_string(diagnostic.column) + ": " + diagnostic.message;
    if (result.diagnostics.size() > 1) {
        text += " (+" + std::to_string(result.diagnostics.size() - 1) + " more)";
    }
    return text;
}

void update_orbit(Camera3D& camera, float& yaw, float& pitch, float& distance) {
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        const ::Vector2 delta = GetMouseDelta();
        yaw -= delta.x * 0.006F;
        pitch = std::clamp(pitch - delta.y * 0.006F, -1.45F, 1.45F);
    }
    const float wheel = GetMouseWheelMove();
    if (camera.projection == CAMERA_ORTHOGRAPHIC) {
        camera.fovy = viewport_camera_orthographic_zoom(camera.fovy, wheel);
    } else {
        distance = std::clamp(distance - wheel * std::max(0.5F, distance * 0.1F),
                              1.0F, 250.0F);
    }
    const float horizontal = distance * std::cos(pitch);
    camera.position = {camera.target.x + horizontal * std::sin(yaw),
                       camera.target.y + distance * std::sin(pitch),
                       camera.target.z + horizontal * std::cos(yaw)};
}

void draw_error_overlay(const std::string& error) {
    if (error.empty()) return;
    const int height = 42;
    DrawRectangle(0, GetScreenHeight() - height, GetScreenWidth(), height,
                  Fade(::Color{90, 12, 18, 255}, 0.94F));
    const std::string shown = error.size() > 180 ? error.substr(0, 177) + "..." : error;
    DrawText(shown.c_str(), 14, GetScreenHeight() - 29, 18, ::Color{245, 245, 245, 255});
}

Camera3D fixed_camera(ViewportCameraMode mode) {
    Camera3D camera{};
    camera.target = {0.0F, 0.75F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};
    constexpr float yaw = 0.75F;
    constexpr float pitch = 0.45F;
    constexpr float distance = 9.0F;
    const float horizontal = distance * std::cos(pitch);
    camera.position = {camera.target.x + horizontal * std::sin(yaw),
                       camera.target.y + distance * std::sin(pitch),
                       camera.target.z + horizontal * std::cos(yaw)};
    camera.fovy = viewport_camera_default_fovy(mode);
    camera.projection = viewport_camera_is_orthographic(mode)
        ? CAMERA_ORTHOGRAPHIC
        : CAMERA_PERSPECTIVE;
    return camera;
}

void draw_viewport_contents(const ModelDocument& model, const Camera3D& camera,
                            bool orbiting, const ViewportLighting& lighting,
                            const std::string& error, bool transparent,
                            const PrimitiveMeshCache& mesh_cache) {
    ClearBackground(transparent ? ::Color{0, 0, 0, 0} : ::Color{24, 27, 32, 255});
    BeginMode3D(camera);
    if (!transparent) {
        DrawGrid(20, 1.0F);
        DrawLine3D({}, {2.0F, 0.0F, 0.0F}, ::Color{230, 41, 55, 255});
        DrawLine3D({}, {0.0F, 2.0F, 0.0F}, ::Color{0, 228, 48, 255});
        DrawLine3D({}, {0.0F, 0.0F, 2.0F}, ::Color{0, 121, 241, 255});
        const ::Vector3 sun_origin{0.0F, 0.75F, 0.0F};
        const ::Vector3 sun_tip{sun_origin.x + lighting.direction.x * 2.5F,
                                sun_origin.y + lighting.direction.y * 2.5F,
                                sun_origin.z + lighting.direction.z * 2.5F};
        DrawLine3D(sun_origin, sun_tip, ::Color{255, 220, 90, 220});
        DrawSphere(sun_tip, 0.12F, ::Color{255, 220, 90, 255});
    }
    for (const Part& part : model.parts()) draw_part(part, lighting, mesh_cache);
    EndMode3D();
    if (!transparent) {
        DrawText(orbiting ? "drag: orbit   wheel: zoom" : "fixed camera", 12, 10, 16,
                 ::Color{190, 196, 205, 255});
        draw_error_overlay(error);
    }
}

void draw_viewport_frame(const ModelDocument& model, const Camera3D& camera,
                         bool orbiting, const ViewportLighting& lighting,
                         const std::string& error, bool transparent,
                         const PrimitiveMeshCache& mesh_cache) {
    BeginDrawing();
    draw_viewport_contents(model, camera, orbiting, lighting, error, transparent, mesh_cache);
    EndDrawing();
}

int run_capture(const LiveAppOptions& options) {
    if (!options.screenshot_path || options.screenshot_path->extension() != ".png") {
        std::fprintf(stderr, "CAPTURE: output must have a .png extension\n");
        return 2;
    }

    const std::filesystem::path parent = options.screenshot_path->has_parent_path()
        ? options.screenshot_path->parent_path()
        : std::filesystem::path{"."};
    std::error_code filesystem_error;
    if (!std::filesystem::is_directory(parent, filesystem_error)) {
        std::fprintf(stderr, "CAPTURE: output parent is not an existing directory: %s\n",
                     parent.string().c_str());
        return 1;
    }

    std::ifstream input(options.source_path, std::ios::binary);
    if (!input) {
        std::fprintf(stderr, "CAPTURE: cannot read source: %s\n",
                     options.source_path.string().c_str());
        return 1;
    }
    const std::string source{std::istreambuf_iterator<char>(input),
                             std::istreambuf_iterator<char>()};
    if (input.bad()) {
        std::fprintf(stderr, "CAPTURE: source read failed: %s\n",
                     options.source_path.string().c_str());
        return 1;
    }
    std::fprintf(stderr, "CAPTURE: source read\n");

    ModelDocument model;
    const EvaluationResult result = evaluate(source, model);
    if (!result) {
        std::fprintf(stderr, "CAPTURE: source evaluation failed: %s\n",
                     concise_diagnostic(result).c_str());
        return 1;
    }
    std::fprintf(stderr, "CAPTURE: source evaluated (%zu parts)\n", model.size());

    // Capture owns no watcher or worker and never polls window, keyboard, or mouse
    // state. Its complete input is the single source snapshot above. A render
    // texture is used for every capture so --transparent reads the RGBA texture
    // itself instead of the window framebuffer, whose alpha is driver-dependent.
    InitWindow(options.width, options.height, "3dshit render");
    if (!IsWindowReady()) {
        std::fprintf(stderr, "CAPTURE: window initialization failed\n");
        return 1;
    }
    PrimitiveMeshCache mesh_cache;
    (void)mesh_cache.initialize();
    const Camera3D camera = fixed_camera(*result.camera_mode);
    const ViewportLighting lighting = *result.lighting;
    RenderTexture2D target = LoadRenderTexture(options.width, options.height);
    if (!IsRenderTextureValid(target)) {
        std::fprintf(stderr, "CAPTURE: render target initialization failed\n");
        mesh_cache.unload();
        CloseWindow();
        return 1;
    }
    for (int frame = 1; frame <= 2; ++frame) {
        BeginTextureMode(target);
        draw_viewport_contents(model, camera, false, lighting, {}, options.transparent,
                               mesh_cache);
        EndTextureMode();
        std::fprintf(stderr, "CAPTURE: deterministic frame %d/2\n", frame);
    }

    Image image = LoadImageFromTexture(target.texture);
    const bool loaded = image.data != nullptr && image.width == options.width &&
                        image.height == options.height;
    if (loaded && !options.transparent) {
        // Some software framebuffer paths leave unused alpha bits undefined
        // even after an opaque clear. The non-transparent capture contract is
        // an opaque PNG, so normalize the RGBA export explicitly. Transparent
        // captures retain the render texture's mixed alpha values.
        auto* pixels = static_cast<unsigned char*>(image.data);
        const std::size_t pixel_count = static_cast<std::size_t>(image.width) *
                                         static_cast<std::size_t>(image.height);
        for (std::size_t index = 0; index < pixel_count; ++index) {
            pixels[index * 4U + 3U] = 255;
        }
    }
    if (loaded) ImageFlipVertical(&image);
    const bool exported = loaded && ExportImage(image, options.screenshot_path->string().c_str());
    if (image.data != nullptr) UnloadImage(image);
    UnloadRenderTexture(target);
    mesh_cache.unload();
    CloseWindow();
    if (!exported) {
        std::fprintf(stderr, "CAPTURE: export failed: %s\n",
                     options.screenshot_path->string().c_str());
        return 1;
    }
    std::fprintf(stderr, "CAPTURE: export succeeded: %s\n",
                 options.screenshot_path->string().c_str());
    return 0;
}

}  // namespace

int run_live_app(const LiveAppOptions& options) {
    if (options.source_path.empty() ||
        options.width < kMinimumViewportDimension ||
        options.width > kMaximumViewportDimension ||
        options.height < kMinimumViewportDimension ||
        options.height > kMaximumViewportDimension) {
        std::fprintf(stderr, "3dshit: viewport dimensions must be in [%d,%d]\n",
                     kMinimumViewportDimension, kMaximumViewportDimension);
        return 2;
    }
    if (options.once) return run_capture(options);

    InitWindow(options.width, options.height, "3dshit live");
    SetTargetFPS(60);
    PrimitiveMeshCache mesh_cache;
    (void)mesh_cache.initialize();

    Camera3D camera{};
    camera.target = {0.0F, 0.75F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};
    camera.fovy = 45.0F;
    camera.projection = CAMERA_PERSPECTIVE;
    float yaw = 0.75F, pitch = 0.45F, distance = 9.0F;
    update_orbit(camera, yaw, pitch, distance);

    FileWatcher watcher(options.source_path);
    ModelDocument model;
    EvaluationWorker evaluator;
    std::string error;
    bool valid = false;
    ViewportCameraMode camera_mode = ViewportCameraMode::OrbitPerspective;
    ViewportLighting lighting;
    camera.projection = viewport_camera_is_orthographic(camera_mode)
        ? CAMERA_ORTHOGRAPHIC
        : CAMERA_PERSPECTIVE;
    camera.fovy = viewport_camera_default_fovy(camera_mode);
    std::string last_read_error;

    while (!WindowShouldClose()) {
        std::string read_error;
        if (auto snapshot = watcher.poll(&read_error)) {
            last_read_error.clear();
            const std::uint64_t generation = evaluator.submit(std::move(snapshot->contents));
            TraceLog(LOG_INFO, "LIVE: generation %llu queued",
                     static_cast<unsigned long long>(generation));
        } else if (!read_error.empty()) {
            error = "read: " + read_error;
            if (read_error != last_read_error) {
                const std::uint64_t generation = evaluator.invalidate();
                TraceLog(LOG_WARNING, "LIVE: generation %llu read failed: %s",
                         static_cast<unsigned long long>(generation), read_error.c_str());
                last_read_error = read_error;
            }
        }

        if (auto completion = evaluator.poll()) {
            if (completion->result.ok()) {
                model.swap(completion->model); // Apply only between rendered frames.
                const ViewportCameraMode next_mode = *completion->result.camera_mode;
                const ViewportLighting next_lighting = *completion->result.lighting;
                const bool was_orthographic = viewport_camera_is_orthographic(camera_mode);
                const bool is_orthographic = viewport_camera_is_orthographic(next_mode);
                if (was_orthographic != is_orthographic) {
                    camera.fovy = viewport_camera_default_fovy(next_mode);
                }
                camera.projection = is_orthographic ? CAMERA_ORTHOGRAPHIC
                                                    : CAMERA_PERSPECTIVE;
                camera_mode = next_mode;
                lighting = next_lighting;
                error.clear();
                valid = true;
                TraceLog(LOG_INFO, "LIVE: generation %llu committed (%llu parts)",
                         static_cast<unsigned long long>(completion->generation),
                         static_cast<unsigned long long>(model.size()));
            } else {
                error = concise_diagnostic(completion->result);
                TraceLog(LOG_WARNING, "LIVE: generation %llu rejected: %s",
                         static_cast<unsigned long long>(completion->generation), error.c_str());
            }
        }

        const bool orbiting = viewport_camera_is_orbiting(camera_mode);
        if (orbiting) update_orbit(camera, yaw, pitch, distance);
        draw_viewport_frame(model, camera, orbiting, lighting, error, options.transparent,
                            mesh_cache);
    }

    mesh_cache.unload();
    CloseWindow();
    return valid ? 0 : 1;
}

}  // namespace threedshit
