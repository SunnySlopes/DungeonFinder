#pragma once

#include <cstdint>

namespace loots {

/** WORLD_SURFACE_WG height (first free Y = occupied+1). */
int worldSurfaceHeight(int mc, uint64_t seed, int x, int z);

bool worldSolid(int mc, uint64_t seed, int x, int y, int z);

/** 0=air/none, 1=water, 2=lava. Fluids may be collapsed to water if lava is unavailable. */
int worldFluidType(int mc, uint64_t seed, int x, int y, int z);

bool worldMineshaftBlockingBiome(int mc, uint64_t seed, int x, int y, int z);

}  // namespace loots
