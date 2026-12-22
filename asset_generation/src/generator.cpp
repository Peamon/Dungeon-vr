#include "dungeon_assets/generator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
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

enum class CaveMode { Cavern, Corridor };

class CaveMarcher {
public:
    CaveMarcher(const GeneratorOptions& options, const CoherentNoise& noise)
        : CaveMarcher(options, noise, CaveMode::Cavern, "cave_6x6", {6, 6}, {"north", "south"}, {3, 3}) {}

    CaveMarcher(const GeneratorOptions& options,
                const CoherentNoise& noise,
                CaveMode mode,
                const std::string& name,
                std::array<int, 2> footprint,
                const std::vector<std::string>& ports,
                const std::vector<int>& edgeCells)
        : options_(options), noise_(noise), mode_(mode), portDirections_(ports),
          portEdgeCells_(edgeCells), assetName_(name), footprint_(footprint) {
        if (portEdgeCells_.size() != portDirections_.size()) {
            throw std::invalid_argument("port edge cell count mismatch");
        }
        if (mode_ == CaveMode::Cavern) {
            assetKind_ = "cave";
            halfWidth_ = options.cellSize * 3.0;
            halfDepth_ = options.cellSize * 3.0;
            wallHeight_ = options.wallHeight + 1.0;
            nx_ = 32;
            ny_ = 10;
            nz_ = 32;
        } else {
            assetKind_ = "corridor";
            halfWidth_ = footprint_[0] * options.cellSize * 0.5;
            halfDepth_ = footprint_[1] * options.cellSize * 0.5;
            wallHeight_ = options.wallHeight + 1.0;
            nx_ = std::max(16, static_cast<int>(std::ceil(2.0 * halfWidth_ / 0.4)));
            ny_ = 24;
            nz_ = std::max(16, static_cast<int>(std::ceil(2.0 * halfDepth_ / 0.4)));
        }
        stepX_ = 2.0 * halfWidth_ / nx_;
        stepY_ = (wallHeight_ + 2.0) / ny_;
        stepZ_ = 2.0 * halfDepth_ / nz_;

        const std::size_t count = static_cast<std::size_t>(nx_ + 1) * (ny_ + 1) * (nz_ + 1);
        positions_.resize(count);
        values_.resize(count);
        for (int k = 0; k <= nz_; ++k) {
            for (int j = 0; j <= ny_; ++j) {
                for (int i = 0; i <= nx_; ++i) {
                    const Vec3 point{-halfWidth_ + 2.0 * halfWidth_ * i / nx_,
                                     -1.0 + (wallHeight_ + 2.0) * j / ny_,
                                     -halfDepth_ + 2.0 * halfDepth_ * k / nz_};
                    const std::size_t index = gridIndex(i, j, k);
                    positions_[index] = point;
                    values_[index] = sdf(point);
                    if (std::abs(values_[index]) < 1e-6) values_[index] = 1e-6;
                }
            }
        }
    }

