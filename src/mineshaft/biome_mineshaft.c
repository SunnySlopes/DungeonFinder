#include "pieces_c.h"

#include "biomes.h"
#include "generator.h"
#include "util.h"

#include <string.h>

#ifdef _WIN32
#include <windows.h>
static CRITICAL_SECTION g_biomeMu;
static INIT_ONCE g_biomeOnce = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK initBiomeMu(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    (void)once;
    (void)param;
    (void)ctx;
    InitializeCriticalSection(&g_biomeMu);
    return TRUE;
}
static void lockBiome(void)
{
    InitOnceExecuteOnce(&g_biomeOnce, initBiomeMu, NULL, NULL);
    EnterCriticalSection(&g_biomeMu);
}
static void unlockBiome(void) { LeaveCriticalSection(&g_biomeMu); }
#else
#include <pthread.h>
static pthread_mutex_t g_biomeMu = PTHREAD_MUTEX_INITIALIZER;
static void lockBiome(void) { pthread_mutex_lock(&g_biomeMu); }
static void unlockBiome(void) { pthread_mutex_unlock(&g_biomeMu); }
#endif

static const char *const kMineshaftNormalBiomes[] = {
    "bamboo_jungle", "beach", "birch_forest", "cherry_grove", "cold_ocean",
    "dappled_forest", "dark_forest", "deep_cold_ocean", "deep_frozen_ocean",
    "deep_lukewarm_ocean", "deep_ocean", "desert", "dripstone_caves",
    "flower_forest", "forest", "frozen_ocean", "frozen_peaks", "frozen_river",
    "grove", "ice_spikes", "jagged_peaks", "jungle", "lukewarm_ocean",
    "lush_caves", "mangrove_swamp", "meadow", "mushroom_fields", "ocean",
    "old_growth_birch_forest", "old_growth_pine_taiga", "old_growth_spruce_taiga",
    "pale_garden", "plains", "river", "savanna", "savanna_plateau",
    "snowy_beach", "snowy_plains", "snowy_slopes", "snowy_taiga",
    "sparse_jungle", "stony_peaks", "stony_shore", "sulfur_caves",
    "sunflower_plains", "swamp", "taiga", "warm_ocean", "windswept_forest",
    "windswept_gravelly_hills", "windswept_hills", "windswept_savanna",
};

static const char *const kMineshaftMesaBiomes[] = {
    "badlands", "eroded_badlands", "wooded_badlands",
};

int loots_mineshaft_biome_allowed(int mc, int kind, int biome)
{
    const char *name = biome >= 0 ? biome2str(mc, biome) : NULL;
    const char *const *list;
    int count, i;
    if (!name) return 0;
    if (kind == 1) {
        list = kMineshaftMesaBiomes;
        count = (int)(sizeof(kMineshaftMesaBiomes) / sizeof(kMineshaftMesaBiomes[0]));
    } else {
        list = kMineshaftNormalBiomes;
        count = (int)(sizeof(kMineshaftNormalBiomes) / sizeof(kMineshaftNormalBiomes[0]));
    }
    for (i = 0; i < count; i++)
        if (strcmp(name, list[i]) == 0) return 1;
    return 0;
}

int loots_biome_exact_y(int mc, unsigned long long seed, int x, int y, int z)
{
    static Generator gen;
    static int genMc = -1;
    static unsigned long long genSeed = 0;
    int biome;
    lockBiome();
    if (genMc != mc || genSeed != seed) {
        setupGenerator(&gen, mc, 0);
        applySeed(&gen, DIM_OVERWORLD, seed);
        genMc = mc;
        genSeed = seed;
    }
    biome = getBiomeAt(&gen, 1, x, y, z);
    unlockBiome();
    return biome;
}

int loots_biome_is_deep_dark(int mc, unsigned long long seed, int x, int y, int z)
{
    return loots_biome_exact_y(mc, seed, x, y, z) == deep_dark;
}

unsigned long long loots_structure_loot_seed_index(int mc, unsigned long long seed, int x, int z,
                                                   int generation_step, int decorator_index)
{
    const unsigned long long populationSeed =
        loots_decoration_seed_value(seed, x & ~15, z & ~15, mc >= 22);
    return populationSeed + (unsigned long long)decorator_index +
           10000ULL * (unsigned long long)generation_step;
}
