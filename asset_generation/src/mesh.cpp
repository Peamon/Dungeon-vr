#include "dungeon_assets/mesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace dungeon_assets {

Vec3 operator+(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 operator-(const Vec3& a, const Vec3& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 operator*(const Vec3& value, double scale) {
    return {value.x * scale, value.y * scale, value.z * scale};
}

Vec3 operator/(const Vec3& value, double scale) {
    return {value.x / scale, value.y / scale, value.z / scale};
}

double dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

double length(const Vec3& value) {
    return std::sqrt(dot(value, value));
}

Vec3 normalized(const Vec3& value) {
    const double size = length(value);
    if (size <= 1e-12) return {0.0, 1.0, 0.0};
    return value / size;
}

TriplanarMapper::TriplanarMapper(double scale) : scale_(scale) {}

std::array<double, 2> TriplanarMapper::project(const Vec3& position, const Vec3& normal) const {
    const Vec3 n = normalized(normal);
    const double ax = std::abs(n.x);
    const double ay = std::abs(n.y);
    const double az = std::abs(n.z);
    if (ay >= ax && ay >= az) {
        return {position.x * scale_, position.z * scale_ * (n.y < 0.0 ? -1.0 : 1.0)};
    }
    if (ax >= az) {
        return {position.z * scale_ * (n.x < 0.0 ? -1.0 : 1.0), position.y * scale_};
    }
    return {position.x * scale_ * (n.z < 0.0 ? -1.0 : 1.0), position.y * scale_};
}

MeshPart::MeshPart(std::string partName, std::string partMaterial, double scale)
    : name(std::move(partName)), material(std::move(partMaterial)), uvScale(scale) {}

void MeshPart::addTriangle(const Vec3& a, const Vec3& b, const Vec3& c) {
    const Vec3 normal = normalized(cross(b - a, c - a));
    const TriplanarMapper mapper(uvScale);
    const std::size_t base = vertices.size();
    for (const Vec3& position : {a, b, c}) {
        vertices.push_back({position, normal, mapper.project(position, normal)});
    }
    indices.push_back(static_cast<std::uint32_t>(base));
    indices.push_back(static_cast<std::uint32_t>(base + 1));
    indices.push_back(static_cast<std::uint32_t>(base + 2));
}

void MeshPart::addQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
    addTriangle(a, b, c);
    addTriangle(a, c, d);
}

void MeshPart::addBox(const Vec3& min, const Vec3& max) {
    const Vec3 p000{min.x, min.y, min.z};
    const Vec3 p100{max.x, min.y, min.z};
    const Vec3 p010{min.x, max.y, min.z};
    const Vec3 p110{max.x, max.y, min.z};
    const Vec3 p001{min.x, min.y, max.z};
    const Vec3 p101{max.x, min.y, max.z};
    const Vec3 p011{min.x, max.y, max.z};
    const Vec3 p111{max.x, max.y, max.z};

    addQuad(p001, p101, p111, p011);
    addQuad(p100, p000, p010, p110);
    addQuad(p000, p001, p011, p010);
    addQuad(p101, p100, p110, p111);
    addQuad(p010, p011, p111, p110);
    addQuad(p000, p100, p101, p001);
}

Bounds MeshPart::bounds() const {
    if (vertices.empty()) return {};
    Bounds result;
    result.min = result.max = vertices.front().position;
    for (const Vertex& vertex : vertices) {
        result.min.x = std::min(result.min.x, vertex.position.x);
        result.min.y = std::min(result.min.y, vertex.position.y);
        result.min.z = std::min(result.min.z, vertex.position.z);
        result.max.x = std::max(result.max.x, vertex.position.x);
        result.max.y = std::max(result.max.y, vertex.position.y);
        result.max.z = std::max(result.max.z, vertex.position.z);
    }
    return result;
}

std::size_t MeshPart::triangleCount() const {
    return indices.size() / 3;
}

Bounds Asset::bounds() const {
    Bounds result;
    bool first = true;
    for (const MeshPart& part : parts) {
        if (part.vertices.empty()) continue;
        const Bounds partBounds = part.bounds();
        if (first) {
            result = partBounds;
            first = false;
            continue;
        }
        result.min.x = std::min(result.min.x, partBounds.min.x);
        result.min.y = std::min(result.min.y, partBounds.min.y);
        result.min.z = std::min(result.min.z, partBounds.min.z);
        result.max.x = std::max(result.max.x, partBounds.max.x);
        result.max.y = std::max(result.max.y, partBounds.max.y);
        result.max.z = std::max(result.max.z, partBounds.max.z);
    }
    return result;
}

std::size_t Asset::triangleCount() const {
    std::size_t result = 0;
    for (const MeshPart& part : parts) result += part.triangleCount();
    return result;
}

}
