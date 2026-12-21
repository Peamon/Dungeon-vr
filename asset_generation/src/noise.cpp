#include "dungeon_assets/noise.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace dungeon_assets {
namespace {

std::uint64_t mix(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

double unit(std::uint64_t value) {
    return static_cast<double>(mix(value) >> 11) * (1.0 / 9007199254740992.0);
}

double smooth(double value) {
    return value * value * value * (value * (value * 6.0 - 15.0) + 10.0);
}

std::int64_t floorToInt(double value) {
    return static_cast<std::int64_t>(std::floor(value));
}

std::int64_t positiveModulo(std::int64_t value, std::int64_t modulus) {
    const std::int64_t result = value % modulus;
    return result < 0 ? result + modulus : result;
}

double hash3(std::uint64_t seed, std::int64_t x, std::int64_t y, std::int64_t z) {
    std::uint64_t value = seed;
    value ^= mix(static_cast<std::uint64_t>(x) + 0x632be59bd9b4e019ULL);
    value ^= mix(static_cast<std::uint64_t>(y) + 0x9e3779b97f4a7c15ULL);
    value ^= mix(static_cast<std::uint64_t>(z) + 0x85ebca6b39c94e5dULL);
    return unit(value);
}

double hash2(std::uint64_t seed, std::int64_t x, std::int64_t y) {
    return hash3(seed, x, y, 0x51f15eED);
}

double periodicValue2(std::uint64_t seed, double u, double v, std::int64_t period) {
    const double x = u * static_cast<double>(period);
    const double y = v * static_cast<double>(period);
    const std::int64_t x0 = floorToInt(x);
    const std::int64_t y0 = floorToInt(y);
    const double tx = smooth(x - std::floor(x));
    const double ty = smooth(y - std::floor(y));
    const std::int64_t x1 = positiveModulo(x0 + 1, period);
    const std::int64_t y1 = positiveModulo(y0 + 1, period);
    const std::int64_t wx0 = positiveModulo(x0, period);
    const std::int64_t wy0 = positiveModulo(y0, period);
    const double a = hash2(seed, wx0, wy0);
    const double b = hash2(seed, x1, wy0);
    const double c = hash2(seed, wx0, y1);
    const double d = hash2(seed, x1, y1);
    const double ab = a + (b - a) * tx;
    const double cd = c + (d - c) * tx;
    return ab + (cd - ab) * ty;
}

double wrapUnit(double value) {
    double result = std::fmod(value, 1.0);
    if (result < 0.0) result += 1.0;
    return result;
}

}

Rng::Rng(std::uint64_t seed) : state_(seed) {}

std::uint64_t Rng::next() {
    state_ = mix(state_);
    return state_;
}

double Rng::nextDouble() {
    return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0);
}

CoherentNoise::CoherentNoise(std::uint64_t seed) : seed_(seed) {}

double CoherentNoise::value3(double x, double y, double z) const {
    const std::int64_t x0 = floorToInt(x);
    const std::int64_t y0 = floorToInt(y);
    const std::int64_t z0 = floorToInt(z);
    const double tx = smooth(x - std::floor(x));
    const double ty = smooth(y - std::floor(y));
    const double tz = smooth(z - std::floor(z));

    const double c000 = hash3(seed_, x0, y0, z0);
    const double c100 = hash3(seed_, x0 + 1, y0, z0);
    const double c010 = hash3(seed_, x0, y0 + 1, z0);
    const double c110 = hash3(seed_, x0 + 1, y0 + 1, z0);
    const double c001 = hash3(seed_, x0, y0, z0 + 1);
    const double c101 = hash3(seed_, x0 + 1, y0, z0 + 1);
    const double c011 = hash3(seed_, x0, y0 + 1, z0 + 1);
    const double c111 = hash3(seed_, x0 + 1, y0 + 1, z0 + 1);

    const double x00 = c000 + (c100 - c000) * tx;
    const double x10 = c010 + (c110 - c010) * tx;
    const double x01 = c001 + (c101 - c001) * tx;
    const double x11 = c011 + (c111 - c011) * tx;
    const double y0Value = x00 + (x10 - x00) * ty;
    const double y1Value = x01 + (x11 - x01) * ty;
    return y0Value + (y1Value - y0Value) * tz;
}

double CoherentNoise::fbm3(double x, double y, double z, int octaves) const {
    double sum = 0.0;
    double amplitude = 1.0;
    double normalization = 0.0;
    double frequency = 1.0;
    const int count = std::max(1, octaves);
    for (int octave = 0; octave < count; ++octave) {
        sum += amplitude * value3(x * frequency + octave * 17.0,
                                  y * frequency - octave * 31.0,
                                  z * frequency + octave * 47.0);
        normalization += amplitude;
        amplitude *= 0.5;
        frequency *= 2.0;
    }
    return sum / normalization;
}

double CoherentNoise::tileableFbm2(double u, double v, int basePeriod, int octaves) const {
    const int period = std::max(1, basePeriod);
    const int count = std::max(1, octaves);
    const double wrappedU = wrapUnit(u);
    const double wrappedV = wrapUnit(v);
    double sum = 0.0;
    double amplitude = 1.0;
    double normalization = 0.0;
    for (int octave = 0; octave < count; ++octave) {
        const std::int64_t octavePeriod = static_cast<std::int64_t>(period) << octave;
        sum += amplitude * periodicValue2(seed_ + octave * 0x9e3779b97f4a7c15ULL,
                                          wrappedU, wrappedV, octavePeriod);
        normalization += amplitude;
        amplitude *= 0.5;
    }
    return sum / normalization;
}

}
