#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace dungeon {

enum class Mob : uint8_t { Skeleton = 0, Zombie = 1, Spider = 2, CaveSpider = 3 };
enum class Layer : uint8_t { Normal = 0, Deep = 1 };
enum class Source : uint8_t { MonsterRoom = 0, Mineshaft = 1 };

/** Player AFK sphere radius that must cover every spawner in a multi cluster. */
constexpr int kAfkSphereRadius = 16;

/** Default horizontal tile edge (blocks) for large-area searches. */
constexpr int kDefaultTileBlocks = 2048;

struct Hit {
    int x = 0, y = 0, z = 0;
    int xr = 0, zr = 0;
    Mob mob = Mob::Zombie;
    Layer layer = Layer::Normal;
    Source source = Source::MonsterRoom;
};

/** One multi-dungeon AFK spot: at least `links` spawners lie in the 16-block sphere. */
struct Cluster {
    int x = 0, y = 0, z = 0;  // integer AFK block position
    int links = 0;
    double origin_distance = 0;  // sqrt(x^2+y^2+z^2)
    std::vector<Hit> spawners;
};

struct Options {
    std::string seed_text = "0";
    std::string version = "1.21.1";
    int min_x = -512, max_x = 512, min_z = -512, max_z = 512;
    int threads = 0;
    bool allow_skeleton = true;
    bool allow_zombie = true;
    bool allow_spider = true;
    bool allow_cave_spider = true;
    bool allow_normal = true;
    bool allow_deep = true;
    bool source_dungeon = true;
    bool source_mineshaft = true;
    /**
     * Horizontal tile size in blocks for memory-bounded scanning.
     * <=0 disables tiling (one shot over the whole AABB — may OOM on huge ranges).
     * Default kDefaultTileBlocks (2048).
     */
    int tile_blocks = kDefaultTileBlocks;
    /** Optional cooperative cancel flag (host stop). Checked in worker loops. */
    const std::atomic_bool *cancel = nullptr;
};

/** Supported version strings (same set as geode-native terrain profiles). */
const std::vector<std::string> &versions();

/** Map version text to an internal generation id; throws on unsupported. */
int generation_for_version(const std::string &version);

/** Parse seed text (decimal int64 / uint64). */
uint64_t parse_seed(const std::string &seed_text);

/**
 * Search for confirmed spawners (monster rooms and/or mineshaft cave spiders
 * per Options source/mob filters).
 */
std::vector<Hit> search(const Options &options);

/** Monster-room only (internal helper used by search). */
std::vector<Hit> search_monster_rooms(const Options &options);

/** Mineshaft cave-spider spawners only (internal helper). */
std::vector<Hit> search_mineshaft_spawners(const Options &options);

/**
 * Multi / 联模式: find AFK positions where at least `min_links` matching spawners
 * lie inside a sphere of radius kAfkSphereRadius (16). Layer is ignored (both
 * normal and deep count). Mob filter still applies. Sources mix when enabled.
 */
std::vector<Cluster> search_multi(const Options &options, int min_links);

const char *mob_name(Mob m);
const char *layer_name(Layer l);
const char *source_name(Source s);
bool parse_mob_filter(const std::string &text, Options &o);
bool parse_layer_filter(const std::string &text, Options &o);
bool parse_source_filter(const std::string &text, Options &o);

}  // namespace dungeon
