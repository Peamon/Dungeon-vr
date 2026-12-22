#include "dungeon_assets/exporter.hpp"

#include "dungeon_assets/noise.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace dungeon_assets {
namespace {

using Bytes = std::vector<std::uint8_t>;
using TextureImages = std::array<Bytes, 4>;

struct TextureDefinition {
    const char* name;
    int kind;
};

const std::array<TextureDefinition, 4> kTextures{{
    {"rock", 0},
    {"floor", 1},
    {"wood", 2},
    {"stairs", 3},
}};

void appendU16(Bytes& output, std::uint16_t value) {
    output.push_back(static_cast<std::uint8_t>(value & 0xff));
    output.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
}

void appendU32(Bytes& output, std::uint32_t value) {
    output.push_back(static_cast<std::uint8_t>(value & 0xff));
    output.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
    output.push_back(static_cast<std::uint8_t>((value >> 16) & 0xff));
    output.push_back(static_cast<std::uint8_t>((value >> 24) & 0xff));
}

void appendBigU32(Bytes& output, std::uint32_t value) {
    output.push_back(static_cast<std::uint8_t>((value >> 24) & 0xff));
    output.push_back(static_cast<std::uint8_t>((value >> 16) & 0xff));
    output.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
    output.push_back(static_cast<std::uint8_t>(value & 0xff));
}

void appendFloat(Bytes& output, float value) {
    std::uint32_t bits = 0;
    static_assert(sizeof(bits) == sizeof(value), "float size");
    std::memcpy(&bits, &value, sizeof(bits));
    appendU32(output, bits);
}

void appendBytes(Bytes& output, const Bytes& input) {
    output.insert(output.end(), input.begin(), input.end());
}

void align4(Bytes& output) {
    while (output.size() % 4 != 0) output.push_back(0);
}

std::string jsonEscape(const std::string& value) {
    std::string result;
    for (char character : value) {
        switch (character) {
            case '\\': result += "\\\\"; break;
            case '"': result += "\\\""; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: result += character; break;
        }
    }
    return result;
}

std::string number(double value) {
    std::ostringstream output;
    output << std::setprecision(9) << value;
    return output.str();
}

std::string join(const std::vector<std::string>& values, const std::string& separator) {
    std::string result;
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (index != 0) result += separator;
        result += values[index];
    }
    return result;
}

std::uint32_t crc32(const Bytes& data) {
    std::uint32_t crc = 0xffffffffU;
    for (std::uint8_t byte : data) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
        }
    }
    return ~crc;
}

std::uint32_t adler32(const Bytes& data) {
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (std::uint8_t byte : data) {
        a = (a + byte) % 65521U;
        b = (b + a) % 65521U;
    }
    return (b << 16) | a;
}

Bytes makeZlib(const Bytes& data) {
    Bytes output{0x78, 0x01};
    std::size_t offset = 0;
    do {
        const std::size_t remaining = data.size() - offset;
        const std::size_t blockSize = std::min<std::size_t>(65535, remaining);
        const bool finalBlock = offset + blockSize == data.size();
        output.push_back(finalBlock ? 1 : 0);
        const std::uint16_t length = static_cast<std::uint16_t>(blockSize);
        appendU16(output, length);
        appendU16(output, static_cast<std::uint16_t>(~length));
        if (blockSize != 0) output.insert(output.end(), data.begin() + offset, data.begin() + offset + blockSize);
        offset += blockSize;
    } while (offset < data.size());
    appendBigU32(output, adler32(data));
    return output;
}

void addPngChunk(Bytes& png, const char type[4], const Bytes& data) {
    appendBigU32(png, static_cast<std::uint32_t>(data.size()));
    const std::size_t crcStart = png.size();
    for (int index = 0; index < 4; ++index) png.push_back(static_cast<std::uint8_t>(type[index]));
    appendBytes(png, data);
    Bytes crcData(png.begin() + crcStart, png.end());
    appendBigU32(png, crc32(crcData));
}

