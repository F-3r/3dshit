#include "3dshit/interpreter.hpp"
#include "3dshit/live_app.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <locale>
#include <string>
#include <string_view>

namespace {

int usage() {
    std::cerr << "usage: 3dshit live FILE\n"
                 "       3dshit inspect FILE [--json]\n"
                 "       3dshit render FILE --output OUTPUT.png\n"
                 "       3dshit --once FILE --screenshot OUTPUT\n";
    return 2;
}

void write_json_string(std::ostream& output, std::string_view value) {
    static constexpr char hex[] = "0123456789abcdef";
    output << '"';
    for (const unsigned char byte : value) {
        switch (byte) {
        case '"': output << "\\\""; break;
        case '\\': output << "\\\\"; break;
        case '\b': output << "\\b"; break;
        case '\f': output << "\\f"; break;
        case '\n': output << "\\n"; break;
        case '\r': output << "\\r"; break;
        case '\t': output << "\\t"; break;
        default:
            if (byte < 0x20) {
                output << "\\u00" << hex[byte >> 4] << hex[byte & 0x0f];
            } else {
                output << static_cast<char>(byte);
            }
        }
    }
    output << '"';
}

void write_vec3(std::ostream& output, const threedshit::Vec3& value) {
    output << '[' << value.x << ',' << value.y << ',' << value.z << ']';
}

void write_json_result(const threedshit::EvaluationResult& result,
                       const threedshit::ModelDocument* model) {
    std::cout.imbue(std::locale::classic());
    std::cout << std::setprecision(std::numeric_limits<float>::max_digits10)
              << "{\"schemaVersion\":1,\"ok\":" << (result.ok() ? "true" : "false")
              << ",\"languageVersion\":";
    if (result.language_version) std::cout << *result.language_version;
    else std::cout << "null";
    std::cout << ",\"output\":[";
    for (std::size_t index = 0; index < result.output.size(); ++index) {
        if (index != 0) std::cout << ',';
        write_json_string(std::cout, result.output[index]);
    }
    std::cout << "],\"cameraMode\":";
    if (result.camera_mode) {
        write_json_string(std::cout,
                          threedshit::viewport_camera_mode_name(*result.camera_mode));
    } else {
        std::cout << "null";
    }
    std::cout << ",\"lighting\":";
    if (result.lighting) {
        std::cout << "{\"direction\":";
        write_vec3(std::cout, result.lighting->direction);
        std::cout << ",\"intensity\":" << result.lighting->intensity << '}';
    } else {
        std::cout << "null";
    }
    std::cout << ",\"model\":";
    if (!model) {
        std::cout << "null";
    } else {
        std::cout << "{\"partCount\":" << model->size() << ",\"parts\":[";
        for (std::size_t index = 0; index < model->parts().size(); ++index) {
            if (index != 0) std::cout << ',';
            const threedshit::Part& part = model->parts()[index];
            std::cout << "{\"id\":" << part.id << ",\"primitive\":";
            write_json_string(std::cout, threedshit::primitive_name(part.primitive));
            std::cout << ",\"name\":";
            write_json_string(std::cout, part.name);
            std::cout << ",\"groupPath\":[";
            for (std::size_t group_index = 0;
                 group_index < part.group_path.size(); ++group_index) {
                if (group_index != 0) std::cout << ',';
                write_json_string(std::cout, part.group_path[group_index]);
            }
            std::cout << ']';
            std::cout << ",\"transform\":{\"position\":";
            write_vec3(std::cout, part.transform.position);
            std::cout << ",\"rotation\":";
            write_vec3(std::cout, part.transform.rotation);
            std::cout << ",\"scale\":";
            write_vec3(std::cout, part.transform.scale);
            std::cout << ",\"pivot\":";
            write_vec3(std::cout, part.transform.pivot);
            std::cout << "},\"color\":[" << part.color.r << ',' << part.color.g
                      << ',' << part.color.b << ',' << part.color.a << "]}";
        }
        std::cout << "]}";
    }
    std::cout << ",\"diagnostics\":[";
    for (std::size_t index = 0; index < result.diagnostics.size(); ++index) {
        if (index != 0) std::cout << ',';
        const threedshit::Diagnostic& diagnostic = result.diagnostics[index];
        std::cout << "{\"line\":" << diagnostic.line
                  << ",\"column\":" << diagnostic.column << ",\"message\":";
        write_json_string(std::cout, diagnostic.message);
        std::cout << '}';
    }
    std::cout << "]}\n";
}

int inspect(const char* path, bool json) {
    std::ifstream input(path);
    if (!input) {
        if (json) {
            threedshit::EvaluationResult result;
            result.diagnostics.push_back({0, 0, "cannot read file"});
            write_json_result(result, nullptr);
        } else {
            std::cerr << "3dshit: cannot read " << path << '\n';
        }
        return 1;
    }

    const std::string source{std::istreambuf_iterator<char>(input),
                             std::istreambuf_iterator<char>()};
    threedshit::ModelDocument model;
    const threedshit::EvaluationResult result = threedshit::evaluate(source, model);
    if (json) {
        write_json_result(result, result ? &model : nullptr);
        return result ? 0 : 1;
    }
    if (!result) {
        for (const threedshit::Diagnostic& diagnostic : result.diagnostics) {
            std::cerr << path << ':' << diagnostic.line << ':' << diagnostic.column
                      << ": " << diagnostic.message << '\n';
        }
        return 1;
    }

    for (const std::string& line : result.output) std::cout << line << '\n';
    std::cout << "language: " << *result.language_version << '\n'
              << "camera: " << threedshit::viewport_camera_mode_name(*result.camera_mode) << '\n'
              << "lighting: direction [" << result.lighting->direction.x << ','
              << result.lighting->direction.y << ',' << result.lighting->direction.z
              << "] intensity " << result.lighting->intensity << '\n'
              << "model: " << model.size()
              << (model.size() == 1 ? " part\n" : " parts\n");
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    using threedshit::LiveAppOptions;
    if (argc == 3 && std::string_view(argv[1]) == "live") {
        LiveAppOptions options;
        options.source_path = argv[2];
        return threedshit::run_live_app(options);
    }
    if (argc == 3 && std::string_view(argv[1]) == "inspect") {
        return inspect(argv[2], false);
    }
    if (argc == 4 && std::string_view(argv[1]) == "inspect" &&
        std::string_view(argv[3]) == "--json") {
        return inspect(argv[2], true);
    }
    if (argc == 5 && std::string_view(argv[1]) == "--once" &&
        std::string_view(argv[3]) == "--screenshot") {
        LiveAppOptions options;
        options.once = true;
        options.source_path = argv[2];
        options.screenshot_path = argv[4];
        return threedshit::run_live_app(options);
    }
    if (argc == 5 && std::string_view(argv[1]) == "render" &&
        std::string_view(argv[3]) == "--output") {
        LiveAppOptions options;
        options.once = true;
        options.source_path = argv[2];
        options.screenshot_path = argv[4];
        return threedshit::run_live_app(options);
    }
    return usage();
}
