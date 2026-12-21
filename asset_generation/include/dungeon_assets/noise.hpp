#pragma once

#include <cstdint>

namespace dungeon_assets {

class Rng {
public:
    explicit Rng(std::uint64_t seed);

    std::uint64_t next();
    double nextDouble();

private:
    std::uint64_t state_;
};

class CoherentNoise {
public:
    explicit CoherentNoise(std::uint64_t seed);

    double value3(double x, double y, double z) const;
    double fbm3(double x, double y, double z, int octaves = 4) const;
    double tileableFbm2(double u, double v, int basePeriod = 4, int octaves = 4) const;

private:
    std::uint64_t seed_;
};

}
