#include "dungeon_assets/exporter.hpp"
#include "dungeon_assets/generator.hpp"
#include "dungeon_assets/mesh.hpp"
#include "dungeon_assets/noise.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void expect(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

const dungeon_assets::Asset& findAsset(const std::vector<dungeon_assets::Asset>& assets,
                                       const std::string& name) {
    for (const dungeon_assets::Asset& asset : assets) {
        if (asset.name == name) return asset;
    }
    throw std::runtime_error("missing asset " + name);
}

const dungeon_assets::Port& findPort(const dungeon_assets::Asset& asset, const std::string& name) {
    for (const dungeon_assets::Port& port : asset.ports) {
        if (port.id == name) return port;
    }
    throw std::runtime_error("missing port " + name);
}

void expectOrganicPort(const dungeon_assets::Asset& asset, const dungeon_assets::Port& port) {
    const dungeon_assets::MeshPart& part = asset.parts.front();
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
    for (std::size_t index = 0; index < part.indices.size(); index += 3) {
        const std::uint32_t vertices[3]{part.indices[index], part.indices[index + 1], part.indices[index + 2]};
        for (int edge = 0; edge < 3; ++edge) {
            edges[std::minmax(vertices[edge], vertices[(edge + 1) % 3])]++;
        }
    }

    const dungeon_assets::Vec3 position{port.position[0], port.position[1], port.position[2]};
    const dungeon_assets::Vec3 normal{port.outerNormal[0], port.outerNormal[1], port.outerNormal[2]};
    double minLateral = 1e9;
    double maxLateral = -1e9;
    int samples = 0;
    for (const auto& entry : edges) {
        if (entry.second != 1) continue;
        for (std::uint32_t id : {entry.first.first, entry.first.second}) {
            const dungeon_assets::Vec3& point = part.vertices[id].position;
            if (std::abs(dungeon_assets::dot(point - position, normal)) > 0.6) continue;
            const double lateral = std::abs(normal.z) > 0.5
                ? std::abs(point.x - position.x) : std::abs(point.z - position.z);
            if (point.y <= 0.75 || point.y >= 2.45 || lateral <= 0.4) continue;
            minLateral = std::min(minLateral, lateral);
            maxLateral = std::max(maxLateral, lateral);
            ++samples;
        }
    }
    expect(samples > 0 && maxLateral - minLateral > 0.08,
           asset.name + " port " + port.id + " contour is still rectangular");
}

std::vector<std::uint8_t> readBytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(input),
                                     std::istreambuf_iterator<char>());
}

