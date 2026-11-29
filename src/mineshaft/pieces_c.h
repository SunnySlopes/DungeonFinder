#pragma once

#ifdef __cplusplus
extern "C" {
#endif

int loots_mineshaft_biome_allowed(int mc, int kind, int biome);
int loots_biome_exact_y(int mc, unsigned long long seed, int x, int y, int z);
int loots_biome_is_deep_dark(int mc, unsigned long long seed, int x, int y, int z);
unsigned long long loots_structure_loot_seed_index(int mc, unsigned long long seed, int x, int z,
                                                   int generation_step, int decorator_index);
unsigned long long loots_decoration_seed_value(unsigned long long seed, int x, int z, int xoroshiro);

#ifdef __cplusplus
}
#endif
