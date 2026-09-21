#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace threedshit {

struct FileSnapshot {
    std::filesystem::path path;
    std::string contents;
    std::filesystem::file_time_type write_time{};
    std::uintmax_t size = 0;
};

class FileWatcher {
public:
    explicit FileWatcher(std::filesystem::path path);

    // Replace the dependency set after a successful evaluation. Existing
    // snapshots are retained; newly discovered dependencies are baselined so
    // they do not cause a spurious reload on the next frame.
    void set_paths(std::vector<std::filesystem::path> paths);

    // Returns the current contents on the first poll and whenever the observed
    // contents change. Metadata is used as a cheap first check; contents are
    // also compared so atomic/replacement saves cannot be missed.
    std::optional<FileSnapshot> poll(std::string* error = nullptr);
    const std::filesystem::path& path() const noexcept { return paths_.front(); }

private:
    std::vector<std::filesystem::path> paths_;
    std::unordered_map<std::string, FileSnapshot> last_by_path_;
    std::string last_error_;
};

}  // namespace threedshit
