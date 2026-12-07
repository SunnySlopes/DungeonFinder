#include <minecraft_finders/dungeon.hpp>
#include <cctype>
#include <sstream>
#include <stdexcept>

namespace dungeon {
namespace {

std::string lower_copy(std::string s) {
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

const std::vector<std::string> &versions() {
    static const std::vector<std::string> values = {
        "1.18",   "1.18.1", "1.18.2", "1.19",   "1.19.1", "1.19.2", "1.19.3", "1.19.4",
        "1.20",   "1.20.1", "1.20.2", "1.20.3", "1.20.4", "1.20.5", "1.20.6", "1.21",
        "1.21.1", "1.21.2", "1.21.3", "1.21.4", "1.21.5", "1.21.6", "1.21.7", "1.21.8",
        "1.21.9", "1.21.10","1.21.11","26.1",   "26.1.1", "26.1.2", "26.2",   "26.3",
        "26.4",
    };
    return values;
}

int generation_for_version(const std::string &text) {
    int a = -1, b = -1, c = 0;
    char dot = 0;
    std::istringstream in(text);
    if (!(in >> a >> dot >> b) || dot != '.')
        throw std::invalid_argument("Invalid Minecraft version");
    if (in.peek() == '.') {
        in.get();
        if (!(in >> c))
            throw std::invalid_argument("Invalid Minecraft patch");
    }
    bool supported =
        a == 1 && b >= 18 && b <= 21 && c >= 0 && !(b == 18 && c > 2) && !(b == 19 && c > 4) &&
        !(b == 20 && c > 6) && !(b == 21 && c > 11);
    // 26.3+ / 26.4 share generation 5 (AIO UI top tier is labeled 26.3+).
    supported = supported || (a == 26 && ((b == 1 && c >= 0 && c <= 2) || (b == 2 && c == 0) ||
                                          (b == 3 && c == 0) || (b == 4 && c == 0)));
    if (!in.eof() || !supported)
        throw std::invalid_argument("Supports 1.18..1.21.11 and released 26.1..26.4 only");
    // Same mapping as geode-native set_version.
    if (a == 26)
        return b >= 3 ? 5 : 4;
    if (b == 18)
        return c < 2 ? -2 : -1;
    if (b == 19 && c < 4)
        return -3;
    if (b < 21)
        return 0;
    if (c <= 1)
        return 1;
    if (c >= 9)
        return 4;
    return 2;
}

uint64_t parse_seed(const std::string &seed_text) {
    if (seed_text.empty())
        throw std::invalid_argument("empty seed");
    try {
        size_t idx = 0;
        long long v = std::stoll(seed_text, &idx, 10);
        if (idx != seed_text.size())
            throw std::invalid_argument("trailing junk");
        return static_cast<uint64_t>(v);
    } catch (...) {
        size_t idx = 0;
        unsigned long long v = std::stoull(seed_text, &idx, 10);
        if (idx != seed_text.size())
            throw std::invalid_argument("invalid seed");
        return static_cast<uint64_t>(v);
    }
}

const char *mob_name(Mob m) {
    switch (m) {
    case Mob::Skeleton:
        return "skeleton";
    case Mob::Zombie:
        return "zombie";
    case Mob::Spider:
        return "spider";
    case Mob::CaveSpider:
        return "cave_spider";
    }
    return "unknown";
}

const char *layer_name(Layer l) {
    return l == Layer::Deep ? "deep" : "normal";
}

const char *source_name(Source s) {
    return s == Source::Mineshaft ? "mineshaft" : "dungeon";
}

bool parse_mob_filter(const std::string &text, Options &o) {
    std::string t = lower_copy(text);
    if (t.empty() || t == "all") {
        o.allow_skeleton = o.allow_zombie = o.allow_spider = o.allow_cave_spider = true;
        return true;
    }
    o.allow_skeleton = o.allow_zombie = o.allow_spider = o.allow_cave_spider = false;
    std::stringstream ss(t);
    std::string part;
    bool any = false;
    while (std::getline(ss, part, ',')) {
        while (!part.empty() && part.front() == ' ')
            part.erase(part.begin());
        while (!part.empty() && part.back() == ' ')
            part.pop_back();
        if (part == "skeleton")
            o.allow_skeleton = true;
        else if (part == "zombie")
            o.allow_zombie = true;
        else if (part == "spider")
            o.allow_spider = true;
        else if (part == "cave_spider")
            o.allow_cave_spider = true;
        else
            return false;
        any = true;
    }
    return any;
}

bool parse_source_filter(const std::string &text, Options &o) {
    std::string t = lower_copy(text);
    if (t.empty() || t == "all") {
        o.source_dungeon = o.source_mineshaft = true;
        return true;
    }
    o.source_dungeon = o.source_mineshaft = false;
    std::stringstream ss(t);
    std::string part;
    bool any = false;
    while (std::getline(ss, part, ',')) {
        while (!part.empty() && part.front() == ' ')
            part.erase(part.begin());
        while (!part.empty() && part.back() == ' ')
            part.pop_back();
        if (part == "dungeon" || part == "monster_room")
            o.source_dungeon = true;
        else if (part == "mineshaft")
            o.source_mineshaft = true;
        else
            return false;
        any = true;
    }
    return any;
}

bool parse_layer_filter(const std::string &text, Options &o) {
    std::string t = lower_copy(text);
    if (t.empty() || t == "all") {
        o.allow_normal = o.allow_deep = true;
        return true;
    }
    o.allow_normal = o.allow_deep = false;
    std::stringstream ss(t);
    std::string part;
    bool any = false;
    while (std::getline(ss, part, ',')) {
        while (!part.empty() && part.front() == ' ')
            part.erase(part.begin());
        while (!part.empty() && part.back() == ' ')
            part.pop_back();
        if (part == "normal")
            o.allow_normal = true;
        else if (part == "deep")
            o.allow_deep = true;
        else
            return false;
        any = true;
    }
    return any;
}

}  // namespace dungeon
