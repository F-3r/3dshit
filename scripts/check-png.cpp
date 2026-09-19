#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <set>
#include <string>

namespace {

std::uint32_t read_u32(std::istream& input) {
    std::array<unsigned char, 4> bytes{};
    input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    return (static_cast<std::uint32_t>(bytes[0]) << 24U) |
           (static_cast<std::uint32_t>(bytes[1]) << 16U) |
           (static_cast<std::uint32_t>(bytes[2]) << 8U) | bytes[3];
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1], std::ios::binary);
    const std::array<unsigned char, 8> expected{137, 80, 78, 71, 13, 10, 26, 10};
    std::array<unsigned char, 8> signature{};
    input.read(reinterpret_cast<char*>(signature.data()), signature.size());
    if (!input || signature != expected) {
        std::cerr << "not a PNG\n";
        return 1;
    }

    const std::set<std::string> permitted{"IHDR", "IDAT", "IEND"};
    bool saw_header = false;
    bool saw_data = false;
    bool saw_end = false;
    std::string chunks;
    while (!saw_end && input) {
        const std::uint32_t size = read_u32(input);
        std::array<char, 4> type_bytes{};
        input.read(type_bytes.data(), type_bytes.size());
        const std::string type(type_bytes.data(), type_bytes.size());
        if (!input || permitted.count(type) == 0 || type == "tIME") {
            std::cerr << "forbidden or malformed PNG chunk: " << type << '\n';
            return 1;
        }
        if (!chunks.empty()) chunks += ',';
        chunks += type;
        if (type == "IHDR") {
            if (saw_header || size != 13) return 1;
            const std::uint32_t width = read_u32(input);
            const std::uint32_t height = read_u32(input);
            std::array<unsigned char, 5> fields{};
            input.read(reinterpret_cast<char*>(fields.data()), fields.size());
            if (!input || width != 1280 || height != 720 || fields[0] != 8 ||
                fields[1] != 6 || fields[2] != 0 || fields[3] != 0 || fields[4] != 0) {
                std::cerr << "expected 1280x720, 8-bit RGBA/color type 6\n";
                return 1;
            }
            saw_header = true;
        } else {
            input.seekg(size, std::ios::cur);
        }
        (void)read_u32(input);
        saw_data = saw_data || type == "IDAT";
        saw_end = type == "IEND";
    }
    if (!input || !saw_header || !saw_data || !saw_end || input.peek() != EOF) {
        std::cerr << "incomplete PNG chunk sequence\n";
        return 1;
    }
    std::cout << "PNG: 1280x720 RGBA8; chunks=" << chunks << '\n';
}
