#include <minecraft_finders/dungeon.hpp>

#include "mineshaft/mineshaft_origins.h"
#include "mineshaft/mineshaft_replay.hpp"
#include "mineshaft_gen.h"
#include "geode.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <vector>

namespace dungeon {
namespace {

int mc_for_version_string(const std::string &version) {
    int a = -1, b = -1, c = 0;
    if (sscanf(version.c_str(), "%d.%d.%d", &a, &b, &c) < 2) {
        if (sscanf(version.c_str(), "%d.%d", &a, &b) < 2)
            return -1;
        c = 0;
    }
    // Numeric cubiomes MC_* values (biomes.h enum order).
    if (a == 26) {
        if (b >= 4) return 36;  // MC_26_4
        if (b >= 3) return 35;  // MC_26_3
        if (b == 2) return 34;  // MC_26_2
        return 33;              // MC_26_1
    }
    if (a != 1)
        return -1;
    if (b == 18)
        return (c >= 2) ? 22 : -1;  // MC_1_18_2
    if (b == 19)
        return (c >= 4) ? 24 : 23;  // MC_1_19_4 / MC_1_19_2
    if (b == 20)
        return 25;  // MC_1_20_6
    if (b == 21) {
        if (c <= 1) return 26;   // MC_1_21_1
        if (c <= 3) return 27;   // MC_1_21_3
        if (c == 4) return 28;   // MC_1_21_4
        if (c == 5) return 29;   // MC_1_21_5
        if (c <= 8) return 30;   // MC_1_21_6
        if (c <= 10) return 31;  // MC_1_21_9
        return 32;               // MC_1_21_11
    }
    return -1;
}

uint64_t hit_key_ms(int x, int y, int z) {
    return (uint64_t(uint32_t(x)) << 32) ^ (uint64_t(uint32_t(z)) << 8) ^ uint64_t(uint8_t(y + 64));
}

}  // namespace

std::vector<Hit> search_mineshaft_spawners(const Options &options) {
    if (!options.source_mineshaft || !options.allow_cave_spider)
        return {};

    const int mc = mc_for_version_string(options.version);
    if (mc < 0)
        return {};

    const uint64_t seed = parse_seed(options.seed_text);
    int min_cx = geode::floor_div(options.min_x, 16);
    int max_cx = geode::floor_div(options.max_x, 16);
    int min_cz = geode::floor_div(options.min_z, 16);
    int max_cz = geode::floor_div(options.max_z, 16);
    if (min_cx > max_cx)
        std::swap(min_cx, max_cx);
    if (min_cz > max_cz)
        std::swap(min_cz, max_cz);

    min_cx -= 8;
    max_cx += 8;
    min_cz -= 8;
    max_cz += 8;

    const int64_t area =
        int64_t(max_cx - min_cx + 1) * int64_t(max_cz - min_cz + 1);
    const int max_out = static_cast<int>(std::min<int64_t>(area, 200000));
    std::vector<int> ox(static_cast<size_t>(max_out));
    std::vector<int> oz(static_cast<size_t>(max_out));
    int n = dungeon_get_mineshaft_origins(mc, seed, min_cx, min_cz, max_cx, max_cz, ox.data(),
                                          oz.data(), max_out);
    if (n <= 0)
        return {};

    unsigned workers = options.threads > 0 ? unsigned(options.threads)
                                           : std::max(1u, std::thread::hardware_concurrency());
    workers = std::max(1u, std::min(workers, unsigned(n)));

    std::mutex out_mu;
    std::vector<Hit> hits;
    std::unordered_set<uint64_t> seen;
    std::atomic<int> next{0};

    auto cancelled = [&]() {
        return options.cancel && options.cancel->load(std::memory_order_relaxed);
    };

    auto worker = [&]() {
        for (;;) {
            if (cancelled())
                break;
            int i = next.fetch_add(1);
            if (i >= n)
                break;
            const int x = ox[static_cast<size_t>(i)];
            const int z = oz[static_cast<size_t>(i)];
            if (!ms_is_feature_chunk(seed, x >> 4, z >> 4))
                continue;
            std::vector<loots::SpawnerHit> local;
            if (!loots::collectCaveSpiderSpawners(mc, seed, x, z, local))
                continue;
            std::lock_guard lock(out_mu);
            for (const auto &s : local) {
                if (s.x < options.min_x || s.x > options.max_x || s.z < options.min_z ||
                    s.z > options.max_z)
                    continue;
                if (!seen.insert(hit_key_ms(s.x, s.y, s.z)).second)
                    continue;
                Hit h;
                h.x = s.x;
                h.y = s.y;
                h.z = s.z;
                h.mob = Mob::CaveSpider;
                h.layer = Layer::Normal;
                h.source = Source::Mineshaft;
                hits.push_back(h);
            }
        }
    };

    std::vector<std::thread> pool;
    pool.reserve(workers);
    for (unsigned t = 0; t < workers; ++t)
        pool.emplace_back(worker);
    for (auto &th : pool)
        th.join();

    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
        if (a.x != b.x)
            return a.x < b.x;
        if (a.z != b.z)
            return a.z < b.z;
        return a.y < b.y;
    });
    return hits;
}

}  // namespace dungeon