    Asset build() {
        std::vector<std::uint32_t> indices;
        const std::array<std::array<int, 4>, 6> tetrahedra{{
            {{0, 1, 3, 7}}, {{0, 1, 5, 7}}, {{0, 2, 3, 7}},
            {{0, 2, 6, 7}}, {{0, 4, 5, 7}}, {{0, 4, 6, 7}},
        }};
        for (int k = 0; k < nz_; ++k) {
            for (int j = 0; j < ny_; ++j) {
                for (int i = 0; i < nx_; ++i) {
                    const std::array<int, 8> cube{{
                        gridIndex(i, j, k), gridIndex(i + 1, j, k),
                        gridIndex(i, j + 1, k), gridIndex(i + 1, j + 1, k),
                        gridIndex(i, j, k + 1), gridIndex(i + 1, j, k + 1),
                        gridIndex(i, j + 1, k + 1), gridIndex(i + 1, j + 1, k + 1),
                    }};
                    for (const auto& tetrahedron : tetrahedra) {
                        const std::array<int, 4> ids{cube[tetrahedron[0]], cube[tetrahedron[1]],
                                                     cube[tetrahedron[2]], cube[tetrahedron[3]]};
                        processTetrahedron(ids, indices);
                    }
                }
            }
        }

        for (std::size_t index = 0; index < indices.size(); index += 3) {
            const Vec3& a = edgePositions_[indices[index]];
            const Vec3& b = edgePositions_[indices[index + 1]];
            const Vec3& c = edgePositions_[indices[index + 2]];
            const Vec3 normal = cross(b - a, c - a);
            const Vec3 center{(a.x + b.x + c.x) / 3.0,
                              (a.y + b.y + c.y) / 3.0,
                              (a.z + b.z + c.z) / 3.0};
            if (dot(normal, gradient(center)) > 0.0) std::swap(indices[index + 1], indices[index + 2]);
        }

        MeshPart cavePart(assetName_, "rock", kUvScale);
        cavePart.vertices.resize(edgePositions_.size());
        const TriplanarMapper mapper(kUvScale);
        for (std::size_t index = 0; index < edgePositions_.size(); ++index) {
            const Vec3& point = edgePositions_[index];
            const Vec3 normal = normalized(gradient(point) * -1.0);
            cavePart.vertices[index] = {point, normal, mapper.project(point, normal)};
        }
        cavePart.indices = std::move(indices);

        Asset asset = makeAsset(assetName_, assetKind_, footprint_, options_);
        asset.wallHeight = wallHeight_;
        for (std::size_t index = 0; index < portDirections_.size(); ++index) {
            addPort(asset, portDirections_[index], portEdgeCells_[index]);
        }
        asset.parts.push_back(std::move(cavePart));
        validate(asset);
        return asset;
    }

private:
    int gridIndex(int i, int j, int k) const {
        return (k * (ny_ + 1) + j) * (nx_ + 1) + i;
    }

    Vec3 portPosition(const DirectionInfo& info, int edgeCell) const {
        const double width = footprint_[0] * options_.cellSize;
        const double depth = footprint_[1] * options_.cellSize;
        const bool alongX = info.name == std::string("north") || info.name == std::string("south");
        const int edgeCount = alongX ? footprint_[0] : footprint_[1];
        edgeCell = std::max(0, std::min(edgeCell, edgeCount - 1));
        const double offset = (static_cast<double>(edgeCell) - (edgeCount - 1) * 0.5) * options_.cellSize;
        if (info.name == std::string("north")) return {offset, 0.0, -depth * 0.5};
        if (info.name == std::string("south")) return {offset, 0.0, depth * 0.5};
        if (info.name == std::string("east")) return {width * 0.5, 0.0, offset};
        return {-width * 0.5, 0.0, offset};
    }

    double boxSdf(const Vec3& point, const Vec3& center, const Vec3& half) const {
        const Vec3 q{point.x - center.x, point.y - center.y, point.z - center.z};
        const Vec3 d{std::abs(q.x) - half.x, std::abs(q.y) - half.y, std::abs(q.z) - half.z};
        const Vec3 outside{std::max(d.x, 0.0), std::max(d.y, 0.0), std::max(d.z, 0.0)};
        return length(outside) + std::min(std::max(d.x, std::max(d.y, d.z)), 0.0);
    }

