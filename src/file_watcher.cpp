#include "3dshit/file_watcher.hpp"

#include <fstream>
#include <iterator>
#include <system_error>

namespace threedshit {

FileWatcher::FileWatcher(std::filesystem::path path) : path_(std::move(path)) {}

std::optional<FileSnapshot> FileWatcher::poll(std::string* error) {
    std::error_code ec;
    const auto status = std::filesystem::status(path_, ec);
    if (ec || !std::filesystem::is_regular_file(status)) {
        const std::string message = ec ? ec.message() : "not a regular file";
        if (error) *error = message;
        last_error_ = message;
        return std::nullopt;
    }

    FileSnapshot current;
    current.write_time = std::filesystem::last_write_time(path_, ec);
    if (ec) {
        if (error) *error = ec.message();
        last_error_ = ec.message();
        return std::nullopt;
    }
    current.size = std::filesystem::file_size(path_, ec);
    if (ec) {
        if (error) *error = ec.message();
        last_error_ = ec.message();
        return std::nullopt;
    }

    std::ifstream input(path_, std::ios::binary);
    if (!input) {
        if (error) *error = "unable to open file";
        last_error_ = "unable to open file";
        return std::nullopt;
    }
    current.contents.assign(std::istreambuf_iterator<char>(input), {});
    if (input.bad()) {
        if (error) *error = "unable to read file";
        last_error_ = "unable to read file";
        return std::nullopt;
    }

    const bool recovering_from_error = !last_error_.empty();
    if (error) error->clear();
    last_error_.clear();
    if (!recovering_from_error && last_ && last_->write_time == current.write_time &&
        last_->size == current.size && last_->contents == current.contents) {
        return std::nullopt;
    }

    last_ = std::move(current);
    return last_;
}

}  // namespace threedshit
