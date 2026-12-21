#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dungeon_assets {

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

Vec3 operator+(const Vec3& a, const Vec3& b);
Vec3 operator-(const Vec3& a, const Vec3& b);
Vec3 operator*(const Vec3& value, double scale);
Vec3 operator/(const Vec3& value, double scale);
double dot(const Vec3& a, const Vec3& b);
Vec3 cross(const Vec3& a, const Vec3& b);
double length(const Vec3& value);
Vec3 normalized(const Vec3& value);

struct Bounds {
    Vec3 min;
    Vec3 max;
};

struct Vertex {
    Vec3 position;
    Vec3 normal;
    std::array<double, 2> uv{};
};

class TriplanarMapper {
public:
    explicit TriplanarMapper(double scale);

    std::array<double, 2> project(const Vec3& position, const Vec3& normal) const;

private:
    double scale_;
};

class MeshPart {
public:
    MeshPart(std::string name, std::string material, double uvScale = 0.25);

    void addTriangle(const Vec3& a, const Vec3& b, const Vec3& c);
    void addQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d);
    void addBox(const Vec3& min, const Vec3& max);
    Bounds bounds() const;
    std::size_t triangleCount() const;

    std::string name;
    std::string material;
    double uvScale;
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

struct Port {
    std::string id;
    std::array<double, 3> position{};
    std::array<int, 2> gridDelta{};
    std::array<double, 3> outerNormal{};
    double width = 0.0;
    double height = 0.0;
    int levelOffset = 0;
    int edgeCell = 0;
};

struct Asset {
    std::string name;
    std::string kind;
    std::array<int, 2> footprintCells{};
    double cellSize = 4.0;
    double wallHeight = 4.0;
    double levelStep = 2.0;
    std::vector<Port> ports;
    std::vector<MeshPart> parts;

    Bounds bounds() const;
    std::size_t triangleCount() const;
};

}
