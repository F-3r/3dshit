#include "3dshit/file_watcher.hpp"

#include <fstream>
#include <iterator>
#include <system_error>

namespace threedshit {

namespace {

std::filesystem::path normalized(const std::filesystem::path& path) {
    std::error_code error;
    const auto canonical = std::filesystem::weakly_canonical(path, error);
    return error ? path.lexically_normal() : canonical;
}

std::optional<FileSnapshot> read_snapshot(const std::filesystem::path& path,
                                          std::string* error) {
    std::error_code ec;
    const auto status = std::filesystem::status(path, ec);
    if (ec || !std::filesystem::is_regular_file(status)) {
        if (error) *error = ec ? ec.message() : "not a regular file";
        return std::nullopt;
    }
    FileSnapshot current;
    current.path = path;
    current.write_time = std::filesystem::last_write_time(path, ec);
    if (ec) { if (error) *error = ec.message(); return std::nullopt; }
    current.size = std::filesystem::file_size(path, ec);
    if (ec) { if (error) *error = ec.message(); return std::nullopt; }
    std::ifstream input(path, std::ios::binary);
    if (!input) { if (error) *error = "unable to open file"; return std::nullopt; }
    current.contents.assign(std::istreambuf_iterator<char>(input), {});
    if (input.bad()) { if (error) *error = "unable to read file"; return std::nullopt; }
    return current;
}

} // namespace

FileWatcher::FileWatcher(std::filesystem::path path)
    : paths_{normalized(path)} {}

void FileWatcher::set_paths(std::vector<std::filesystem::path> paths) {
    std::vector<std::filesystem::path> next;
    for (const auto& path : paths) {
        const auto canonical = normalized(path);
        bool duplicate = false;
        for (const auto& existing : next) duplicate = duplicate || existing == canonical;
        if (!duplicate) next.push_back(canonical);
    }
    std::unordered_map<std::string, FileSnapshot> retained;
    for (const auto& path : next) {
        const std::string key = path.string();
        if (const auto existing = last_by_path_.find(key); existing != last_by_path_.end()) {
            retained.emplace(key, existing->second);
        } else {
            std::string ignored_error;
            if (auto snapshot = read_snapshot(path, &ignored_error)) {
                retained.emplace(key, std::move(*snapshot));
            }
        }
    }
    paths_ = std::move(next);
    last_by_path_ = std::move(retained);
}

std::optional<FileSnapshot> FileWatcher::poll(std::string* error) {
    for (const auto& path : paths_) {
        std::string current_error;
        auto current = read_snapshot(path, &current_error);
        if (!current) {
            if (error) *error = current_error;
            last_error_ = current_error;
            return std::nullopt;
        }
        const std::string key = path.string();
        const auto existing = last_by_path_.find(key);
        const bool recovering_from_error = !last_error_.empty();
        if (existing == last_by_path_.end()) {
            last_by_path_.emplace(key, *current);
            if (error) error->clear();
            last_error_.clear();
            return current;
        }
        const bool changed = existing->second.write_time != current->write_time ||
                             existing->second.size != current->size ||
                             existing->second.contents != current->contents;
        existing->second = *current;
        if (changed || recovering_from_error) {
            if (error) error->clear();
            last_error_.clear();
            return current;
        }
    }
    if (error) error->clear();
    last_error_.clear();
    return std::nullopt;
}

}  // namespace threedshit