std::string readText(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

void testNoise() {
    dungeon_assets::CoherentNoise first(42);
    dungeon_assets::CoherentNoise second(42);
    dungeon_assets::CoherentNoise different(43);
    expect(first.fbm3(1.2, 3.4, 5.6) == second.fbm3(1.2, 3.4, 5.6), "noise is not deterministic");
    expect(first.fbm3(1.2, 3.4, 5.6) != different.fbm3(1.2, 3.4, 5.6), "noise seed has no effect");
    expect(std::abs(first.tileableFbm2(0.2, 0.3) - first.tileableFbm2(1.2, 0.3)) < 1e-9,
           "texture noise is not tileable");
    dungeon_assets::Rng firstRng(7);
    dungeon_assets::Rng secondRng(7);
    expect(firstRng.next() == secondRng.next(), "RNG is not deterministic");
}

void testTriplanar() {
    const dungeon_assets::TriplanarMapper mapper(0.25);
    const auto top = mapper.project({1.0, 2.0, 3.0}, {0.0, 1.0, 0.0});
    expect(std::abs(top[0] - 0.25) < 1e-9 && std::abs(top[1] - 0.75) < 1e-9,
           "top triplanar projection is wrong");
    const auto side = mapper.project({1.0, 2.0, 3.0}, {1.0, 0.0, 0.0});
    expect(std::abs(side[0] - 0.75) < 1e-9 && std::abs(side[1] - 0.5) < 1e-9,
           "side triplanar projection is wrong");

    dungeon_assets::MeshPart part("test", "rock");
    part.addBox({0.0, 0.0, 0.0}, {1.0, 1.0, 1.0});
    expect(part.triangleCount() == 12, "box must contain 12 triangles");
    const dungeon_assets::Bounds bounds = part.bounds();
    expect(bounds.min.x == 0.0 && bounds.max.y == 1.0, "box bounds are wrong");
}

void testAssets() {
    dungeon_assets::GeneratorOptions options;
    options.seed = 1996;
    dungeon_assets::AssetGenerator generator(options);
    const std::vector<dungeon_assets::Asset> assets = generator.generate();
    expect(assets.size() == 15, "expected fifteen modular assets");

    const auto& straight = findAsset(assets, "corridor_straight");
    expect(straight.ports.size() == 2, "straight corridor must have two ports");
    expect(straight.triangleCount() > 0, "straight corridor has no triangles");

    const auto& room = findAsset(assets, "room_4x4");
    const auto& north = findPort(room, "north");
    expect(room.footprintCells[0] == 4 && room.footprintCells[1] == 4, "room footprint is wrong");
    expect(std::abs(north.position[0] - 2.0) < 1e-9 && std::abs(north.position[2] + 8.0) < 1e-9,
           "even room port must align with a cell center");
    expect(std::abs(north.width - 3.2) < 1e-9, "port width must match PlayCanvas");

    const auto& stairs = findAsset(assets, "stairs_up");
    expect(findPort(stairs, "north").levelOffset == 0, "stairs low port is wrong");
    expect(findPort(stairs, "south").levelOffset == 1, "stairs high port is wrong");
    expect(std::abs(findPort(stairs, "south").position[1] - 2.0) < 1e-9,
           "stairs high port must be at one level step");

    const auto& cave = findAsset(assets, "cave_6x6");
    expect(cave.ports.size() == 2 && cave.triangleCount() > 1000, "cave geometry is incomplete");
    double caveMinY = 0.0;
    double caveMaxY = 0.0;
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> caveEdges;
    for (const auto& part : cave.parts) {
        for (const auto& vertex : part.vertices) {
            caveMinY = std::min(caveMinY, vertex.position.y);
            caveMaxY = std::max(caveMaxY, vertex.position.y);
        }
        for (std::size_t index = 0; index < part.indices.size(); index += 3) {
            const auto& a = part.vertices[part.indices[index]].position;
            const auto& b = part.vertices[part.indices[index + 1]].position;
            const auto& c = part.vertices[part.indices[index + 2]].position;
            expect(dungeon_assets::length(dungeon_assets::cross(b - a, c - a)) > 1e-10,
                   "cave contains a degenerate triangle");
            const std::uint32_t vertices[3]{part.indices[index], part.indices[index + 1], part.indices[index + 2]};
            for (int edge = 0; edge < 3; ++edge) {
                caveEdges[std::minmax(vertices[edge], vertices[(edge + 1) % 3])]++;
            }
        }
    }
    expect(caveMaxY - caveMinY > 4.0, "cave must have vertical variation");
    for (const auto& entry : caveEdges) {
        expect(entry.second <= 2, "cave contains a non-manifold edge");
    }
    expect(std::abs(findPort(cave, "north").position[2] + 12.0) < 1e-9,
           "cave north port must remain on the assembly boundary");
    expect(std::abs(findPort(cave, "south").position[2] - 12.0) < 1e-9,
           "cave south port must remain on the assembly boundary");
    for (const auto& port : cave.ports) expectOrganicPort(cave, port);
    const dungeon_assets::Bounds caveBounds = cave.bounds();
    expect(caveBounds.min.x > -12.0 && caveBounds.max.x < 12.0,
           "cave must not have square side walls");
    struct CaveCorridorExpectation {
        std::string name;
        std::array<int, 2> footprint;
        std::size_t portCount;
    };
    const std::vector<CaveCorridorExpectation> caveCorridors{
        {"cave_corridor_straight", {1, 4}, 2},
        {"cave_corridor_corner", {3, 3}, 2},
        {"cave_corridor_t", {3, 3}, 3},
        {"cave_corridor_cross", {3, 3}, 4},
        {"cave_corridor_straight_2x1", {1, 2}, 2},
        {"cave_corridor_straight_3x1", {1, 3}, 2},
    };
    for (const auto& expected : caveCorridors) {
        const auto& asset = findAsset(assets, expected.name);
        expect(asset.kind == "corridor", "cave corridor has the wrong kind");
        expect(asset.footprintCells == expected.footprint, "cave corridor footprint mismatch");
        expect(asset.footprintCells[0] > 1 || asset.footprintCells[1] > 1,
               "cave corridor must span multiple cells");
        expect(asset.ports.size() == expected.portCount, "cave corridor has the wrong port count");
        expect(asset.triangleCount() > 100, "cave corridor geometry is incomplete");
        for (const auto& port : asset.ports) {
            expect(std::abs(port.width - 3.2) < 1e-9 && std::abs(port.height - 3.2) < 1e-9,
                   "cave corridor port metadata must match PlayCanvas");
            expectOrganicPort(asset, port);
        }
    }

    const auto& mine = findAsset(assets, "mine_shaft");
    bool hasWood = false;
    for (const auto& part : mine.parts) hasWood = hasWood || part.material == "wood";
    expect(hasWood, "mine shaft must contain wooden supports");

    const auto repeated = generator.generate();
    expect(repeated[0].triangleCount() == straight.triangleCount(), "asset generation is not deterministic");
}

void testCaveSeeds() {
    const std::array<std::uint64_t, 3> seeds{{7, 42, 123456}};
    const std::array<const char*, 7> caveAssets{{
        "cave_6x6",
        "cave_corridor_straight",
        "cave_corridor_corner",
        "cave_corridor_t",
        "cave_corridor_cross",
        "cave_corridor_straight_2x1",
        "cave_corridor_straight_3x1",
    }};
    for (std::uint64_t seed : seeds) {
        dungeon_assets::GeneratorOptions options;
        options.seed = seed;
        dungeon_assets::AssetGenerator generator(options);
        const std::vector<dungeon_assets::Asset> assets = generator.generate();
        for (const char* name : caveAssets) {
            expect(findAsset(assets, name).triangleCount() > 100,
                   std::string(name) + " is incomplete for seed " + std::to_string(seed));
        }
    }
}

void testExport() {
    dungeon_assets::GeneratorOptions options;
    options.seed = 1996;
    options.textureSize = 32;
    dungeon_assets::AssetGenerator generator(options);
    const auto assets = generator.generate();
    const std::filesystem::path output = std::filesystem::temp_directory_path() / "dungeon_assets_cpp_test";
    std::filesystem::remove_all(output);
    dungeon_assets::exportAssets(assets, options, output.string());

    const std::filesystem::path glbPath = output / "corridor_straight.glb";
    const std::filesystem::path manifestPath = output / "manifest.json";
    const std::filesystem::path texturePath = output / "textures" / "rock.png";
    expect(std::filesystem::exists(glbPath), "GLB was not exported");
    expect(std::filesystem::exists(manifestPath), "manifest was not exported");
    expect(std::filesystem::exists(texturePath), "PNG texture was not exported");

    const auto glb = readBytes(glbPath);
    expect(glb.size() > 1000, "GLB is unexpectedly small");
    expect(glb[0] == 'g' && glb[1] == 'l' && glb[2] == 'T' && glb[3] == 'F', "GLB magic is wrong");
    expect(glb[4] == 2 && glb[5] == 0 && glb[6] == 0 && glb[7] == 0, "GLB version is wrong");
    const std::string glbText(glb.begin(), glb.end());
    expect(glbText.find("baseColorFactor") != std::string::npos, "GLB material lacks baseColorFactor");
    expect(glbText.find("doubleSided") != std::string::npos, "GLB material is not double-sided");
    const auto png = readBytes(texturePath);
    expect(png.size() > 8 && png[0] == 137 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G',
           "PNG signature is wrong");

    const std::string manifest = readText(manifestPath);
    expect(manifest.find("\"triplanar\"") != std::string::npos, "manifest lacks triplanar metadata");
    expect(manifest.find("corridor_straight") != std::string::npos, "manifest lacks assets");
    expect(manifest.find("\"level_offset\":1") != std::string::npos, "manifest lacks stair levels");
    std::filesystem::remove_all(output);
}

}

int main() {
    try {
        testNoise();
        testTriplanar();
        testAssets();
        testCaveSeeds();
        testExport();
        std::cout << "All asset generation tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
