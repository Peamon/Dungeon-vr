#include "dungeon_assets/exporter.hpp"
#include "dungeon_assets/generator.hpp"

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void usage(const char* executable) {
    std::cout << "Usage: " << executable
              << " [--output DIR] [--seed N] [--texture-size N]\n";
}

}

int main(int argc, char** argv) {
    try {
        dungeon_assets::GeneratorOptions options;
        std::string output = "generated";
        for (int index = 1; index < argc; ++index) {
            const std::string argument = argv[index];
            if (argument == "--help" || argument == "-h") {
                usage(argv[0]);
                return 0;
            }
            if (index + 1 >= argc) throw std::invalid_argument("missing value for " + argument);
            const std::string value = argv[++index];
            if (argument == "--output") output = value;
            else if (argument == "--seed") options.seed = std::stoull(value);
            else if (argument == "--texture-size") options.textureSize = std::stoi(value);
            else throw std::invalid_argument("unknown option " + argument);
        }
        if (options.textureSize <= 0) throw std::invalid_argument("texture size must be positive");

        dungeon_assets::AssetGenerator generator(options);
        const std::vector<dungeon_assets::Asset> assets = generator.generate();
        dungeon_assets::exportAssets(assets, options, output);
        std::cout << "Generated " << assets.size() << " GLB assets in " << output << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        usage(argv[0]);
        return 1;
    }
}
