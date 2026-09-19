#include "3dshit/live_app.hpp"

#include "3dshit/file_watcher.hpp"
#include "3dshit/evaluation_worker.hpp"
#include "3dshit/viewport_camera.hpp"

#include "raylib.h"
#include "rlgl.h"

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstdio>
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

void draw_part(const Part& part) {
    const Transform& t = part.transform;
    const ::Color color = ray_color(part.color);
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

}  // namespace

int run_live_app(const LiveAppOptions& options) {
    if (options.source_path.empty() || options.width <= 0 || options.height <= 0) return 2;

    InitWindow(options.width, options.height, "3dshit live");
    SetTargetFPS(60);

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
    bool evaluated = false;
    bool valid = false;
    ViewportCameraMode camera_mode = ViewportCameraMode::OrbitPerspective;
    std::string last_read_error;
    int frames_after_evaluation = 0;

    while (!WindowShouldClose()) {
        std::string read_error;
        if (auto snapshot = watcher.poll(&read_error)) {
            last_read_error.clear();
            const std::uint64_t generation = evaluator.submit(std::move(snapshot->contents));
            TraceLog(LOG_INFO, "LIVE: generation %llu queued",
                     static_cast<unsigned long long>(generation));
        } else if (!read_error.empty()) {
            evaluated = true;
            error = "read: " + read_error;
            if (read_error != last_read_error) {
                const std::uint64_t generation = evaluator.invalidate();
                TraceLog(LOG_WARNING, "LIVE: generation %llu read failed: %s",
                         static_cast<unsigned long long>(generation), read_error.c_str());
                last_read_error = read_error;
            }
        }

        if (auto completion = evaluator.poll()) {
            evaluated = true;
            if (completion->result.ok()) {
                model.swap(completion->model); // Apply only between rendered frames.
                const ViewportCameraMode next_mode = *completion->result.camera_mode;
                const bool was_orthographic = viewport_camera_is_orthographic(camera_mode);
                const bool is_orthographic = viewport_camera_is_orthographic(next_mode);
                if (was_orthographic != is_orthographic) {
                    camera.fovy = viewport_camera_default_fovy(next_mode);
                }
                camera.projection = is_orthographic ? CAMERA_ORTHOGRAPHIC
                                                    : CAMERA_PERSPECTIVE;
                camera_mode = next_mode;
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
        if (!options.once && orbiting) update_orbit(camera, yaw, pitch, distance);
        BeginDrawing();
        ClearBackground(::Color{24, 27, 32, 255});
        BeginMode3D(camera);
        DrawGrid(20, 1.0F);
        DrawLine3D({}, {2.0F, 0.0F, 0.0F}, ::Color{230, 41, 55, 255});
        DrawLine3D({}, {0.0F, 2.0F, 0.0F}, ::Color{0, 228, 48, 255});
        DrawLine3D({}, {0.0F, 0.0F, 2.0F}, ::Color{0, 121, 241, 255});
        for (const Part& part : model.parts()) draw_part(part);
        EndMode3D();
        const char* controls = orbiting ? "drag: orbit   wheel: zoom" : "fixed camera";
        DrawText(controls, 12, 10, 16, ::Color{190, 196, 205, 255});
        draw_error_overlay(error);
        EndDrawing();

        if (options.once && evaluated) ++frames_after_evaluation;
        // OpenGL's double-buffered back buffer can still be empty immediately
        // after the first swap on macOS. Render one additional frame before
        // reading pixels so one-shot captures contain the model.
        if (options.once && frames_after_evaluation >= 2) {
            if (options.screenshot_path) {
                TakeScreenshot(options.screenshot_path->string().c_str());
            }
            break;
        }
    }

    CloseWindow();
    return valid ? 0 : 1;
}

}  // namespace threedshit