    double corridorSdf(const Vec3& point) const {
        double result = 1e9;
        for (std::size_t index = 0; index < portDirections_.size(); ++index) {
            const DirectionInfo& info = direction(portDirections_[index]);
            Vec3 end = portPosition(info, portEdgeCells_[index]);
            end.y = 1.6;
            end = end + info.normal * 0.5;
            if (std::abs(info.normal.z) > 0.5) {
                const double zMin = std::min(0.0, end.z);
                const double zMax = std::max(0.0, end.z);
                result = std::min(result, boxSdf(point,
                    {end.x, 1.6, (zMin + zMax) * 0.5},
                    {1.6, 1.6, (zMax - zMin) * 0.5}));
            } else {
                const double xMin = std::min(0.0, end.x);
                const double xMax = std::max(0.0, end.x);
                result = std::min(result, boxSdf(point,
                    {(xMin + xMax) * 0.5, 1.6, end.z},
                    {(xMax - xMin) * 0.5, 1.6, 1.6}));
            }
        }
        result = std::min(result, boxSdf(point, {0.0, 1.6, 0.0}, {1.6, 1.6, 1.6}));
        result = std::max(result, -point.y);

        double noiseFactor = smoothStep(0.0, 0.75, point.y);
        for (std::size_t index = 0; index < portDirections_.size(); ++index) {
            const DirectionInfo& info = direction(portDirections_[index]);
            const Vec3 portPoint = portPosition(info, portEdgeCells_[index]);
            const double normalDistance = dot(point - portPoint, info.normal);
            noiseFactor *= smoothStep(0.0, 1.0, std::abs(normalDistance));
        }
        const double boundaryFactor = smoothStep(0.0, 0.75, halfWidth_ - std::abs(point.x)) *
                                      smoothStep(0.0, 0.75, halfDepth_ - std::abs(point.z));
        noiseFactor *= boundaryFactor;
        const double broad = noise_.fbm3(point.x * 0.18 + 4.2, point.y * 0.18 - 1.7,
                                         point.z * 0.18 + 8.3, 4) - 0.5;
        const double detail = noise_.fbm3(point.x * 0.55 - 2.1, point.y * 0.55 + 5.4,
                                          point.z * 0.55 - 3.7, 3) - 0.5;
        result += (broad * 1.2 + detail * 0.5) * noiseFactor;
        return result;
    }

    double sdf(const Vec3& point) const {
        if (mode_ == CaveMode::Corridor) return corridorSdf(point);

        const double radiusX = halfWidth_ * 0.75;
        const double radiusY = wallHeight_;
        const double radiusZ = halfDepth_ * 0.75;
        const Vec3 scaled{point.x / radiusX, point.y / radiusY, point.z / radiusZ};
        double cave = (length(scaled) - 1.0) * 4.0;
        const double portFactor = 1.0 - smoothStep(10.5, 11.5, std::abs(point.z));
        const double floorFactor = smoothStep(0.0, 0.75, point.y);
        const double noiseFactor = portFactor * floorFactor;
        cave += (noise_.fbm3(point.x * 0.22 + 3.1, point.y * 0.22 - 7.2,
                             point.z * 0.22 + 5.4, 4) - 0.5) * 1.1 * noiseFactor;
        cave = std::max(cave, -point.y);

        const double portX = options_.cellSize * 0.5;
        const double outerTunnel = boxSdf(point, {portX, 1.6, 0.0}, {1.6, 1.6, halfDepth_ + 2.0});
        const double innerTunnel = boxSdf(point, {portX, 2.5, 0.0}, {2.5, 2.5, 8.0});
        double result = std::min(cave, std::min(outerTunnel, innerTunnel));
        result += (noise_.fbm3(point.x * 0.45 - 2.3, point.y * 0.45 + 4.1,
                               point.z * 0.45 - 6.2, 3) - 0.5) * 0.35 * noiseFactor;
        return result;
    }

    Vec3 gradient(const Vec3& point) const {
        const double epsilon = 0.05;
        return {(sdf(point + Vec3{epsilon, 0.0, 0.0}) - sdf(point - Vec3{epsilon, 0.0, 0.0})) / (2.0 * epsilon),
                (sdf(point + Vec3{0.0, epsilon, 0.0}) - sdf(point - Vec3{0.0, epsilon, 0.0})) / (2.0 * epsilon),
                (sdf(point + Vec3{0.0, 0.0, epsilon}) - sdf(point - Vec3{0.0, 0.0, epsilon})) / (2.0 * epsilon)};
    }

    std::uint32_t edgeVertex(int a, int b) {
        if (a > b) std::swap(a, b);
        const auto key = std::make_pair(a, b);
        const auto found = edgeCache_.find(key);
        if (found != edgeCache_.end()) return found->second;
        const double t = values_[a] / (values_[a] - values_[b]);
        const Vec3 point = positions_[a] + (positions_[b] - positions_[a]) * t;
        const std::uint32_t index = static_cast<std::uint32_t>(edgePositions_.size());
        edgePositions_.push_back(point);
        edgeCache_[key] = index;
        return index;
    }