Bytes makePng(int size, const Bytes& rgb) {
    Bytes scanlines;
    scanlines.reserve(static_cast<std::size_t>(size) * (static_cast<std::size_t>(size) * 3 + 1));
    for (int y = 0; y < size; ++y) {
        scanlines.push_back(0);
        const std::size_t rowStart = static_cast<std::size_t>(y) * size * 3;
        scanlines.insert(scanlines.end(), rgb.begin() + rowStart, rgb.begin() + rowStart + size * 3);
    }

    Bytes png{137, 80, 78, 71, 13, 10, 26, 10};
    Bytes header;
    appendBigU32(header, static_cast<std::uint32_t>(size));
    appendBigU32(header, static_cast<std::uint32_t>(size));
    header.push_back(8);
    header.push_back(2);
    header.push_back(0);
    header.push_back(0);
    header.push_back(0);
    addPngChunk(png, "IHDR", header);
    addPngChunk(png, "IDAT", makeZlib(scanlines));
    addPngChunk(png, "IEND", {});
    return png;
}

std::uint8_t channel(double value) {
    return static_cast<std::uint8_t>(std::max(0.0, std::min(255.0, std::round(value))));
}

double pixelGrain(int x, int y, std::uint64_t seed) {
    std::uint64_t value = seed + static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL
                        + static_cast<std::uint64_t>(y) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    value ^= value >> 31;
    return static_cast<double>(value >> 11) * (1.0 / 9007199254740992.0) - 0.5;
}

Bytes makeTexture(int size, int kind, std::uint64_t seed) {
    CoherentNoise noise(seed);
    Bytes rgb(static_cast<std::size_t>(size) * size * 3);
    const double pi = 3.14159265358979323846;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const double u = (x + 0.5) / size;
            const double v = (y + 0.5) / size;
            const double broad = noise.tileableFbm2(u, v, 4, 5);
            const double detail = noise.tileableFbm2(u + 0.37, v + 0.11, 32, 4);
            const double grain = pixelGrain(x, y, seed + kind * 0x9e3779b97f4a7c15ULL);
            double r = 0.0;
            double g = 0.0;
            double b = 0.0;
            if (kind == 0) {
                const double crack = std::abs(noise.tileableFbm2(u + 0.5, v + 0.5, 8, 3) - 0.5);
                double base = 50.0 + broad * 80.0 + (detail - 0.5) * 70.0 + grain * 25.0;
                if (crack < 0.035) base *= 0.45;
                if (detail > 0.78) base += 25.0;
                r = base * 1.08;
                g = base;
                b = base * 0.88;
            } else if (kind == 1) {
                double base = 35.0 + broad * 65.0 + (detail - 0.5) * 55.0 + grain * 20.0;
                if (grain > 0.35) base += 35.0;
                r = base * 1.1;
                g = base * 0.95;
                b = base * 0.75;
            } else if (kind == 2) {
                const double bands = 0.5 + 0.5 * std::sin(2.0 * pi * (u * 12.0 + broad * 0.35));
                const double base = 55.0 + bands * 90.0 + (detail - 0.5) * 35.0 + grain * 15.0;
                r = base * 1.25;
                g = base * 0.75;
                b = base * 0.45;
            } else {
                const double base = 50.0 + broad * 75.0 + (detail - 0.5) * 45.0 + grain * 20.0;
                r = base * 1.15;
                g = base * 0.9;
                b = base * 0.65;
            }
            const std::size_t index = (static_cast<std::size_t>(y) * size + x) * 3;
            rgb[index] = channel(r);
            rgb[index + 1] = channel(g);
            rgb[index + 2] = channel(b);
        }
    }
    return rgb;
}

TextureImages makeTextures(const GeneratorOptions& options) {
    TextureImages images;
    for (std::size_t index = 0; index < kTextures.size(); ++index) {
        images[index] = makePng(options.textureSize,
                                makeTexture(options.textureSize, kTextures[index].kind,
                                            options.seed + index * 0x9e3779b97f4a7c15ULL));
    }
    return images;
}

void writeBinary(const std::filesystem::path& path, const Bytes& data) {
    std::ofstream output(path, std::ios::binary);
    if (!output) throw std::runtime_error("cannot write " + path.string());
    output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!output) throw std::runtime_error("failed writing " + path.string());
}

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary);
    if (!output) throw std::runtime_error("cannot write " + path.string());
    output << text;
    if (!output) throw std::runtime_error("failed writing " + path.string());
}

