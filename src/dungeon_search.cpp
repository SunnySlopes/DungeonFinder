#include <minecraft_finders/dungeon.hpp>
#include "terrain.hpp"
#include "geode.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_set>
#include <vector>

namespace dungeon {
namespace {

struct Xoroshiro {
    uint64_t lo = 0, hi = 0;

    static uint64_t mix(uint64_t v) {
        v = (v ^ (v >> 30)) * 0xBF58476D1CE4E5B9ULL;
        v = (v ^ (v >> 27)) * 0x94D049BB133111EBULL;
        return v ^ (v >> 31);
    }

    void seed(uint64_t s) {
        lo = mix(s ^ 0x6A09E667F3BCC909ULL);
        hi = mix((s ^ 0x6A09E667F3BCC909ULL) + 0x9E3779B97F4A7C15ULL);
    }

    uint64_t next() {
        uint64_t a = lo, b = hi, v = a ^ b;
        lo = std::rotl(a, 49) ^ v ^ (v << 21);
        hi = std::rotl(v, 28);
        return std::rotl(a + b, 17) + a;
    }

    uint32_t bits(int n) { return uint32_t(next() >> (64 - n)); }

    int next_int(int bound) {
        if (bound <= 0)
            return 0;
        if ((bound & -bound) == bound)
            return int((uint64_t(bound) * uint64_t(bits(31))) >> 31);
        uint32_t sample, value;
        do {
            sample = bits(31);
            value = sample % uint32_t(bound);
        } while (sample - value + uint32_t(bound - 1) >= 0x80000000U);
        return int(value);
    }
};

int uniform_height(Xoroshiro &r, int min, int maxInclusive) {
    if (min > maxInclusive)
        return min;
    return r.next_int(maxInclusive - min + 1) + min;
}

uint64_t decoration_seed(uint64_t seed, int chunkX, int chunkZ) {
    Xoroshiro r;
    r.seed(seed);
    int64_t xScale = int64_t(r.next()) | 1;
    int64_t zScale = int64_t(r.next()) | 1;
    return uint64_t(int64_t(chunkX) * xScale + int64_t(chunkZ) * zScale) ^ seed;
}

void seed_feature(Xoroshiro &r, uint64_t decorationSeed, int index, int step) {
    r.seed(decorationSeed + uint64_t(index) + uint64_t(10000) * uint64_t(step));
}

struct Candidate {
    int ox, oy, oz, xr, zr;
    Layer layer;
    Xoroshiro rng_after_size;  // RNG state after xr/zr sampled (feature place entry)
};

bool room_feasible(geode::Terrain &terrain, const Candidate &c) {
    for (int dx = -c.xr - 1; dx <= c.xr + 1; ++dx)
        for (int dz = -c.zr - 1; dz <= c.zr + 1; ++dz)
            if (!terrain.solid(c.ox + dx, c.oy - 1, c.oz + dz) ||
                !terrain.solid(c.ox + dx, c.oy + 4, c.oz + dz))
                return false;
    int holes = 0;
    for (int dx = -c.xr - 1; dx <= c.xr + 1; ++dx)
        for (int dz = -c.zr - 1; dz <= c.zr + 1; ++dz) {
            bool perimeter =
                dx == -c.xr - 1 || dx == c.xr + 1 || dz == -c.zr - 1 || dz == c.zr + 1;
            if (!perimeter)
                continue;
            if (terrain.isEmptyBlock(c.ox + dx, c.oy, c.oz + dz) &&
                terrain.isEmptyBlock(c.ox + dx, c.oy + 1, c.oz + dz))
                ++holes;
        }
    return holes >= 1 && holes <= 5;
}

// After walls are placed: interior air, shell cobble/mossy.
// Chest / neighbor checks use this virtual room + surrounding terrain.
bool cell_is_room_air(const Candidate &c, int x, int y, int z) {
    int dx = x - c.ox, dy = y - c.oy, dz = z - c.oz;
    if (dy < 0 || dy > 3)
        return false;
    if (dx < -c.xr || dx > c.xr || dz < -c.zr || dz > c.zr)
        return false;
    return true;
}

bool cell_is_room_solid_shell(const Candidate &c, int x, int y, int z) {
    int dx = x - c.ox, dy = y - c.oy, dz = z - c.oz;
    if (dy < -1 || dy > 4)
        return false;
    bool perimeter =
        dx == -c.xr - 1 || dx == c.xr + 1 || dz == -c.zr - 1 || dz == c.zr + 1 || dy == -1 ||
        dy == 4;
    if (!perimeter)
        return false;
    if (dx < -c.xr - 1 || dx > c.xr + 1 || dz < -c.zr - 1 || dz > c.zr + 1)
        return false;
    return true;
}

bool solid_after_place(geode::Terrain &terrain, const Candidate &c, int x, int y, int z) {
    if (cell_is_room_air(c, x, y, z))
        return false;
    if (cell_is_room_solid_shell(c, x, y, z)) {
        // Shell only stays if original was solid (and for floor/ceil always required).
        // Side walls at air holes were openings — not solid shell fill when empty.
        int dx = x - c.ox, dy = y - c.oy, dz = z - c.oz;
        bool side = dx == -c.xr - 1 || dx == c.xr + 1 || dz == -c.zr - 1 || dz == c.zr + 1;
        if (side && (dy == 0 || dy == 1) && terrain.isEmptyBlock(x, y, z) &&
            ((dy == 0 && terrain.isEmptyBlock(x, y + 1, z)) ||
             (dy == 1 && terrain.isEmptyBlock(x, y - 1, z)))) {
            // Opening stays empty (hole).
            return false;
        }
        return terrain.solid(x, y, z) || dy == -1 || dy == 4;
    }
    return terrain.solid(x, y, z);
}

bool empty_after_place(geode::Terrain &terrain, const Candidate &c, int x, int y, int z) {
    if (cell_is_room_air(c, x, y, z))
        return true;
    return !solid_after_place(terrain, c, x, y, z);
}

/**
 * Replay MonsterRoomFeature.place RNG after feasibility:
 * mossy floor nextInt(4), chest position attempts, then mob nextInt(4).
 * Spawner is always at (ox,oy,oz) when place succeeds.
 */
std::optional<Mob> place_and_mob(geode::Terrain &terrain, Candidate c) {
    Xoroshiro r = c.rng_after_size;
    const int hr = 3;
    // Wall / mossy loop — matches classic JE iteration order.
    for (int xx = c.ox - c.xr - 1; xx <= c.ox + c.xr + 1; ++xx) {
        for (int yy = c.oy + hr; yy >= c.oy - 1; --yy) {
            for (int zz = c.oz - c.zr - 1; zz <= c.oz + c.zr + 1; ++zz) {
                bool shell = xx == c.ox - c.xr - 1 || yy == c.oy - 1 || zz == c.oz - c.zr - 1 ||
                             xx == c.ox + c.xr + 1 || yy == c.oy + hr + 1 || zz == c.oz + c.zr + 1;
                if (!shell)
                    continue;
                // If below is not solid, set air (no mossy RNG).
                if (!terrain.solid(xx, yy - 1, zz))
                    continue;
                if (!terrain.solid(xx, yy, zz))
                    continue;
                if (yy == c.oy - 1)
                    r.next_int(4);  // mossy vs cobble
            }
        }
    }

    // Two chest rounds, up to 3 attempts each; break on success (modern JE: no loot RNG here).
    for (int cc = 0; cc < 2; ++cc) {
        for (int i = 0; i < 3; ++i) {
            int xc = c.ox + r.next_int(c.xr * 2 + 1) - c.xr;
            int zc = c.oz + r.next_int(c.zr * 2 + 1) - c.zr;
            int yc = c.oy;
            if (!empty_after_place(terrain, c, xc, yc, zc))
                continue;
            int count = 0;
            if (solid_after_place(terrain, c, xc - 1, yc, zc))
                ++count;
            if (solid_after_place(terrain, c, xc + 1, yc, zc))
                ++count;
            if (solid_after_place(terrain, c, xc, yc, zc - 1))
                ++count;
            if (solid_after_place(terrain, c, xc, yc, zc + 1))
                ++count;
            if (count != 1)
                continue;
            break;
        }
    }

    int id = r.next_int(4);
    // MOBS: skeleton, zombie, zombie, spider
    if (id == 0)
        return Mob::Skeleton;
    if (id == 3)
        return Mob::Spider;
    return Mob::Zombie;
}

void collect_chunk_candidates(uint64_t seed, int cx, int cz, bool want_normal, bool want_deep,
                              std::vector<Candidate> &out) {
    uint64_t decoration = decoration_seed(seed, cx, cz);
    struct Variant {
        int index, step, count, minY, maxY;
        Layer layer;
    };
    const Variant variants[] = {
        {2, 3, 10, 0, 319, Layer::Normal},
        {3, 3, 4, -58, -1, Layer::Deep},
    };
    for (const auto &v : variants) {
        if (v.layer == Layer::Normal && !want_normal)
            continue;
        if (v.layer == Layer::Deep && !want_deep)
            continue;
        Xoroshiro r;
        seed_feature(r, decoration, v.index, v.step);
        for (int i = 0; i < v.count; ++i) {
            int x = r.next_int(16);
            int z = r.next_int(16);
            int y = uniform_height(r, v.minY, v.maxY);
            int xr = r.next_int(2) + 2;
            int zr = r.next_int(2) + 2;
            Candidate c;
            c.ox = cx * 16 + x;
            c.oy = y;
            c.oz = cz * 16 + z;
            c.xr = xr;
            c.zr = zr;
            c.layer = v.layer;
            c.rng_after_size = r;
            out.push_back(c);
            // Skip feature-internal RNG for failed path so subsequent attempts stay aligned
            // when we don't place: chests (approx) + mob. For candidates we evaluate later
            // we use rng_after_size snapshot; still must advance r for next attempt like
            // vanilla when previous place returned false early (before chest) OR succeeded.
            // Vanilla always finishes place() RNG only when feasible; if not feasible, place
            // returns false WITHOUT consuming mossy/chest/mob RNG.
            // Therefore between attempts we must NOT advance past size sampling here.
            // Each attempt only consumes: in_square x,z + height + xr + zr before place().
            // No further advance here.
        }
    }
}

uint64_t hit_key(int x, int y, int z) {
    // Pack into 64 bits (y in -64..320 fits).
    return (uint64_t(uint32_t(x)) << 32) ^ (uint64_t(uint32_t(z)) << 8) ^ uint64_t(uint8_t(y + 64));
}

bool allow_mob(const Options &o, Mob m) {
    switch (m) {
    case Mob::Skeleton:
        return o.allow_skeleton;
    case Mob::Zombie:
        return o.allow_zombie;
    case Mob::Spider:
        return o.allow_spider;
    case Mob::CaveSpider:
        return o.allow_cave_spider;
    }
    return false;
}

bool cancelled(const Options &o) {
    return o.cancel && o.cancel->load(std::memory_order_relaxed);
}

}  // namespace

namespace {

/** Scan one AABB only; does not subdivide. Chunk indices are streamed (no full list). */
std::vector<Hit> search_monster_rooms_region(const Options &options) {
    if (!options.source_dungeon)
        return {};
    const uint64_t seed = parse_seed(options.seed_text);
    const int generation = generation_for_version(options.version);

    int min_cx = geode::floor_div(options.min_x, 16);
    int max_cx = geode::floor_div(options.max_x, 16);
    int min_cz = geode::floor_div(options.min_z, 16);
    int max_cz = geode::floor_div(options.max_z, 16);
    if (min_cx > max_cx)
        std::swap(min_cx, max_cx);
    if (min_cz > max_cz)
        std::swap(min_cz, max_cz);

    const int64_t width = int64_t(max_cx) - min_cx + 1;
    const int64_t height = int64_t(max_cz) - min_cz + 1;
    const int64_t total = width * height;
    if (total <= 0)
        return {};

    unsigned workers = options.threads > 0 ? unsigned(options.threads)
                                           : std::max(1u, std::thread::hardware_concurrency());
    workers = std::max(1u, std::min(workers, unsigned(std::min<int64_t>(total, 0x7fffffff))));

    std::mutex out_mu;
    std::vector<Hit> hits;
    std::unordered_set<uint64_t> seen;
    std::atomic<int64_t> next{0};

    auto worker = [&]() {
        // Fresh Terrain per worker per region keeps feature caches bounded to the tile.
        geode::Terrain terrain(seed, generation);
        std::vector<Candidate> local;
        for (;;) {
            if (cancelled(options))
                break;
            int64_t i = next.fetch_add(1);
            if (i >= total)
                break;
            int cx = int(min_cx + (i % width));
            int cz = int(min_cz + (i / width));
            local.clear();
            collect_chunk_candidates(seed, cx, cz, options.allow_normal, options.allow_deep, local);
            for (auto &cand : local) {
                if (cand.ox < options.min_x || cand.ox > options.max_x || cand.oz < options.min_z ||
                    cand.oz > options.max_z)
                    continue;
                if (!room_feasible(terrain, cand))
                    continue;
                auto mob = place_and_mob(terrain, cand);
                if (!mob)
                    continue;
                if (!allow_mob(options, *mob))
                    continue;
                Hit hit;
                hit.x = cand.ox;
                hit.y = cand.oy;
                hit.z = cand.oz;
                hit.xr = cand.xr;
                hit.zr = cand.zr;
                hit.mob = *mob;
                hit.layer = cand.layer;
                hit.source = Source::MonsterRoom;
                std::lock_guard lock(out_mu);
                if (seen.insert(hit_key(hit.x, hit.y, hit.z)).second)
                    hits.push_back(hit);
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

void merge_hits(std::vector<Hit> &dst, std::vector<Hit> &&src, std::unordered_set<uint64_t> &seen) {
    for (auto &h : src) {
        if (seen.insert(hit_key(h.x, h.y, h.z)).second)
            dst.push_back(std::move(h));
    }
}

}  // namespace

std::vector<Hit> search_monster_rooms(const Options &options) {
    const int tile = options.tile_blocks;
    if (tile <= 0) {
        return search_monster_rooms_region(options);
    }

    int min_x = options.min_x, max_x = options.max_x, min_z = options.min_z, max_z = options.max_z;
    if (min_x > max_x)
        std::swap(min_x, max_x);
    if (min_z > max_z)
        std::swap(min_z, max_z);

    if (int64_t(max_x) - min_x + 1 <= tile && int64_t(max_z) - min_z + 1 <= tile)
        return search_monster_rooms_region(options);

    std::vector<Hit> hits;
    std::unordered_set<uint64_t> seen;
    for (int x0 = min_x; x0 <= max_x; x0 += tile) {
        for (int z0 = min_z; z0 <= max_z; z0 += tile) {
            if (cancelled(options))
                break;
            Options part = options;
            part.min_x = x0;
            part.max_x = std::min(max_x, x0 + tile - 1);
            part.min_z = z0;
            part.max_z = std::min(max_z, z0 + tile - 1);
            part.tile_blocks = 0;
            merge_hits(hits, search_monster_rooms_region(part), seen);
        }
        if (cancelled(options))
            break;
    }
    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
        if (a.x != b.x)
            return a.x < b.x;
        if (a.z != b.z)
            return a.z < b.z;
        return a.y < b.y;
    });
    return hits;
}

std::vector<Hit> search(const Options &options) {
    std::vector<Hit> hits;
    std::unordered_set<uint64_t> seen;
    if (options.source_dungeon)
        merge_hits(hits, search_monster_rooms(options), seen);
    if (options.source_mineshaft)
        merge_hits(hits, search_mineshaft_spawners(options), seen);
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
