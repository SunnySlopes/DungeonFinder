#pragma once

#include <cstdint>
#include <vector>

namespace loots {

struct SpawnerHit {
    int x = 0;
    int y = 0;
    int z = 0;
};

/**
 * Exact postProcess replay for one mineshaft origin (block coords of feature chunk).
 * Appends cave-spider spawner block positions to `out`. Returns false if no mineshaft.
 * Requires mc >= MC_1_18_2 (exact path).
 */
bool collectCaveSpiderSpawners(int mc, uint64_t seed, int originX, int originZ,
                               std::vector<SpawnerHit> &out);

}  // namespace loots
