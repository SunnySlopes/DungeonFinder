#include <minecraft_finders/dungeon.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

void usage() {
    std::fputs(
        "Usage:\n"
        "  dungeon-finder --seed <n> --version <ver>\n"
        "    [--mode single|multi] [--links N]\n"
        "    [--min-x N --max-x N --min-z N --max-z N | --radius N]\n"
        "    [--threads N] [--tile-size N] [--output DIR] [--format json|csv]\n"
        "    [--mob skeleton,zombie,spider,cave_spider|all]\n"
        "    [--layer normal,deep|all] [--source dungeon,mineshaft|all]\n"
        "\n"
        "single (default): list confirmed spawners (monster rooms + mineshaft cave spiders).\n"
        "multi: AFK spots where at least --links spawners lie in a 16-block sphere.\n"
        "       Sorted by links desc, then distance-to-origin asc.\n"
        "       Ignores --layer (normal+deep both count). --mob/--source still filter.\n"
        "       --links default 2, minimum 2. Mixes dungeon + mineshaft cages when enabled.\n"
        "--tile-size: horizontal tile edge in blocks (default 2048). Large ranges are\n"
        "  scanned tile-by-tile to bound memory; 0 = one-shot (may OOM).\n"
        "Mineshaft cave spiders need version >= 1.18.2 (exact postProcess replay).\n",
        stderr);
}

bool eq(const std::string &a, const char *b) { return a == b; }

}  // namespace

