#pragma once

#include <filesystem>
#include <optional>

namespace threedshit {

struct LiveAppOptions {
    std::filesystem::path source_path;
    std::optional<std::filesystem::path> screenshot_path;
    bool once = false;
    int width = 1280;
    int height = 720;
};

// Runs the raylib viewport. Returns 0 after a successful session/capture, 1
// for source/evaluation failures, and 2 for command-line/configuration errors.
int run_live_app(const LiveAppOptions& options);

}  // namespace threedshit
