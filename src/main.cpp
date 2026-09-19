#include "3dshit/live_app.hpp"

#include <iostream>
#include <string_view>

namespace {

int usage() {
    std::cerr << "usage: 3dshit live FILE\n"
                 "       3dshit render FILE --output OUTPUT.png\n"
                 "       3dshit --once FILE --screenshot OUTPUT\n";
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    using threedshit::LiveAppOptions;
    if (argc == 3 && std::string_view(argv[1]) == "live") {
        LiveAppOptions options;
        options.source_path = argv[2];
        return threedshit::run_live_app(options);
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