std::size_t addBufferView(Bytes& binary,
                          std::vector<std::string>& views,
                          const Bytes& data,
                          std::uint32_t target) {
    align4(binary);
    const std::uint32_t offset = static_cast<std::uint32_t>(binary.size());
    const std::uint32_t length = static_cast<std::uint32_t>(data.size());
    appendBytes(binary, data);
    std::ostringstream json;
    json << "{\"buffer\":0,\"byteOffset\":" << offset << ",\"byteLength\":" << length;
    if (target != 0) json << ",\"target\":" << target;
    json << "}";
    views.push_back(json.str());
    return views.size() - 1;
}

std::size_t addAccessor(std::vector<std::string>& accessors,
                        std::size_t view,
                        int componentType,
                        std::size_t count,
                        const std::string& type,
                        const Bounds* bounds = nullptr) {
    std::ostringstream json;
    json << "{\"bufferView\":" << view << ",\"componentType\":" << componentType
         << ",\"count\":" << count << ",\"type\":\"" << type << "\"";
    if (bounds != nullptr) {
        json << ",\"min\":[" << number(bounds->min.x) << ',' << number(bounds->min.y) << ',' << number(bounds->min.z) << ']'
             << ",\"max\":[" << number(bounds->max.x) << ',' << number(bounds->max.y) << ',' << number(bounds->max.z) << ']';
    }
    json << "}";
    accessors.push_back(json.str());
    return accessors.size() - 1;
}

int materialIndex(const std::string& material) {
    for (std::size_t index = 0; index < kTextures.size(); ++index) {
        if (material == kTextures[index].name) return static_cast<int>(index);
    }
    return 0;
}

