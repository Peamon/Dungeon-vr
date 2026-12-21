#include "dungeon_assets/generator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dungeon_assets {
namespace {

constexpr double kWallThickness = 0.5;
constexpr double kFloorThickness = 1.0;
constexpr double kCeilingThickness = 1.0;
constexpr double kOpeningWidth = 3.2;
constexpr double kOpeningHeight = 3.2;
constexpr double kUvScale = 0.25;

struct DirectionInfo {
    const char* name;
    Vec3 normal;
    std::array<int, 2> gridDelta;
};

const std::array<DirectionInfo, 4> kDirections{{
    {"north", {0.0, 0.0, -1.0}, {0, -1}},
    {"east", {1.0, 0.0, 0.0}, {1, 0}},
    {"south", {0.0, 0.0, 1.0}, {0, 1}},
    {"west", {-1.0, 0.0, 0.0}, {-1, 0}},
}};

const DirectionInfo& direction(const std::string& name) {
    for (const DirectionInfo& candidate : kDirections) {
        if (name == candidate.name) return candidate;
    }
    return kDirections.front();
}

const Port* findPort(const Asset& asset, const std::string& name) {
    for (const Port& port : asset.ports) {
        if (port.id == name) return &port;
    }
    return nullptr;
}

MeshPart& part(Asset& asset, const std::string& material) {
    for (MeshPart& candidate : asset.parts) {
        if (candidate.material == material) return candidate;
    }
    asset.parts.emplace_back(material, material, kUvScale);
    return asset.parts.back();
}

void box(Asset& asset, const std::string& material, const Vec3& min, const Vec3& max) {
    part(asset, material).addBox(min, max);
}

Asset makeAsset(const std::string& name,
                const std::string& kind,
                std::array<int, 2> footprint,
                const GeneratorOptions& options) {
    Asset asset;
    asset.name = name;
    asset.kind = kind;
    asset.footprintCells = footprint;
    asset.cellSize = options.cellSize;
    asset.wallHeight = options.wallHeight;
    asset.levelStep = options.levelStep;
    return asset;
}

void addPort(Asset& asset, const std::string& name, int edgeCell, int levelOffset = 0) {
    const DirectionInfo& info = direction(name);
    const double width = asset.footprintCells[0] * asset.cellSize;
    const double depth = asset.footprintCells[1] * asset.cellSize;
    const bool alongX = name == "north" || name == "south";
    const int edgeCount = alongX ? asset.footprintCells[0] : asset.footprintCells[1];
    edgeCell = std::max(0, std::min(edgeCell, edgeCount - 1));
    const double offset = (static_cast<double>(edgeCell) - (edgeCount - 1) * 0.5) * asset.cellSize;
    const double floorY = levelOffset * asset.levelStep;

    Port port;
    port.id = name;
    port.gridDelta = info.gridDelta;
    port.outerNormal = {info.normal.x, info.normal.y, info.normal.z};
    port.width = kOpeningWidth;
    port.height = kOpeningHeight;
    port.levelOffset = levelOffset;
    port.edgeCell = edgeCell;
    if (name == "north") port.position = {offset, floorY, -depth * 0.5};
    if (name == "south") port.position = {offset, floorY, depth * 0.5};
    if (name == "east") port.position = {width * 0.5, floorY, offset};
    if (name == "west") port.position = {-width * 0.5, floorY, offset};
    asset.ports.push_back(port);
}

void addFloor(Asset& asset, double floorY = 0.0) {
    const double width = asset.footprintCells[0] * asset.cellSize;
    const double depth = asset.footprintCells[1] * asset.cellSize;
    box(asset, "floor",
        {-width * 0.5, floorY - kFloorThickness, -depth * 0.5},
        {width * 0.5, floorY, depth * 0.5});
}

void addCeiling(Asset& asset, double centerY) {
    const double width = asset.footprintCells[0] * asset.cellSize;
    const double depth = asset.footprintCells[1] * asset.cellSize;
    box(asset, "rock",
        {-width * 0.5, centerY - kCeilingThickness * 0.5, -depth * 0.5},
        {width * 0.5, centerY + kCeilingThickness * 0.5, depth * 0.5});
}

void addWallPanel(Asset& asset,
                  const DirectionInfo& info,
                  double horizontalMin,
                  double horizontalMax,
                  double verticalMin,
                  double verticalMax,
                  double outerCoordinate,
                  double inwardSign,
                  const CoherentNoise& noise,
                  bool organic) {
    if (horizontalMax - horizontalMin <= 1e-6 || verticalMax - verticalMin <= 1e-6) return;
    const bool alongX = info.name == std::string("north") || info.name == std::string("south");
    const int segments = organic ? std::max(1, static_cast<int>(std::ceil((horizontalMax - horizontalMin) / 1.5))) : 1;

    for (int segment = 0; segment < segments; ++segment) {
        const double t0 = static_cast<double>(segment) / segments;
        const double t1 = static_cast<double>(segment + 1) / segments;
        const double h0 = horizontalMin + (horizontalMax - horizontalMin) * t0;
        const double h1 = horizontalMin + (horizontalMax - horizontalMin) * t1;
        double thickness = kWallThickness;
        if (organic) {
            const double center = (h0 + h1) * 0.5;
            const double verticalCenter = (verticalMin + verticalMax) * 0.5;
            const double n = noise.fbm3(center * 0.35, verticalCenter * 0.2,
                                        (alongX ? outerCoordinate : -outerCoordinate) * 0.3, 3);
            thickness = std::max(0.25, std::min(1.0, kWallThickness + (n - 0.5) * 0.8));
        }
        const double innerCoordinate = outerCoordinate + inwardSign * thickness;
        if (alongX) {
            box(asset, "rock",
                {h0, verticalMin, std::min(outerCoordinate, innerCoordinate)},
                {h1, verticalMax, std::max(outerCoordinate, innerCoordinate)});
        } else {
            box(asset, "rock",
                {std::min(outerCoordinate, innerCoordinate), verticalMin, h0},
                {std::max(outerCoordinate, innerCoordinate), verticalMax, h1});
        }
    }
}

void addWall(Asset& asset,
             const std::string& directionName,
             double baseY,
             double topY,
             const CoherentNoise& noise,
             bool organic) {
    const DirectionInfo& info = direction(directionName);
    const double width = asset.footprintCells[0] * asset.cellSize;
    const double depth = asset.footprintCells[1] * asset.cellSize;
    const bool alongX = directionName == "north" || directionName == "south";
    const double horizontalMin = alongX ? -width * 0.5 : -depth * 0.5;
    const double horizontalMax = alongX ? width * 0.5 : depth * 0.5;
    const double outerCoordinate = directionName == "north" ? -depth * 0.5
                                 : directionName == "south" ? depth * 0.5
                                 : directionName == "west" ? -width * 0.5
                                 : width * 0.5;
    const double inwardSign = (directionName == "north" || directionName == "west") ? 1.0 : -1.0;
    const Port* port = findPort(asset, directionName);

    if (port == nullptr) {
        addWallPanel(asset, info, horizontalMin, horizontalMax, baseY, topY,
                     outerCoordinate, inwardSign, noise, organic);
        return;
    }

    const double openingCenter = alongX ? port->position[0] : port->position[2];
    const double openingMin = openingCenter - port->width * 0.5;
    const double openingMax = openingCenter + port->width * 0.5;
    const double openingBase = port->position[1];
    const double openingTop = openingBase + port->height;

    addWallPanel(asset, info, horizontalMin, openingMin, baseY, topY,
                 outerCoordinate, inwardSign, noise, organic);
    addWallPanel(asset, info, openingMax, horizontalMax, baseY, topY,
                 outerCoordinate, inwardSign, noise, organic);
    addWallPanel(asset, info, openingMin, openingMax, baseY, openingBase,
                 outerCoordinate, inwardSign, noise, organic);
    addWallPanel(asset, info, openingMin, openingMax, openingTop, topY,
                 outerCoordinate, inwardSign, noise, organic);
}

void addShell(Asset& asset, const CoherentNoise& noise, bool organic = false) {
    addFloor(asset);
    if (!organic) addCeiling(asset, asset.wallHeight);
    for (const DirectionInfo& info : kDirections) {
        addWall(asset, info.name, 0.0, asset.wallHeight, noise, organic);
    }
}

Asset buildCorridor(const std::string& name,
                    const std::vector<std::string>& ports,
                    const GeneratorOptions& options,
                    const CoherentNoise& noise) {
    Asset asset = makeAsset(name, "corridor", {1, 1}, options);
    for (const std::string& port : ports) addPort(asset, port, 0);
    addShell(asset, noise);
    return asset;
}

Asset buildRoom(const std::string& name,
                std::array<int, 2> footprint,
                double height,
                bool pillared,
                const GeneratorOptions& options,
                const CoherentNoise& noise) {
    Asset asset = makeAsset(name, "room", footprint, options);
    asset.wallHeight = height;
    for (const DirectionInfo& info : kDirections) {
        const bool alongX = info.name == std::string("north") || info.name == std::string("south");
        const int edgeCount = alongX ? footprint[0] : footprint[1];
        addPort(asset, info.name, edgeCount / 2);
    }
    addShell(asset, noise);
    if (pillared) {
        const double width = footprint[0] * options.cellSize;
        const double depth = footprint[1] * options.cellSize;
        for (double x : {-width * 0.25, width * 0.25}) {
            for (double z : {-depth * 0.25, depth * 0.25}) {
                box(asset, "rock",
                    {x - 0.35, 0.0, z - 0.35},
                    {x + 0.35, height, z + 0.35});
            }
        }
    }
    return asset;
}

Asset buildCave(const GeneratorOptions& options, const CoherentNoise& noise) {
    Asset asset = makeAsset("cave_6x6", "cave", {6, 6}, options);
    addPort(asset, "north", asset.footprintCells[0] / 2);
    addPort(asset, "south", asset.footprintCells[0] / 2);
    addShell(asset, noise, true);

    const double width = asset.footprintCells[0] * asset.cellSize;
    const double depth = asset.footprintCells[1] * asset.cellSize;
    const int resolution = 18;
    std::vector<std::vector<Vec3>> grid(resolution + 1, std::vector<Vec3>(resolution + 1));
    for (int zIndex = 0; zIndex <= resolution; ++zIndex) {
        for (int xIndex = 0; xIndex <= resolution; ++xIndex) {
            const double x = -width * 0.5 + width * xIndex / resolution;
            const double z = -depth * 0.5 + depth * zIndex / resolution;
            const bool edge = xIndex == 0 || zIndex == 0 || xIndex == resolution || zIndex == resolution;
            const double variation = edge ? 0.0 : (noise.fbm3(x * 0.18, 7.3, z * 0.18, 4) - 0.5) * 1.4;
            grid[zIndex][xIndex] = {x, asset.wallHeight + variation, z};
        }
    }
    for (int zIndex = 0; zIndex < resolution; ++zIndex) {
        for (int xIndex = 0; xIndex < resolution; ++xIndex) {
            part(asset, "rock").addQuad(grid[zIndex][xIndex],
                                        grid[zIndex][xIndex + 1],
                                        grid[zIndex + 1][xIndex + 1],
                                        grid[zIndex + 1][xIndex]);
        }
    }
    return asset;
}

Asset buildMineShaft(const GeneratorOptions& options, const CoherentNoise& noise) {
    Asset asset = buildCorridor("mine_shaft", {"north", "south"}, options, noise);
    asset.kind = "mine";
    for (double z : {-1.25, 0.0, 1.25}) {
        for (double x : {-1.45, 1.45}) {
            box(asset, "wood",
                {x - 0.11, 0.0, z - 0.11},
                {x + 0.11, 3.4, z + 0.11});
        }
        box(asset, "wood",
            {-1.56, 3.4, z - 0.11},
            {1.56, 3.65, z + 0.11});
    }
    return asset;
}

Asset buildStairs(const GeneratorOptions& options, const CoherentNoise& noise) {
    Asset asset = makeAsset("stairs_up", "stairs", {1, 1}, options);
    asset.wallHeight = options.wallHeight + options.levelStep;
    addPort(asset, "north", 0, 0);
    addPort(asset, "south", 0, 1);
    addFloor(asset);

    const double cell = options.cellSize;
    for (int step = 0; step < 4; ++step) {
        const double z0 = -cell * 0.5 + cell * step / 4.0;
        const double z1 = -cell * 0.5 + cell * (step + 1) / 4.0;
        const double top = options.levelStep * (step + 1) / 4.0;
        box(asset, "stairs", {-cell * 0.5, 0.0, z0}, {cell * 0.5, top, z1});
    }

    for (const DirectionInfo& info : kDirections) {
        addWall(asset, info.name, 0.0, asset.wallHeight, noise, false);
    }
    addCeiling(asset, asset.wallHeight);
    return asset;
}

}

AssetGenerator::AssetGenerator(GeneratorOptions options) : options_(options) {}

std::vector<Asset> AssetGenerator::generate() const {
    Rng rng(options_.seed);
    std::vector<Asset> assets;
    assets.push_back(buildCorridor("corridor_straight", {"north", "south"}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCorridor("corridor_corner", {"north", "east"}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCorridor("corridor_t", {"north", "east", "west"}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCorridor("corridor_cross", {"north", "east", "south", "west"}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildRoom("room_4x4", {4, 4}, 4.0, false, options_, CoherentNoise(rng.next())));
    assets.push_back(buildRoom("room_6x6_pillared", {6, 6}, 6.0, true, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCave(options_, CoherentNoise(rng.next())));
    assets.push_back(buildMineShaft(options_, CoherentNoise(rng.next())));
    assets.push_back(buildStairs(options_, CoherentNoise(rng.next())));
    return assets;
}

}
