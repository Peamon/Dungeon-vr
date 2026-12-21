#pragma once

#include "dungeon_assets/generator.hpp"
#include "dungeon_assets/mesh.hpp"

#include <string>
#include <vector>

namespace dungeon_assets {

void exportAssets(const std::vector<Asset>& assets,
                  const GeneratorOptions& options,
                  const std::string& outputDirectory);

}