void writeGlb(const std::filesystem::path& path,
              const Asset& asset,
              const GeneratorOptions& options,
              const TextureImages& images) {
    Bytes binary;
    std::vector<std::string> views;
    std::vector<std::string> accessors;
    std::vector<std::string> primitives;

    for (const MeshPart& meshPart : asset.parts) {
        if (meshPart.vertices.empty()) continue;
        Bytes positions;
        Bytes normals;
        Bytes uvs;
        for (const Vertex& vertex : meshPart.vertices) {
            appendFloat(positions, static_cast<float>(vertex.position.x));
            appendFloat(positions, static_cast<float>(vertex.position.y));
            appendFloat(positions, static_cast<float>(vertex.position.z));
            appendFloat(normals, static_cast<float>(vertex.normal.x));
            appendFloat(normals, static_cast<float>(vertex.normal.y));
            appendFloat(normals, static_cast<float>(vertex.normal.z));
            appendFloat(uvs, static_cast<float>(vertex.uv[0]));
            appendFloat(uvs, static_cast<float>(vertex.uv[1]));
        }

        const bool shortIndices = meshPart.vertices.size() <= 65535;
        Bytes indices;
        for (std::uint32_t index : meshPart.indices) {
            if (shortIndices) appendU16(indices, static_cast<std::uint16_t>(index));
            else appendU32(indices, index);
        }

        const std::size_t positionView = addBufferView(binary, views, positions, 34962);
        const std::size_t normalView = addBufferView(binary, views, normals, 34962);
        const std::size_t uvView = addBufferView(binary, views, uvs, 34962);
        const std::size_t indexView = addBufferView(binary, views, indices, 34963);
        const Bounds bounds = meshPart.bounds();
        const std::size_t positionAccessor = addAccessor(accessors, positionView, 5126,
                                                          meshPart.vertices.size(), "VEC3", &bounds);
        const std::size_t normalAccessor = addAccessor(accessors, normalView, 5126,
                                                        meshPart.vertices.size(), "VEC3");
        const std::size_t uvAccessor = addAccessor(accessors, uvView, 5126,
                                                    meshPart.vertices.size(), "VEC2");
        const std::size_t indexAccessor = addAccessor(accessors, indexView, shortIndices ? 5123 : 5125,
                                                       meshPart.indices.size(), "SCALAR");

        std::ostringstream primitive;
        primitive << "{\"attributes\":{\"POSITION\":" << positionAccessor
                  << ",\"NORMAL\":" << normalAccessor << ",\"TEXCOORD_0\":" << uvAccessor
                  << "},\"indices\":" << indexAccessor
                  << ",\"material\":" << materialIndex(meshPart.material) << '}';
        primitives.push_back(primitive.str());
    }
    if (primitives.empty()) throw std::runtime_error("asset has no geometry: " + asset.name);

    std::vector<std::string> imageJson;
    for (std::size_t index = 0; index < images.size(); ++index) {
        const std::size_t view = addBufferView(binary, views, images[index], 0);
        std::ostringstream image;
        image << "{\"name\":\"" << kTextures[index].name
              << "\",\"mimeType\":\"image/png\",\"bufferView\":" << view << '}';
        imageJson.push_back(image.str());
    }
    align4(binary);
    const std::uint32_t bufferLength = static_cast<std::uint32_t>(binary.size());

    std::vector<std::string> materials;
    std::vector<std::string> textures;
    for (std::size_t index = 0; index < kTextures.size(); ++index) {
        std::ostringstream material;
        material << "{\"name\":\"" << kTextures[index].name
                 << "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1],\"baseColorTexture\":{\"index\":" << index
                 << "},\"metallicFactor\":0,\"roughnessFactor\":0.9}"
                 << ",\"doubleSided\":true,\"alphaMode\":\"OPAQUE\""
                 << ",\"extras\":{\"triplanar\":true,\"uvScale\":0.25}}";
        materials.push_back(material.str());
        std::ostringstream texture;
        texture << "{\"sampler\":0,\"source\":" << index << '}';
        textures.push_back(texture.str());
    }

    std::ostringstream json;
    json << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"dungeon_asset_generation\"}"
         << ",\"scene\":0,\"scenes\":[{\"nodes\":[0]}]"
         << ",\"nodes\":[{\"name\":\"" << jsonEscape(asset.name) << "\",\"mesh\":0}]"
         << ",\"meshes\":[{\"name\":\"" << jsonEscape(asset.name)
         << "\",\"primitives\":[" << join(primitives, ",") << "]}]"
         << ",\"materials\":[" << join(materials, ",") << ']'
         << ",\"textures\":[" << join(textures, ",") << ']'
         << ",\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":10497,\"wrapT\":10497}]"
         << ",\"images\":[" << join(imageJson, ",") << ']'
         << ",\"bufferViews\":[" << join(views, ",") << ']'
         << ",\"accessors\":[" << join(accessors, ",") << ']'
         << ",\"buffers\":[{\"byteLength\":" << bufferLength << "}]"
         << ",\"extras\":{\"seed\":" << options.seed
         << ",\"units\":\"meters\",\"triplanar\":\"dominant-axis baked UV\"}}";

    const std::string jsonText = json.str();
    Bytes jsonBytes(jsonText.begin(), jsonText.end());
    while (jsonBytes.size() % 4 != 0) jsonBytes.push_back(' ');
    const std::uint32_t totalLength = static_cast<std::uint32_t>(12 + 8 + jsonBytes.size() + 8 + binary.size());
    Bytes glb;
    appendU32(glb, 0x46546c67U);
    appendU32(glb, 2);
    appendU32(glb, totalLength);
    appendU32(glb, static_cast<std::uint32_t>(jsonBytes.size()));
    appendU32(glb, 0x4e4f534aU);
    appendBytes(glb, jsonBytes);
    appendU32(glb, static_cast<std::uint32_t>(binary.size()));
    appendU32(glb, 0x004e4942U);
    appendBytes(glb, binary);
    writeBinary(path, glb);
}

std::string vec3Json(const Vec3& value) {
    return "[" + number(value.x) + ',' + number(value.y) + ',' + number(value.z) + ']';
}

