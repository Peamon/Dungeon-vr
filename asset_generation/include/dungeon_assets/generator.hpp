#pragma once

#include "dungeon_assets/mesh.hpp"
#include "dungeon_assets/noise.hpp"

#include <cstdint>
#include <vector>

namespace dungeon_assets {

struct GeneratorOptions {
    std::uint64_t seed = 1996;
    double cellSize = 4.0;
    double wallHeight = 4.0;
    double levelStep = 2.0;
    int textureSize = 256;
};

class AssetGenerator {
public:
    explicit AssetGenerator(GeneratorOptions options);

    std::vector<Asset> generate() const;

private:
    GeneratorOptions options_;
};

}