    void processTetrahedron(const std::array<int, 4>& tetrahedron,
                            std::vector<std::uint32_t>& indices) {
        int mask = 0;
        int count = 0;
        for (int index = 0; index < 4; ++index) {
            if (values_[tetrahedron[index]] < 0.0) {
                mask |= 1 << index;
                ++count;
            }
        }
        if (count == 0 || count == 4) return;

        auto edge = [&](int a, int b) { return edgeVertex(tetrahedron[a], tetrahedron[b]); };
        auto addTriangle = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
            if (a == b || b == c || a == c) return;
            const Vec3& pa = edgePositions_[a];
            const Vec3& pb = edgePositions_[b];
            const Vec3& pc = edgePositions_[c];
            if (length(cross(pb - pa, pc - pa)) < 1e-10) return;
            indices.push_back(a);
            indices.push_back(b);
            indices.push_back(c);
        };

        if (count == 1 || count == 3) {
            int different = 0;
            if (count == 1) {
                for (int index = 0; index < 4; ++index) if (mask & (1 << index)) different = index;
            } else {
                for (int index = 0; index < 4; ++index) if (!(mask & (1 << index))) different = index;
            }
            int others[3];
            int otherCount = 0;
            for (int index = 0; index < 4; ++index) {
                if (index != different) others[otherCount++] = index;
            }
            const std::uint32_t a = edge(different, others[0]);
            const std::uint32_t b = edge(different, others[1]);
            const std::uint32_t c = edge(different, others[2]);
            addTriangle(a, b, c);
            return;
        }