int main(int argc, char **argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    dungeon::Options opt;
    std::string format = "json";
    std::string output = "results";
    std::string mode = "single";
    int links = 2;
    bool have_radius = false;
    int radius = 0;
    bool have_box = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char *name) -> std::string {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", name);
                std::exit(2);
            }
            return argv[++i];
        };
        if (eq(a, "--help") || eq(a, "-h")) {
            usage();
            return 0;
        } else if (eq(a, "--seed")) {
            opt.seed_text = need("--seed");
        } else if (eq(a, "--version")) {
            opt.version = need("--version");
        } else if (eq(a, "--mode")) {
            mode = need("--mode");
            if (mode != "single" && mode != "multi") {
                std::fputs("invalid --mode (use single or multi)\n", stderr);
                return 2;
            }
        } else if (eq(a, "--links")) {
            links = std::stoi(need("--links"));
            if (links < 2) {
                std::fputs("--links must be >= 2\n", stderr);
                return 2;
            }
        } else if (eq(a, "--min-x")) {
            opt.min_x = std::stoi(need("--min-x"));
            have_box = true;
        } else if (eq(a, "--max-x")) {
            opt.max_x = std::stoi(need("--max-x"));
            have_box = true;
        } else if (eq(a, "--min-z")) {
            opt.min_z = std::stoi(need("--min-z"));
            have_box = true;
        } else if (eq(a, "--max-z")) {
            opt.max_z = std::stoi(need("--max-z"));
            have_box = true;
        } else if (eq(a, "--radius")) {
            radius = std::stoi(need("--radius"));
            have_radius = true;
        } else if (eq(a, "--threads")) {
            opt.threads = std::stoi(need("--threads"));
        } else if (eq(a, "--tile-size")) {
            opt.tile_blocks = std::stoi(need("--tile-size"));
        } else if (eq(a, "--output")) {
            output = need("--output");
        } else if (eq(a, "--format")) {
            format = need("--format");
        } else if (eq(a, "--mob")) {
            if (!dungeon::parse_mob_filter(need("--mob"), opt)) {
                std::fputs("invalid --mob (use skeleton,zombie,spider,cave_spider or all)\n", stderr);
                return 2;
            }
        } else if (eq(a, "--layer")) {
            if (!dungeon::parse_layer_filter(need("--layer"), opt)) {
                std::fputs("invalid --layer (use normal,deep or all)\n", stderr);
                return 2;
            }
        } else if (eq(a, "--source")) {
            if (!dungeon::parse_source_filter(need("--source"), opt)) {
                std::fputs("invalid --source (use dungeon,mineshaft or all)\n", stderr);
                return 2;
            }
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", a.c_str());
            usage();
            return 2;
        }
    }

    if (have_radius) {
        opt.min_x = -radius;
        opt.max_x = radius;
        opt.min_z = -radius;
        opt.max_z = radius;
    }

    try {
        auto t0 = std::chrono::steady_clock::now();
        std::filesystem::create_directories(output);

        if (mode == "multi") {
            auto clusters = dungeon::search_multi(opt, links);
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - t0)
                          .count();
            std::string path = output + "/clusters." + (format == "csv" ? "csv" : "json");
            std::ofstream out(path, std::ios::binary);
            if (!out) {
                std::fprintf(stderr, "cannot write %s\n", path.c_str());
                return 1;
            }
            if (format == "csv") {
                out << "afk_x,afk_y,afk_z,links,origin_distance,spawners\n";
                for (const auto &c : clusters) {
                    out << c.x << ',' << c.y << ',' << c.z << ',' << c.links << ',' << c.origin_distance
                        << ",\"";
                    for (size_t i = 0; i < c.spawners.size(); ++i) {
                        const auto &h = c.spawners[i];
                        if (i)
                            out << ';';
                        out << h.x << ':' << h.y << ':' << h.z << ':' << dungeon::mob_name(h.mob)
                            << ':' << dungeon::source_name(h.source);
                    }
                    out << "\"\n";
                }
            } else {
                out << "{\n  \"seed\": \"" << opt.seed_text << "\",\n  \"version\": \"" << opt.version
                    << "\",\n  \"mode\": \"multi\",\n  \"minLinks\": " << links
                    << ",\n  \"afkRadius\": " << dungeon::kAfkSphereRadius
                    << ",\n  \"count\": " << clusters.size() << ",\n  \"clusters\": [\n";
                for (size_t i = 0; i < clusters.size(); ++i) {
                    const auto &c = clusters[i];
                    out << "    {\"afk\": {\"x\": " << c.x << ", \"y\": " << c.y << ", \"z\": " << c.z
                        << "}, \"links\": " << c.links << ", \"originDistance\": " << c.origin_distance
                        << ", \"spawners\": [";
                    for (size_t j = 0; j < c.spawners.size(); ++j) {
                        const auto &h = c.spawners[j];
                        if (j)
                            out << ", ";
                        out << "{\"x\": " << h.x << ", \"y\": " << h.y << ", \"z\": " << h.z
                            << ", \"mob\": \"" << dungeon::mob_name(h.mob) << "\", \"source\": \""
                            << dungeon::source_name(h.source) << "\"}";
                    }
                    out << "]}";
                    if (i + 1 < clusters.size())
                        out << ',';
                    out << '\n';
                }
                out << "  ]\n}\n";
            }
            std::printf("found %zu clusters (min links %d) in %lld ms -> %s\n", clusters.size(), links,
                        (long long)ms, path.c_str());
            for (size_t i = 0; i < clusters.size() && i < 20; ++i) {
                const auto &c = clusters[i];
                std::printf("  links=%d  afk=%d %d %d  origin=%.1f  spawners=", c.links, c.x, c.y, c.z,
                            c.origin_distance);
                for (size_t j = 0; j < c.spawners.size(); ++j) {
                    const auto &h = c.spawners[j];
                    if (j)
                        std::printf(";");
                    std::printf("%d,%d,%d:%s/%s", h.x, h.y, h.z, dungeon::mob_name(h.mob),
                                dungeon::source_name(h.source));
                }
                std::printf("\n");
            }
            if (clusters.size() > 20)
                std::printf("  ... (%zu more)\n", clusters.size() - 20);
            return 0;
        }

        auto hits = dungeon::search(opt);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t0)
                      .count();

        std::string path = output + "/dungeons." + (format == "csv" ? "csv" : "json");
        std::ofstream out(path, std::ios::binary);
        if (!out) {
            std::fprintf(stderr, "cannot write %s\n", path.c_str());
            return 1;
        }

        if (format == "csv") {
            out << "x,y,z,mob,layer,source,xr,zr\n";
            for (const auto &h : hits)
                out << h.x << ',' << h.y << ',' << h.z << ',' << dungeon::mob_name(h.mob) << ','
                    << dungeon::layer_name(h.layer) << ',' << dungeon::source_name(h.source) << ','
                    << h.xr << ',' << h.zr << '\n';
        } else {
            out << "{\n  \"seed\": \"" << opt.seed_text << "\",\n  \"version\": \"" << opt.version
                << "\",\n  \"count\": " << hits.size() << ",\n  \"spawners\": [\n";
            for (size_t i = 0; i < hits.size(); ++i) {
                const auto &h = hits[i];
                out << "    {\"x\": " << h.x << ", \"y\": " << h.y << ", \"z\": " << h.z
                    << ", \"mob\": \"" << dungeon::mob_name(h.mob) << "\", \"layer\": \""
                    << dungeon::layer_name(h.layer) << "\", \"source\": \""
                    << dungeon::source_name(h.source) << "\", \"xr\": " << h.xr << ", \"zr\": " << h.zr
                    << "}";
                if (i + 1 < hits.size())
                    out << ',';
                out << '\n';
            }
            out << "  ]\n}\n";
        }

        std::printf("found %zu spawners in %lld ms -> %s\n", hits.size(), (long long)ms,
                    path.c_str());
        for (size_t i = 0; i < hits.size() && i < 20; ++i) {
            const auto &h = hits[i];
            std::printf("  %d %d %d  %s  %s  %s\n", h.x, h.y, h.z, dungeon::mob_name(h.mob),
                        dungeon::layer_name(h.layer), dungeon::source_name(h.source));
        }
        if (hits.size() > 20)
            std::printf("  ... (%zu more)\n", hits.size() - 20);
        return 0;
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "error: %s\n", ex.what());
        return 1;
    }
}
