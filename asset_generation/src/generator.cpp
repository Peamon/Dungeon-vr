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
    const int horizontalSegments = organic
        ? std::max(1, static_cast<int>(std::ceil((horizontalMax - horizontalMin) / 1.5))) : 1;
    const int verticalSegments = organic
        ? std::max(1, static_cast<int>(std::ceil((verticalMax - verticalMin) / 1.5))) : 1;

    for (int horizontal = 0; horizontal < horizontalSegments; ++horizontal) {
        const double h0 = horizontalMin + (horizontalMax - horizontalMin) * horizontal / horizontalSegments;
        const double h1 = horizontalMin + (horizontalMax - horizontalMin) * (horizontal + 1) / horizontalSegments;
        for (int vertical = 0; vertical < verticalSegments; ++vertical) {
            const double v0 = verticalMin + (verticalMax - verticalMin) * vertical / verticalSegments;
            const double v1 = verticalMin + (verticalMax - verticalMin) * (vertical + 1) / verticalSegments;
            double thickness = kWallThickness;
            if (organic) {
                const double center = (h0 + h1) * 0.5;
                const double verticalCenter = (v0 + v1) * 0.5;
                const double n = noise.fbm3(center * 0.35, verticalCenter * 0.2,
                                            (alongX ? outerCoordinate : -outerCoordinate) * 0.3, 3);
                thickness = std::max(0.2, std::min(2.0, kWallThickness + (n - 0.5) * 2.4));
            }
            const double innerCoordinate = outerCoordinate + inwardSign * thickness;
            if (alongX) {
                box(asset, "rock",
                    {h0, v0, std::min(outerCoordinate, innerCoordinate)},
                    {h1, v1, std::max(outerCoordinate, innerCoordinate)});
            } else {
                box(asset, "rock",
                    {std::min(outerCoordinate, innerCoordinate), v0, h0},
                    {std::max(outerCoordinate, innerCoordinate), v1, h1});
            }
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

double smoothStep(double edge0, double edge1, double value) {
    const double t = std::max(0.0, std::min(1.0, (value - edge0) / (edge1 - edge0)));
    return t * t * (3.0 - 2.0 * t);
}

Vec3 cavePoint(const Asset& asset, const CoherentNoise& noise, const Vec3& point) {
    const double halfWidth = asset.footprintCells[0] * asset.cellSize * 0.5;
    const double halfDepth = asset.footprintCells[1] * asset.cellSize * 0.5;
    const double edgeX = smoothStep(0.0, 0.75, halfWidth - std::abs(point.x));
    const double edgeZ = smoothStep(0.0, 0.75, halfDepth - std::abs(point.z));
    const double edgeFactor = std::min(edgeX, edgeZ);
    double portFactor = 1.0;

    for (const Port& port : asset.ports) {
        const Vec3 portPosition{port.position[0], port.position[1], port.position[2]};
        const Vec3 normal{port.outerNormal[0], port.outerNormal[1], port.outerNormal[2]};
        const double inside = -dot(point - portPosition, normal);
        const bool alongX = port.id == "north" || port.id == "south";
        const double horizontal = alongX ? point.x - portPosition.x : point.z - portPosition.z;
        const double vertical = point.y - portPosition.y;
        const double dx = std::max(0.0, std::abs(horizontal) - port.width * 0.5);
        const double dy = std::max(0.0, std::max(-vertical, vertical - port.height));
        const double dz = std::max(0.0, inside - 0.5);
        const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        portFactor = std::min(portFactor, smoothStep(0.0, 1.5, distance));
    }

    const double broadX = noise.fbm3(point.x * 0.12 + 13.1, point.y * 0.12 + 7.7, point.z * 0.12 + 3.3, 3) - 0.5;
    const double broadY = noise.fbm3(point.x * 0.12 - 5.2, point.y * 0.12 + 19.1, point.z * 0.12 - 8.4, 3) - 0.5;
    const double broadZ = noise.fbm3(point.x * 0.12 + 21.7, point.y * 0.12 - 11.3, point.z * 0.12 + 17.9, 3) - 0.5;
    const double fineX = noise.fbm3(point.x * 0.45 - 4.2, point.y * 0.45 + 2.8, point.z * 0.45 + 9.1, 3) - 0.5;
    const double fineY = noise.fbm3(point.x * 0.45 + 7.6, point.y * 0.45 - 3.4, point.z * 0.45 + 1.2, 3) - 0.5;
    const double fineZ = noise.fbm3(point.x * 0.45 - 8.8, point.y * 0.45 + 5.5, point.z * 0.45 - 6.3, 3) - 0.5;
    const double factor = edgeFactor * portFactor;
    return point + Vec3{(broadX * 2.8 + fineX * 0.8) * factor,
                        (broadY * 1.4 + fineY * 0.5) * factor,
                        (broadZ * 2.8 + fineZ * 0.8) * factor};
}

void deformCavePart(Asset& asset, MeshPart& meshPart, const CoherentNoise& noise) {
    const TriplanarMapper mapper(meshPart.uvScale);
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    for (std::size_t index = 0; index < meshPart.indices.size(); index += 3) {
        const Vec3 a = cavePoint(asset, noise, meshPart.vertices[meshPart.indices[index]].position);
        const Vec3 b = cavePoint(asset, noise, meshPart.vertices[meshPart.indices[index + 1]].position);
        const Vec3 c = cavePoint(asset, noise, meshPart.vertices[meshPart.indices[index + 2]].position);
        const Vec3 normal = normalized(cross(b - a, c - a));
        const std::uint32_t base = static_cast<std::uint32_t>(vertices.size());
        for (const Vec3& position : {a, b, c}) {
            vertices.push_back({position, normal, mapper.project(position, normal)});
        }
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }
    meshPart.vertices = std::move(vertices);
    meshPart.indices = std::move(indices);
}

void deformCave(Asset& asset, const CoherentNoise& noise) {
    for (MeshPart& meshPart : asset.parts) deformCavePart(asset, meshPart, noise);
}

void addOrientedTriangle(Asset& asset,
                         const std::string& material,
                         const Vec3& a,
                         const Vec3& b,
                         const Vec3& c) {
    const Vec3 normal = cross(b - a, c - a);
    if (length(normal) < 1e-8) return;
    const Vec3 center{0.0, 1.5, 0.0};
    const Vec3 average{(a.x + b.x + c.x) / 3.0,
                       (a.y + b.y + c.y) / 3.0,
                       (a.z + b.z + c.z) / 3.0};
    if (dot(normal, center - average) < 0.0) part(asset, material).addTriangle(a, c, b);
    else part(asset, material).addTriangle(a, b, c);
}

void addOrientedQuad(Asset& asset,
                     const std::string& material,
                     const Vec3& a,
                     const Vec3& b,
                     const Vec3& c,
                     const Vec3& d) {
    addOrientedTriangle(asset, material, a, b, c);
    addOrientedTriangle(asset, material, a, c, d);
}

void addCaveDome(Asset& asset, const CoherentNoise& noise) {
    const double pi = 3.14159265358979323846;
    const int longitudeSegments = 48;
    const int latitudeSegments = 24;
    const double radiusX = asset.footprintCells[0] * asset.cellSize * 0.375;
    const double radiusZ = asset.footprintCells[1] * asset.cellSize * 0.375;
    const double radiusY = asset.wallHeight;
    std::vector<std::vector<Vec3>> grid(latitudeSegments + 1,
                                        std::vector<Vec3>(longitudeSegments + 1));
    for (int latitude = 0; latitude <= latitudeSegments; ++latitude) {
        const double phi = -pi * 0.5 + pi * latitude / latitudeSegments;
        for (int longitude = 0; longitude <= longitudeSegments; ++longitude) {
            const double theta = 2.0 * pi * longitude / longitudeSegments;
            const double directionX = std::cos(phi) * std::cos(theta);
            const double directionY = std::sin(phi);
            const double directionZ = std::cos(phi) * std::sin(theta);
            const double n = noise.fbm3(directionX * 2.7 + 5.1,
                                        directionY * 2.7 - 3.2,
                                        directionZ * 2.7 + 8.4, 4);
            const double radial = 1.0 + (n - 0.5) * 0.55;
            const double x = radiusX * directionX * radial;
            const double z = radiusZ * directionZ * radial;
            const double y = std::max(0.0, radiusY * directionY * radial);
            grid[latitude][longitude] = {x, y, z};
        }
    }
    const Port* northPort = findPort(asset, "north");
    const Port* southPort = findPort(asset, "south");
    const double portX = northPort != nullptr ? northPort->position[0] : 0.0;
    const double openingHalf = northPort != nullptr ? northPort->width * 0.5 : 1.6;
    const double openingHeight = northPort != nullptr ? northPort->height : 3.2;
    for (int latitude = 0; latitude < latitudeSegments; ++latitude) {
        for (int longitude = 0; longitude < longitudeSegments; ++longitude) {
            const Vec3& a = grid[latitude][longitude];
            const Vec3& b = grid[latitude][longitude + 1];
            const Vec3& c = grid[latitude + 1][longitude + 1];
            const Vec3& d = grid[latitude + 1][longitude];
            const Vec3 center{(a.x + b.x + c.x + d.x) * 0.25,
                              (a.y + b.y + c.y + d.y) * 0.25,
                              (a.z + b.z + c.z + d.z) * 0.25};
            const bool nearOpeningX = std::abs(center.x - portX) < openingHalf + 0.35;
            const bool nearOpeningY = center.y > 0.2 && center.y < openingHeight + 0.35;
            const bool northOpening = nearOpeningX && nearOpeningY && center.z < -radiusZ * 0.75;
            const bool southOpening = nearOpeningX && nearOpeningY && center.z > radiusZ * 0.75;
            if ((northPort != nullptr && northOpening) || (southPort != nullptr && southOpening)) continue;
            const std::string material = latitude < latitudeSegments / 2 ? "floor" : "rock";
            addOrientedQuad(asset, material, a, b, c, d);
        }
    }
}

void addCaveTunnel(Asset& asset, int sign) {
    const Port* port = findPort(asset, sign < 0 ? "north" : "south");
    if (port == nullptr) return;
    const double halfDepth = asset.footprintCells[1] * asset.cellSize * 0.5;
    const double halfWidth = 2.0;
    const double openingHalf = port->width * 0.5;
    const double portX = port->position[0];
    const double xLeft = portX - halfWidth;
    const double xRight = portX + halfWidth;
    const double zOuter = sign * halfDepth;
    const double zInner = sign * (halfDepth - 7.0);
    const int segments = 7;
    for (int segment = 0; segment < segments; ++segment) {
        const double z0 = zOuter + (zInner - zOuter) * segment / segments;
        const double z1 = zOuter + (zInner - zOuter) * (segment + 1) / segments;
        const double zMin = std::min(z0, z1);
        const double zMax = std::max(z0, z1);
        box(asset, "floor", {xLeft, -0.5, zMin}, {xRight, 0.0, zMax});
        box(asset, "rock", {xLeft - 0.5, 0.0, zMin}, {xLeft, asset.wallHeight, zMax});
        box(asset, "rock", {xRight, 0.0, zMin}, {xRight + 0.5, asset.wallHeight, zMax});
        box(asset, "rock", {xLeft, asset.wallHeight, zMin}, {xRight, asset.wallHeight + 0.5, zMax});
    }
    const double zFrameInner = zOuter - sign * 0.5;
    const double zMin = std::min(zOuter, zFrameInner);
    const double zMax = std::max(zOuter, zFrameInner);
    const double strip = halfWidth - openingHalf;
    box(asset, "rock", {xLeft, 0.0, zMin}, {xLeft + strip, asset.wallHeight, zMax});
    box(asset, "rock", {xRight - strip, 0.0, zMin}, {xRight, asset.wallHeight, zMax});
    box(asset, "rock", {xLeft + strip, port->height, zMin},
        {xRight - strip, asset.wallHeight, zMax});
}

void addCaveJunctionCollar(Asset& asset, int sign) {
    const Port* port = findPort(asset, sign < 0 ? "north" : "south");
    if (port == nullptr) return;
    const double halfDepth = asset.footprintCells[1] * asset.cellSize * 0.5;
    const double portX = port->position[0];
    const double innerHalfWidth = 2.0;
    const double outerHalfWidth = 3.0;
    const double innerHeight = asset.wallHeight;
    const double outerHeight = asset.wallHeight + 1.0;
    const double zCenter = sign * (halfDepth - 3.5);
    const double zMin = zCenter - 2.5;
    const double zMax = zCenter + 2.5;
    const double xLeft = portX - innerHalfWidth;
    const double xRight = portX + innerHalfWidth;
    box(asset, "floor", {portX - outerHalfWidth, -0.5, zMin},
        {portX + outerHalfWidth, 0.0, zMax});
    box(asset, "rock", {portX - outerHalfWidth, 0.0, zMin},
        {xLeft, outerHeight, zMax});
    box(asset, "rock", {xRight, 0.0, zMin},
        {portX + outerHalfWidth, outerHeight, zMax});
    box(asset, "rock", {xLeft, innerHeight, zMin},
        {xRight, outerHeight, zMax});
}

Asset buildCave(const GeneratorOptions& options, const CoherentNoise& noise) {
    Asset asset = makeAsset("cave_6x6", "cave", {6, 6}, options);
    asset.wallHeight = options.wallHeight + 1.0;
    addPort(asset, "north", asset.footprintCells[0] / 2);
    addPort(asset, "south", asset.footprintCells[0] / 2);
    addCaveDome(asset, noise);
    addCaveTunnel(asset, -1);
    addCaveTunnel(asset, 1);
    deformCave(asset, noise);
    addCaveJunctionCollar(asset, -1);
    addCaveJunctionCollar(asset, 1);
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