        int inside[2];
        int outside[2];
        int insideCount = 0;
        int outsideCount = 0;
        for (int index = 0; index < 4; ++index) {
            if (mask & (1 << index)) inside[insideCount++] = index;
            else outside[outsideCount++] = index;
        }
        const std::uint32_t ac = edge(inside[0], outside[0]);
        const std::uint32_t ad = edge(inside[0], outside[1]);
        const std::uint32_t bd = edge(inside[1], outside[1]);
        const std::uint32_t bc = edge(inside[1], outside[0]);
        addTriangle(ac, ad, bd);
        addTriangle(ac, bd, bc);
    }

    void validate(const Asset& asset) const {
        const MeshPart& part = asset.parts.front();
        std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
        for (std::size_t index = 0; index < part.indices.size(); index += 3) {
            const std::uint32_t vertices[3]{part.indices[index], part.indices[index + 1], part.indices[index + 2]};
            for (int edge = 0; edge < 3; ++edge) {
                const std::uint32_t a = vertices[edge];
                const std::uint32_t b = vertices[(edge + 1) % 3];
                edges[std::minmax(a, b)]++;
            }
        }

        auto portData = [&](const Port& port) {
            const Vec3 position{port.position[0], port.position[1], port.position[2]};
            const Vec3 normal{port.outerNormal[0], port.outerNormal[1], port.outerNormal[2]};
            return std::make_tuple(position, normal);
        };
        auto exactPort = [&](const Vec3& point, const Port& port) {
            const auto [position, normal] = portData(port);
            if (std::abs(dot(point - position, normal)) > 1e-3) return false;
            const double lateral = std::abs(normal.z) > 0.5
                ? std::abs(point.x - position.x) : std::abs(point.z - position.z);
            return lateral <= port.width * 0.5 + 1e-3 &&
                   point.y >= -1e-3 && point.y <= port.height + 1e-3;
        };
        auto nearPort = [&](const Vec3& point, const Port& port) {
            const auto [position, normal] = portData(port);
            const double normalDistance = dot(point - position, normal);
            const double normalStep = std::abs(normal.x) > 0.5 ? stepX_ : stepZ_;
            if (std::abs(normalDistance) > normalStep * 1.5) return false;
            const double lateral = std::abs(normal.z) > 0.5
                ? std::abs(point.x - position.x) : std::abs(point.z - position.z);
            const double lateralStep = std::abs(normal.z) > 0.5 ? stepX_ : stepZ_;
            return lateral <= port.width * 0.5 + lateralStep * 1.5 &&
                   point.y >= -stepY_ * 1.5 && point.y <= port.height + stepY_ * 1.5;
        };

        std::vector<bool> openPorts(asset.ports.size(), false);
        for (const auto& entry : edges) {
            if (entry.second > 2) throw std::runtime_error("non-manifold cave edge");
            if (entry.second != 1) continue;
            const Vec3& a = part.vertices[entry.first.first].position;
            const Vec3& b = part.vertices[entry.first.second].position;
            if (length(b - a) < 1e-4) continue;
            bool matched = false;
            for (std::size_t index = 0; index < asset.ports.size(); ++index) {
                const Port& port = asset.ports[index];
                if (exactPort(a, port) && exactPort(b, port)) {
                    openPorts[index] = true;
                    matched = true;
                    break;
                }
                if (nearPort(a, port) && nearPort(b, port)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                throw std::runtime_error("unexpected cave boundary hole at (" +
                    std::to_string(a.x) + "," + std::to_string(a.y) + "," + std::to_string(a.z) + ") to (" +
                    std::to_string(b.x) + "," + std::to_string(b.y) + "," + std::to_string(b.z) + ")");
            }
        }
        for (bool open : openPorts) {
            if (!open) throw std::runtime_error("cave port is not open");
        }

        for (std::size_t index = 0; index < part.indices.size(); index += 3) {
            const Vec3& a = part.vertices[part.indices[index]].position;
            const Vec3& b = part.vertices[part.indices[index + 1]].position;
            const Vec3& c = part.vertices[part.indices[index + 2]].position;
            const Vec3 normal = cross(b - a, c - a);
            const Vec3 center{(a.x + b.x + c.x) / 3.0,
                              (a.y + b.y + c.y) / 3.0,
                              (a.z + b.z + c.z) / 3.0};
            if (dot(normal, gradient(center)) > 1e-6) {
                throw std::runtime_error("inconsistent cave triangle winding");
            }
        }
    }

    GeneratorOptions options_;
    const CoherentNoise& noise_;
    CaveMode mode_;
    std::vector<std::string> portDirections_;
    std::vector<int> portEdgeCells_;
    std::string assetName_;
    std::string assetKind_;
    std::array<int, 2> footprint_{1, 1};
    double halfWidth_ = 0.0;
    double halfDepth_ = 0.0;
    double wallHeight_ = 0.0;
    double stepX_ = 0.0;
    double stepY_ = 0.0;
    double stepZ_ = 0.0;
    int nx_ = 0;
    int ny_ = 0;
    int nz_ = 0;
    std::vector<Vec3> positions_;
    std::vector<double> values_;
    std::vector<Vec3> edgePositions_;
    std::map<std::pair<int, int>, std::uint32_t> edgeCache_;
};

Asset buildCave(const GeneratorOptions& options, const CoherentNoise& noise) {
    CaveMarcher marcher(options, noise);
    return marcher.build();
}

Asset buildCaveCorridor(const std::string& name,
                        std::array<int, 2> footprint,
                        const std::vector<std::string>& ports,
                        const std::vector<int>& edgeCells,
                        const GeneratorOptions& options,
                        const CoherentNoise& noise) {
    CaveMarcher marcher(options, noise, CaveMode::Corridor, name, footprint, ports, edgeCells);
    return marcher.build();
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
    assets.push_back(buildCaveCorridor("cave_corridor_straight", {1, 4}, {"north", "south"}, {0, 0}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCaveCorridor("cave_corridor_corner", {3, 3}, {"north", "east"}, {1, 1}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCaveCorridor("cave_corridor_t", {3, 3}, {"north", "east", "west"}, {1, 1, 1}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCaveCorridor("cave_corridor_cross", {3, 3}, {"north", "east", "south", "west"}, {1, 1, 1, 1}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCaveCorridor("cave_corridor_straight_2x1", {1, 2}, {"north", "south"}, {0, 0}, options_, CoherentNoise(rng.next())));
    assets.push_back(buildCaveCorridor("cave_corridor_straight_3x1", {1, 3}, {"north", "south"}, {0, 0}, options_, CoherentNoise(rng.next())));
    return assets;
}

}
