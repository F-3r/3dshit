#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace threedshit {

struct FileSnapshot {
    std::string contents;
    std::filesystem::file_time_type write_time{};
    std::uintmax_t size = 0;
};

class FileWatcher {
public:
    explicit FileWatcher(std::filesystem::path path);

    // Returns the current contents on the first poll and whenever the observed
    // contents change. Metadata is used as a cheap first check; contents are
    // also compared so atomic/replacement saves cannot be missed.
    std::optional<FileSnapshot> poll(std::string* error = nullptr);
    const std::filesystem::path& path() const noexcept { return path_; }

private:
    std::filesystem::path path_;
    std::optional<FileSnapshot> last_;
    std::string last_error_;
};

}  // namespace threedshit
