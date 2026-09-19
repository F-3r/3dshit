#pragma once

#include "3dshit/interpreter.hpp"

namespace threedshit {

[[nodiscard]] bool viewport_camera_is_orthographic(ViewportCameraMode mode) noexcept;
[[nodiscard]] bool viewport_camera_is_orbiting(ViewportCameraMode mode) noexcept;
[[nodiscard]] float viewport_camera_default_fovy(ViewportCameraMode mode) noexcept;
[[nodiscard]] float viewport_camera_orthographic_zoom(float fovy,
                                                       float wheel) noexcept;
[[nodiscard]] float viewport_aspect_ratio(int width, int height) noexcept;

}  // namespace threedshit
