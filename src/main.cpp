#include "3dshit/interpreter.hpp"
#include "3dshit/live_app.hpp"

#include <charconv>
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
                 "       3dshit render FILE --output OUTPUT.png [--captures-dir DIR] [--width PIXELS] [--height PIXELS] [--transparent]\n"
                 "       3dshit --once FILE --screenshot OUTPUT.png [--captures-dir DIR] [--width PIXELS] [--height PIXELS] [--transparent]\n";
    return 2;
}

bool parse_dimension(std::string_view text, int& dimension) {
    if (text.empty()) return false;
    int parsed = 0;
    const auto parsed_result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (parsed_result.ec != std::errc{} || parsed_result.ptr != text.data() + text.size() ||
        parsed < threedshit::kMinimumViewportDimension ||
        parsed > threedshit::kMaximumViewportDimension) {
        return false;
    }
    dimension = parsed;
    return true;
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

void write_color(std::ostream& output, const threedshit::Color& value) {
    output << '[' << value.r << ',' << value.g << ',' << value.b << ',' << value.a << ']';
}

void write_material_style(std::ostream& output,
                          const threedshit::MaterialStyle& material) {
    output << "{\"metallic\":" << material.metallic
           << ",\"roughness\":" << material.roughness
           << ",\"specular\":" << material.specular
           << ",\"opacity\":" << material.opacity;
    if (material.emission > 0.0F) output << ",\"emission\":" << material.emission;
    output << '}';
}

void write_primitive_parameters(std::ostream& output,
                                const threedshit::PrimitiveParameters& parameters) {
    output << "{\"sides\":" << parameters.sides
           << ",\"rings\":" << parameters.rings
           << ",\"segments\":" << parameters.segments
           << ",\"topRadius\":" << parameters.top_radius
           << ",\"majorRadius\":" << parameters.major_radius
           << ",\"tubeRadius\":" << parameters.tube_radius
           << ",\"cornerRadius\":" << parameters.corner_radius
           << ",\"bevelSegments\":" << parameters.bevel_segments << '}';
}

std::string_view asset_anchor_name(threedshit::AssetAnchor anchor) {
    switch (anchor) {
    case threedshit::AssetAnchor::Center: return "center";
    case threedshit::AssetAnchor::BottomCenter: return "bottom-center";
    case threedshit::AssetAnchor::Custom: return "custom";
    }
    return "center";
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
    std::cout << "],\"warnings\":[";
    for (std::size_t index = 0; index < result.warnings.size(); ++index) {
        if (index != 0) std::cout << ',';
        write_json_string(std::cout, result.warnings[index]);
    }
    std::cout << "],\"dependencies\":[";
    for (std::size_t index = 0; index < result.dependencies.size(); ++index) {
        if (index != 0) std::cout << ',';
        write_json_string(std::cout, result.dependencies[index].string());
    }
    std::cout << "],\"cameraMode\":";
    if (result.camera_mode) {
        write_json_string(std::cout,
                          threedshit::viewport_camera_mode_name(*result.camera_mode));
    } else {
        std::cout << "null";
    }
    std::cout << ",\"framing\":";
    if (result.framing) {
        std::cout << "{\"fit\":" << (result.framing->fit ? "true" : "false")
                  << ",\"anchor\":";
        write_json_string(std::cout, asset_anchor_name(result.framing->anchor));
        std::cout << ",\"custom\":";
        write_vec3(std::cout, result.framing->custom_anchor);
        std::cout << ",\"padding\":" << result.framing->padding << '}';
    } else {
        std::cout << "null";
    }
    std::cout << ",\"lighting\":";
    if (result.lighting) {
        std::cout << "{\"direction\":";
        write_vec3(std::cout, result.lighting->direction);
        std::cout << ",\"intensity\":" << result.lighting->intensity
                  << ",\"skyColor\":";
        write_color(std::cout, result.lighting->sky_color);
        std::cout << ",\"groundColor\":";
        write_color(std::cout, result.lighting->ground_color);
        std::cout << ",\"fillIntensity\":"
                  << result.lighting->fill_intensity << ",\"rimColor\":";
        write_color(std::cout, result.lighting->rim_color);
        std::cout << ",\"rimIntensity\":" << result.lighting->rim_intensity
                  << ",\"rimPower\":" << result.lighting->rim_power;
        std::cout << ",\"pointLights\":[";
        for (std::size_t i = 0; i < result.lighting->point_lights.size(); ++i) {
            const auto& light = result.lighting->point_lights[i];
            if (i) std::cout << ',';
            std::cout << "{\"position\":";
            write_vec3(std::cout, light.position);
            std::cout << ",\"color\":";
            write_color(std::cout, light.color);
            std::cout << ",\"intensity\":" << light.intensity
                      << ",\"range\":" << light.range << '}';
        }
        std::cout << "]}";
    } else {
        std::cout << "null";
    }
    std::cout << ",\"camera\":";
    if (result.camera) {
        std::cout << "{\"position\":";
        write_vec3(std::cout, result.camera->position);
        std::cout << ",\"target\":";
        write_vec3(std::cout, result.camera->target);
        std::cout << ",\"up\":";
        write_vec3(std::cout, result.camera->up);
        std::cout << ",\"fovy\":" << result.camera->fovy
                  << ",\"zoom\":" << result.camera->zoom << '}';
    } else {
        std::cout << "null";
    }
    std::cout << ",\"effects\":";
    if (result.effects) {
        std::cout << "{\"outlineColor\":";
        write_color(std::cout, result.effects->outline_color);
        std::cout << ",\"outlineWidth\":" << result.effects->outline_width
                  << ",\"shadowColor\":";
        write_color(std::cout, result.effects->shadow_color);
        std::cout << ",\"shadowOpacity\":" << result.effects->shadow_opacity
                  << ",\"shadowSoftness\":" << result.effects->shadow_softness
                  << ",\"castShadow\":" << result.effects->cast_shadow
                  << ",\"occlusion\":" << result.effects->occlusion
                  << '}';
    } else {
        std::cout << "null";
    }
    std::cout << ",\"captures\":[";
    for (std::size_t index = 0; index < result.captures.size(); ++index) {
        if (index != 0) std::cout << ',';
        std::cout << "{\"index\":" << index
                  << ",\"parts\":" << result.captures[index].model.size()
                  << ",\"cameraMode\":";
        write_json_string(std::cout,
                          threedshit::viewport_camera_mode_name(
                              result.captures[index].camera_mode));
        std::cout << '}';
    }
    std::cout << ']';
    std::cout << ",\"material\":";
    if (!model) {
        std::cout << "null";
    } else {
        std::cout << "{\"default\":";
        write_material_style(std::cout, model->material_default());
        std::cout << ",\"perPartOverrides\":[";
        bool first_override = true;
        for (const threedshit::Part& part : model->parts()) {
            if (!part.material_override) continue;
            if (!first_override) std::cout << ',';
            first_override = false;
            std::cout << "{\"partId\":" << part.id << ",\"style\":";
            write_material_style(std::cout, *part.material_override);
            std::cout << '}';
        }
        std::cout << "]}";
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
            std::cout << ",\"parameters\":";
            write_primitive_parameters(std::cout, part.parameters);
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
                      << ',' << part.color.b << ',' << part.color.a
                      << "],\"opacity\":" << part.opacity
                      << ",\"blend\":";
            write_json_string(std::cout, threedshit::blend_mode_name(part.blend));
            std::cout << ",\"materialOverride\":";
            if (part.material_override) write_material_style(std::cout, *part.material_override);
            else std::cout << "null";
            std::cout << '}';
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

    threedshit::ModelDocument model;
    const threedshit::EvaluationResult result =
        threedshit::Interpreter{}.evaluate_file(path, model);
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
    for (const std::string& warning : result.warnings) {
        std::cout << "warning: " << warning << '\n';
    }
    std::cout << "language: " << *result.language_version << '\n'
              << "camera: " << threedshit::viewport_camera_mode_name(*result.camera_mode) << '\n'
              << "lighting: direction [" << result.lighting->direction.x << ','
              << result.lighting->direction.y << ',' << result.lighting->direction.z
              << "] intensity " << result.lighting->intensity << '\n'
              << "model: " << model.size()
              << (model.size() == 1 ? " part\n" : " parts\n");
    return 0;
}

int render(int argc, char** argv) {
    using threedshit::LiveAppOptions;
    LiveAppOptions options;
    options.once = true;
    options.source_path = argv[2];
    bool output_seen = false;
    for (int index = 3; index < argc; ++index) {
        const std::string_view argument = argv[index];
        if (argument == "--output" || argument == "--captures-dir" ||
            argument == "--width" || argument == "--height") {
            if (index + 1 >= argc) {
                std::cerr << "3dshit: " << argument << " requires a value\n";
                return 2;
            }
            const std::string_view value = argv[++index];
            if (argument == "--output") {
                if (output_seen) {
                    std::cerr << "3dshit: --output may be specified only once\n";
                    return 2;
                }
                options.screenshot_path = value;
                output_seen = true;
                continue;
            }
            if (argument == "--captures-dir") {
                options.captures_directory = value;
                continue;
            }
            int& dimension = argument == "--width" ? options.width : options.height;
            if (!parse_dimension(value, dimension)) {
                std::cerr << "3dshit: " << argument << " expects an integer in ["
                          << threedshit::kMinimumViewportDimension << ','
                          << threedshit::kMaximumViewportDimension << "]\n";
                return 2;
            }
            continue;
        }
        if (argument == "--transparent") {
            if (options.transparent) {
                std::cerr << "3dshit: --transparent may be specified only once\n";
                return 2;
            }
            options.transparent = true;
            continue;
        }
        std::cerr << "3dshit: unknown render option '" << argument << "'\n";
        return 2;
    }
    if (!output_seen) {
        std::cerr << "3dshit: render requires --output OUTPUT.png\n";
        return 2;
    }
    return threedshit::run_live_app(options);
}

int once(int argc, char** argv) {
    using threedshit::LiveAppOptions;
    LiveAppOptions options;
    options.once = true;
    options.source_path = argv[2];
    bool screenshot_seen = false;
    for (int index = 3; index < argc; ++index) {
        const std::string_view argument = argv[index];
        if (argument == "--screenshot" || argument == "--captures-dir" ||
            argument == "--width" || argument == "--height") {
            if (index + 1 >= argc) {
                std::cerr << "3dshit: " << argument << " requires a value\n";
                return 2;
            }
            const std::string_view value = argv[++index];
            if (argument == "--screenshot") {
                if (screenshot_seen) {
                    std::cerr << "3dshit: --screenshot may be specified only once\n";
                    return 2;
                }
                options.screenshot_path = value;
                screenshot_seen = true;
                continue;
            }
            if (argument == "--captures-dir") {
                options.captures_directory = value;
                continue;
            }
            int& dimension = argument == "--width" ? options.width : options.height;
            if (!parse_dimension(value, dimension)) {
                std::cerr << "3dshit: " << argument << " expects an integer in ["
                          << threedshit::kMinimumViewportDimension << ','
                          << threedshit::kMaximumViewportDimension << "]\n";
                return 2;
            }
            continue;
        }
        if (argument == "--transparent") {
            if (options.transparent) {
                std::cerr << "3dshit: --transparent may be specified only once\n";
                return 2;
            }
            options.transparent = true;
            continue;
        }
        std::cerr << "3dshit: unknown --once option '" << argument << "'\n";
        return 2;
    }
    if (!screenshot_seen) {
        std::cerr << "3dshit: --once requires --screenshot OUTPUT.png\n";
        return 2;
    }
    return threedshit::run_live_app(options);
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
    if (argc >= 3 && std::string_view(argv[1]) == "--once") {
        return once(argc, argv);
    }
    if (argc >= 3 && std::string_view(argv[1]) == "render") {
        return render(argc, argv);
    }
    return usage();
}
