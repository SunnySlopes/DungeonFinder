#include "worldgen.h"
#include "pieces_c.h"

#include "terrain.hpp"

#include <memory>

namespace loots {
namespace {

thread_local std::unique_ptr<geode::Terrain> tls_terrain;
thread_local uint64_t tls_seed = 0;
thread_local int tls_generation = -1000;

int terrainGenerationForMc(int mc) {
    if (mc >= 35) return 5;   // 26.3
    if (mc >= 31) return 4;   // 1.21.9+ / 26.1 / 26.2
    if (mc >= 27) return 2;   // 1.21.2 .. 1.21.8
    if (mc >= 26) return 1;   // 1.21.0 / 1.21.1
    if (mc >= 25) return 0;   // 1.20.x / 1.19.4
    if (mc == 23) return -3;  // 1.19.2
    if (mc == 24) return 0;
    if (mc == 22) return -1;  // 1.18.2
    return 5;
}

geode::Terrain &terrainFor(int mc, uint64_t seed) {
    const int generation = terrainGenerationForMc(mc);
    if (!tls_terrain || tls_seed != seed || tls_generation != generation) {
        tls_terrain = std::make_unique<geode::Terrain>(seed, generation);
        tls_seed = seed;
        tls_generation = generation;
    }
    return *tls_terrain;
}

}  // namespace

int worldSurfaceHeight(int mc, uint64_t seed, int x, int z) {
    return terrainFor(mc, seed).height_world_surface(x, z);
}

bool worldSolid(int mc, uint64_t seed, int x, int y, int z) {
    return terrainFor(mc, seed).solid(x, y, z);
}

int worldFluidType(int mc, uint64_t seed, int x, int y, int z) {
    auto &t = terrainFor(mc, seed);
    if (t.solid(x, y, z))
        return 0;
    // dungeon-finder Terrain lacks fluid_type(); any non-empty fluid is liquid for
    // isInInvalidLocation / BlockView (water vs lava both isLiquid()).
    if (t.fluid_empty(x, y, z))
        return 0;
    return 1;
}

bool worldMineshaftBlockingBiome(int mc, uint64_t seed, int x, int y, int z) {
    return loots_biome_is_deep_dark(mc, seed, x, y, z) != 0;
}

}  // namespace loots
