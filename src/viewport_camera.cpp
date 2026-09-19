#include "3dshit/viewport_camera.hpp"

#include <algorithm>

namespace threedshit {

bool viewport_camera_is_orthographic(ViewportCameraMode mode) noexcept {
    return mode == ViewportCameraMode::OrbitOrthographic ||
           mode == ViewportCameraMode::FixedOrthographic;
}

bool viewport_camera_is_orbiting(ViewportCameraMode mode) noexcept {
    return mode == ViewportCameraMode::OrbitPerspective ||
           mode == ViewportCameraMode::OrbitOrthographic;
}

float viewport_camera_default_fovy(ViewportCameraMode mode) noexcept {
    return viewport_camera_is_orthographic(mode) ? 10.0F : 45.0F;
}

float viewport_camera_orthographic_zoom(float fovy, float wheel) noexcept {
    return std::clamp(fovy - wheel * std::max(0.5F, fovy * 0.1F), 1.0F, 250.0F);
}

float viewport_aspect_ratio(int width, int height) noexcept {
    if (width <= 0 || height <= 0) return 0.0F;
    return static_cast<float>(width) / static_cast<float>(height);
}

}  // namespace threedshit