std::string writeManifest(const std::filesystem::path& outputDirectory,
                          const std::vector<Asset>& assets,
                          const GeneratorOptions& options) {
    std::vector<std::string> assetJson;
    for (const Asset& asset : assets) {
        std::vector<std::string> ports;
        for (const Port& port : asset.ports) {
            std::ostringstream json;
            json << "{\"id\":\"" << jsonEscape(port.id) << '\"'
                 << ",\"position\":[" << number(port.position[0]) << ',' << number(port.position[1]) << ',' << number(port.position[2]) << ']'
                 << ",\"grid_delta\":[" << port.gridDelta[0] << ',' << port.gridDelta[1] << ']'
                 << ",\"outer_normal\":[" << number(port.outerNormal[0]) << ',' << number(port.outerNormal[1]) << ',' << number(port.outerNormal[2]) << ']'
                 << ",\"width\":" << number(port.width)
                 << ",\"height\":" << number(port.height)
                 << ",\"level_offset\":" << port.levelOffset
                 << ",\"edge_cell\":" << port.edgeCell << '}';
            ports.push_back(json.str());
        }
        const Bounds bounds = asset.bounds();
        const double width = asset.footprintCells[0] * asset.cellSize;
        const double depth = asset.footprintCells[1] * asset.cellSize;
        std::ostringstream json;
        json << "{\"name\":\"" << jsonEscape(asset.name) << '\"'
             << ",\"kind\":\"" << jsonEscape(asset.kind) << '\"'
             << ",\"glb\":\"" << jsonEscape(asset.name) << ".glb\""
             << ",\"footprint_cells\":[" << asset.footprintCells[0] << ',' << asset.footprintCells[1] << ']'
             << ",\"footprint_m\":[" << number(width) << ',' << number(depth) << ']'
             << ",\"min_cell_offset\":[" << number(-(asset.footprintCells[0] - 1) * 0.5)
             << ',' << number(-(asset.footprintCells[1] - 1) * 0.5) << ']'
             << ",\"wall_height\":" << number(asset.wallHeight)
             << ",\"level_step\":" << number(asset.levelStep)
             << ",\"bounds\":{\"min\":" << vec3Json(bounds.min) << ",\"max\":" << vec3Json(bounds.max) << '}'
             << ",\"triangles\":" << asset.triangleCount()
             << ",\"ports\":[" << join(ports, ",") << "]}";
        assetJson.push_back(json.str());
    }

    std::vector<std::string> textures;
    for (const TextureDefinition& texture : kTextures) {
        textures.push_back("{\"name\":\"" + std::string(texture.name)
                           + "\",\"file\":\"textures/" + texture.name + ".png\",\"mimeType\":\"image/png\"}");
    }

    std::ostringstream json;
    json << "{\"schema_version\":1,\"generator\":\"dungeon_asset_generation\",\"seed\":" << options.seed
         << ",\"units\":\"meters\""
         << ",\"coordinate_system\":{\"up\":\"+Y\",\"grid_x\":\"+X\",\"grid_y\":\"+Z\""
         << ",\"cell_centers\":\"[grid_x * cell_size, level * level_step, grid_y * cell_size]\""
         << ",\"origin\":\"footprint center at low floor level\""
         << ",\"cell_size\":" << number(options.cellSize)
         << ",\"level_step\":" << number(options.levelStep)
         << ",\"wall_thickness\":0.5,\"floor_thickness\":1.0,\"ceiling_thickness\":1.0"
         << ",\"opening_width\":3.2,\"opening_height\":3.2"
         << ",\"rotations_y_degrees\":[0,90,180,270]}"
         << ",\"triplanar\":{\"mode\":\"baked_dominant_axis_uv\",\"uv_scale\":0.25,\"textures\":\"embedded PNG in GLB\"}"
         << ",\"textures\":[" << join(textures, ",") << ']'
         << ",\"assets\":[" << join(assetJson, ",") << "]}";
    const std::filesystem::path manifestPath = outputDirectory / "manifest.json";
    writeText(manifestPath, json.str());
    return manifestPath.string();
}

}

void exportAssets(const std::vector<Asset>& assets,
                  const GeneratorOptions& options,
                  const std::string& outputDirectory) {
    if (options.textureSize <= 0) throw std::invalid_argument("textureSize must be positive");
    const std::filesystem::path root(outputDirectory);
    std::filesystem::create_directories(root / "textures");
    const TextureImages images = makeTextures(options);
    for (std::size_t index = 0; index < kTextures.size(); ++index) {
        writeBinary(root / "textures" / (std::string(kTextures[index].name) + ".png"), images[index]);
    }
    for (const Asset& asset : assets) {
        writeGlb(root / (asset.name + ".glb"), asset, options, images);
    }
    writeManifest(root, assets, options);
}

}
