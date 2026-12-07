#include <minecraft_finders/dungeon.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <unordered_set>
#include <vector>

namespace dungeon {
namespace {

struct Pt {
    double x, y, z;
};

double dist2(Pt a, Pt b) {
    double dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

struct Ball {
    Pt c{0, 0, 0};
    double r2 = -1;  // <0 => no ball yet (contains nothing; Welzl must grow)
    bool contains(Pt p) const { return r2 >= 0 && dist2(c, p) <= r2 + 1e-7; }
};

Ball ball1(Pt a) { return {a, 0}; }

Ball ball2(Pt a, Pt b) {
    Pt c{(a.x + b.x) * 0.5, (a.y + b.y) * 0.5, (a.z + b.z) * 0.5};
    return {c, dist2(c, a)};
}

Ball ball3(Pt a, Pt b, Pt c) {
    // Circumcenter of triangle in its plane; fall back to diameter if degenerate.
    Pt ab{b.x - a.x, b.y - a.y, b.z - a.z};
    Pt ac{c.x - a.x, c.y - a.y, c.z - a.z};
    Pt n{ab.y * ac.z - ab.z * ac.y, ab.z * ac.x - ab.x * ac.z, ab.x * ac.y - ab.y * ac.x};
    double n2 = n.x * n.x + n.y * n.y + n.z * n.z;
    if (n2 < 1e-18) {
        Ball best = ball2(a, b);
        for (Ball cand : {ball2(a, c), ball2(b, c)})
            if (cand.r2 < best.r2)
                best = cand;
        return best;
    }
    double ab2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
    double ac2 = ac.x * ac.x + ac.y * ac.y + ac.z * ac.z;
    // Circumcenter in plane: solve 2 ab·d = ab2, 2 ac·d = ac2, n·d = 0.
    double A[3][4] = {{2 * ab.x, 2 * ab.y, 2 * ab.z, ab2},
                      {2 * ac.x, 2 * ac.y, 2 * ac.z, ac2},
                      {n.x, n.y, n.z, 0}};
    for (int col = 0; col < 3; ++col) {
        int piv = col;
        for (int r = col + 1; r < 3; ++r)
            if (std::fabs(A[r][col]) > std::fabs(A[piv][col]))
                piv = r;
        if (std::fabs(A[piv][col]) < 1e-12) {
            Ball best = ball2(a, b);
            for (Ball cand : {ball2(a, c), ball2(b, c)})
                if (cand.r2 < best.r2)
                    best = cand;
            return best;
        }
        if (piv != col)
            for (int k = 0; k < 4; ++k)
                std::swap(A[piv][k], A[col][k]);
        double div = A[col][col];
        for (int k = col; k < 4; ++k)
            A[col][k] /= div;
        for (int r = 0; r < 3; ++r) {
            if (r == col)
                continue;
            double f = A[r][col];
            for (int k = col; k < 4; ++k)
                A[r][k] -= f * A[col][k];
        }
    }
    Pt center{a.x + A[0][3], a.y + A[1][3], a.z + A[2][3]};
    return {center, dist2(center, a)};
}

Ball ball4(Pt a, Pt b, Pt c, Pt d) {
    // Solve for center O: |O-a|=|O-b|=|O-c|=|O-d|
    double M[3][4] = {
        {2 * (b.x - a.x), 2 * (b.y - a.y), 2 * (b.z - a.z),
         (b.x * b.x + b.y * b.y + b.z * b.z) - (a.x * a.x + a.y * a.y + a.z * a.z)},
        {2 * (c.x - a.x), 2 * (c.y - a.y), 2 * (c.z - a.z),
         (c.x * c.x + c.y * c.y + c.z * c.z) - (a.x * a.x + a.y * a.y + a.z * a.z)},
        {2 * (d.x - a.x), 2 * (d.y - a.y), 2 * (d.z - a.z),
         (d.x * d.x + d.y * d.y + d.z * d.z) - (a.x * a.x + a.y * a.y + a.z * a.z)},
    };
    for (int col = 0; col < 3; ++col) {
        int piv = col;
        for (int r = col + 1; r < 3; ++r)
            if (std::fabs(M[r][col]) > std::fabs(M[piv][col]))
                piv = r;
        if (std::fabs(M[piv][col]) < 1e-12) {
            Ball best = ball3(a, b, c);
            for (Ball cand : {ball3(a, b, d), ball3(a, c, d), ball3(b, c, d)})
                if (cand.r2 < best.r2)
                    best = cand;
            return best;
        }
        if (piv != col)
            for (int k = 0; k < 4; ++k)
                std::swap(M[piv][k], M[col][k]);
        double div = M[col][col];
        for (int k = col; k < 4; ++k)
            M[col][k] /= div;
        for (int r = 0; r < 3; ++r) {
            if (r == col)
                continue;
            double f = M[r][col];
            for (int k = col; k < 4; ++k)
                M[r][k] -= f * M[col][k];
        }
    }
    Pt center{M[0][3], M[1][3], M[2][3]};
    return {center, dist2(center, a)};
}

Ball trivial(const std::vector<Pt> &r) {
    if (r.empty())
        return {};
    if (r.size() == 1)
        return ball1(r[0]);
    if (r.size() == 2)
        return ball2(r[0], r[1]);
    if (r.size() == 3)
        return ball3(r[0], r[1], r[2]);
    return ball4(r[0], r[1], r[2], r[3]);
}

Ball welzl(std::vector<Pt> &p, std::vector<Pt> &r, int n) {
    if (n == 0 || r.size() == 4)
        return trivial(r);
    Ball b = welzl(p, r, n - 1);
    if (b.contains(p[n - 1]))
        return b;
    r.push_back(p[n - 1]);
    b = welzl(p, r, n - 1);
    r.pop_back();
    return b;
}

Ball smallest_enclosing_ball(std::vector<Pt> pts) {
    static thread_local std::mt19937 rng{0xC0FFEE};
    std::shuffle(pts.begin(), pts.end(), rng);
    std::vector<Pt> r;
    return welzl(pts, r, int(pts.size()));
}

bool seb_within_radius(const std::vector<Hit> &spawners, double radius) {
    std::vector<Pt> pts;
    pts.reserve(spawners.size());
    for (const auto &h : spawners)
        pts.push_back({double(h.x), double(h.y), double(h.z)});
    Ball b = smallest_enclosing_ball(std::move(pts));
    return b.r2 >= 0 && b.r2 <= radius * radius + 1e-6;
}

bool covers_all(int ax, int ay, int az, const std::vector<Hit> &spawners, int radius) {
    const int64_t r2 = int64_t(radius) * radius;
    for (const auto &h : spawners) {
        int64_t dx = int64_t(ax) - h.x;
        int64_t dy = int64_t(ay) - h.y;
        int64_t dz = int64_t(az) - h.z;
        if (dx * dx + dy * dy + dz * dz > r2)
            return false;
    }
    return true;
}

bool find_afk(const std::vector<Hit> &spawners, int radius, int &ax, int &ay, int &az) {
    if (spawners.empty())
        return false;
    double sx = 0, sy = 0, sz = 0;
    for (const auto &h : spawners) {
        sx += h.x;
        sy += h.y;
        sz += h.z;
    }
    sx /= double(spawners.size());
    sy /= double(spawners.size());
    sz /= double(spawners.size());
    int cx = int(std::lround(sx));
    int cy = int(std::lround(sy));
    int cz = int(std::lround(sz));

    // Expand SEB center neighborhood; radius bound keeps search finite.
    const int span = radius;
    int best_x = 0, best_y = 0, best_z = 0;
    double best_score = std::numeric_limits<double>::infinity();
    bool found = false;
    for (int x = cx - span; x <= cx + span; ++x)
        for (int y = cy - span; y <= cy + span; ++y)
            for (int z = cz - span; z <= cz + span; ++z) {
                if (!covers_all(x, y, z, spawners, radius))
                    continue;
                double dx = x - sx, dy = y - sy, dz = z - sz;
                double score = dx * dx + dy * dy + dz * dz;
                if (!found || score < best_score) {
                    found = true;
                    best_score = score;
                    best_x = x;
                    best_y = y;
                    best_z = z;
                }
            }
    if (!found)
        return false;
    ax = best_x;
    ay = best_y;
    az = best_z;
    return true;
}

bool is_adj(const std::vector<std::vector<int>> &nbr, int a, int b) {
    if (a == b)
        return false;
    const auto &v = nbr[a];
    return std::binary_search(v.begin(), v.end(), b);
}

void bron_kerbosch(std::vector<int> R, std::vector<int> P, std::vector<int> X,
                   const std::vector<std::vector<int>> &nbr,
                   std::vector<std::vector<int>> &cliques) {
    if (P.empty() && X.empty()) {
        if (!R.empty())
            cliques.push_back(R);
        return;
    }
    int pivot = -1, best = -1;
    auto score = [&](int v) {
        int c = 0;
        for (int u : P)
            if (is_adj(nbr, v, u))
                ++c;
        return c;
    };
    for (int v : P) {
        int s = score(v);
        if (s > best) {
            best = s;
            pivot = v;
        }
    }
    for (int v : X) {
        int s = score(v);
        if (s > best) {
            best = s;
            pivot = v;
        }
    }
    std::vector<int> candidates;
    for (int v : P)
        if (pivot < 0 || !is_adj(nbr, pivot, v))
            candidates.push_back(v);
    for (int v : candidates) {
        std::vector<int> P2, X2;
        for (int u : P)
            if (is_adj(nbr, v, u))
                P2.push_back(u);
        for (int u : X)
            if (is_adj(nbr, v, u))
                X2.push_back(u);
        std::vector<int> R2 = R;
        R2.push_back(v);
        bron_kerbosch(std::move(R2), std::move(P2), std::move(X2), nbr, cliques);
        P.erase(std::find(P.begin(), P.end(), v));
        X.push_back(v);
    }
}

std::vector<Hit> subset_hits(const std::vector<Hit> &all, const std::vector<int> &idx) {
    std::vector<Hit> out;
    out.reserve(idx.size());
    for (int i : idx)
        out.push_back(all[i]);
    return out;
}

bool is_subset(const std::vector<int> &a, const std::vector<int> &b) {
    // both sorted
    size_t j = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        while (j < b.size() && b[j] < a[i])
            ++j;
        if (j >= b.size() || b[j] != a[i])
            return false;
        ++j;
    }
    return true;
}

uint64_t cluster_fingerprint(const Cluster &c) {
    uint64_t h = 14695981039346656037ULL;
    h ^= uint64_t(c.links);
    h *= 1099511628211ULL;
    for (const auto &s : c.spawners) {
        h ^= uint64_t(uint32_t(s.x));
        h *= 1099511628211ULL;
        h ^= uint64_t(uint32_t(s.y));
        h *= 1099511628211ULL;
        h ^= uint64_t(uint32_t(s.z));
        h *= 1099511628211ULL;
    }
    return h;
}

bool spawner_set_subset(const Cluster &a, const Cluster &b) {
    // a.spawners / b.spawners sorted by x,z,y
    size_t j = 0;
    for (size_t i = 0; i < a.spawners.size(); ++i) {
        while (j < b.spawners.size()) {
            const auto &pa = a.spawners[i];
            const auto &pb = b.spawners[j];
            if (pb.x < pa.x || (pb.x == pa.x && (pb.z < pa.z || (pb.z == pa.z && pb.y < pa.y)))) {
                ++j;
                continue;
            }
            break;
        }
        if (j >= b.spawners.size())
            return false;
        const auto &pa = a.spawners[i];
        const auto &pb = b.spawners[j];
        if (pa.x != pb.x || pa.y != pb.y || pa.z != pb.z)
            return false;
        ++j;
    }
    return true;
}

std::vector<Cluster> clusters_from_hits(const std::vector<Hit> &hits, int min_links) {
    std::vector<Cluster> clusters;
    const int n = int(hits.size());
    if (n < min_links)
        return clusters;

    const double R = double(kAfkSphereRadius);
    const double max_pair = 2.0 * R;
    const double max_pair2 = max_pair * max_pair + 1e-6;

    // Sparse adjacency (no n×n matrix).
    std::vector<std::vector<int>> nbr(n);
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            double dx = double(hits[i].x - hits[j].x);
            double dy = double(hits[i].y - hits[j].y);
            double dz = double(hits[i].z - hits[j].z);
            if (dx * dx + dy * dy + dz * dz <= max_pair2) {
                nbr[i].push_back(j);
                nbr[j].push_back(i);
            }
        }
    }
    for (auto &v : nbr)
        std::sort(v.begin(), v.end());

    std::vector<int> all(n);
    for (int i = 0; i < n; ++i)
        all[i] = i;
    std::vector<std::vector<int>> maximal_cliques;
    bron_kerbosch({}, all, {}, nbr, maximal_cliques);

    struct Cand {
        std::vector<int> idx;
    };
    std::vector<Cand> valid;

    auto consider_set = [&](std::vector<int> idx) {
        if (int(idx.size()) < min_links)
            return;
        std::sort(idx.begin(), idx.end());
        idx.erase(std::unique(idx.begin(), idx.end()), idx.end());
        if (int(idx.size()) < min_links)
            return;
        auto sub = subset_hits(hits, idx);
        if (!seb_within_radius(sub, R))
            return;
        int ax, ay, az;
        if (!find_afk(sub, kAfkSphereRadius, ax, ay, az))
            return;
        valid.push_back({std::move(idx)});
    };

    for (auto &clique : maximal_cliques) {
        const int m = int(clique.size());
        if (m < min_links)
            continue;
        if (m <= 18) {
            const uint32_t lim = 1u << m;
            for (uint32_t mask = 0; mask < lim; ++mask) {
                if (static_cast<int>(std::popcount(mask)) < min_links)
                    continue;
                std::vector<int> idx;
                idx.reserve(min_links);
                for (int b = 0; b < m; ++b)
                    if (mask & (1u << b))
                        idx.push_back(clique[b]);
                consider_set(std::move(idx));
            }
        } else {
            consider_set(clique);
            for (int drop = 0; drop < m; ++drop) {
                std::vector<int> idx;
                for (int i = 0; i < m; ++i)
                    if (i != drop)
                        idx.push_back(clique[i]);
                consider_set(std::move(idx));
            }
        }
    }

    std::sort(valid.begin(), valid.end(), [](const Cand &a, const Cand &b) {
        if (a.idx.size() != b.idx.size())
            return a.idx.size() > b.idx.size();
        return a.idx < b.idx;
    });
    std::vector<Cand> maximal_valid;
    for (const auto &c : valid) {
        bool dominated = false;
        for (const auto &keep : maximal_valid) {
            if (keep.idx.size() >= c.idx.size() && is_subset(c.idx, keep.idx)) {
                dominated = true;
                break;
            }
        }
        if (!dominated) {
            maximal_valid.erase(std::remove_if(maximal_valid.begin(), maximal_valid.end(),
                                               [&](const Cand &k) { return is_subset(k.idx, c.idx); }),
                                maximal_valid.end());
            maximal_valid.push_back(c);
        }
    }

    for (const auto &c : maximal_valid) {
        auto sub = subset_hits(hits, c.idx);
        int ax, ay, az;
        if (!find_afk(sub, kAfkSphereRadius, ax, ay, az))
            continue;
        Cluster cl;
        cl.x = ax;
        cl.y = ay;
        cl.z = az;
        cl.links = int(sub.size());
        cl.origin_distance = std::sqrt(double(ax) * ax + double(ay) * ay + double(az) * az);
        cl.spawners = std::move(sub);
        std::sort(cl.spawners.begin(), cl.spawners.end(), [](const Hit &a, const Hit &b) {
            if (a.x != b.x)
                return a.x < b.x;
            if (a.z != b.z)
                return a.z < b.z;
            return a.y < b.y;
        });
        clusters.push_back(std::move(cl));
    }
    return clusters;
}

}  // namespace

std::vector<Cluster> search_multi(const Options &options, int min_links) {
    if (min_links < 2)
        throw std::invalid_argument("min_links must be >= 2");

    Options base = options;
    base.allow_normal = true;
    base.allow_deep = true;

    int min_x = base.min_x, max_x = base.max_x, min_z = base.min_z, max_z = base.max_z;
    if (min_x > max_x)
        std::swap(min_x, max_x);
    if (min_z > max_z)
        std::swap(min_z, max_z);

    const int tile = base.tile_blocks > 0 ? base.tile_blocks : (max_x - min_x + 1);
    const int halo = kAfkSphereRadius;  // AFK in core ⇒ spawners within ±16

    std::vector<Cluster> clusters;

    auto cancelled = [&]() {
        return base.cancel && base.cancel->load(std::memory_order_relaxed);
    };

    for (int x0 = min_x; x0 <= max_x; x0 += tile) {
        for (int z0 = min_z; z0 <= max_z; z0 += tile) {
            if (cancelled())
                break;
            const int core_x1 = x0;
            const int core_x2 = std::min(max_x, x0 + tile - 1);
            const int core_z1 = z0;
            const int core_z2 = std::min(max_z, z0 + tile - 1);

            Options part = base;
            part.min_x = std::max(min_x, core_x1 - halo);
            part.max_x = std::min(max_x, core_x2 + halo);
            part.min_z = std::max(min_z, core_z1 - halo);
            part.max_z = std::min(max_z, core_z2 + halo);
            part.tile_blocks = 0;  // one region; Terrain caches die with the tile

            auto hits = search(part);
            if (cancelled())
                break;
            auto local = clusters_from_hits(hits, min_links);
            for (auto &cl : local) {
                // Ownership by AFK XZ in core — each cluster emitted once across tiles.
                if (cl.x < core_x1 || cl.x > core_x2 || cl.z < core_z1 || cl.z > core_z2)
                    continue;
                clusters.push_back(std::move(cl));
            }
        }
        if (cancelled())
            break;
    }

    // Fingerprint dedupe + keep maximal spawner-sets only.
    std::sort(clusters.begin(), clusters.end(), [](const Cluster &a, const Cluster &b) {
        if (a.links != b.links)
            return a.links > b.links;
        return cluster_fingerprint(a) < cluster_fingerprint(b);
    });
    std::vector<Cluster> maximal;
    std::unordered_set<uint64_t> seen_fp;
    for (auto &cl : clusters) {
        if (!seen_fp.insert(cluster_fingerprint(cl)).second)
            continue;
        bool dominated = false;
        for (const auto &keep : maximal) {
            if (keep.links >= cl.links && spawner_set_subset(cl, keep)) {
                dominated = true;
                break;
            }
        }
        if (dominated)
            continue;
        maximal.erase(std::remove_if(maximal.begin(), maximal.end(),
                                     [&](const Cluster &k) { return spawner_set_subset(k, cl); }),
                      maximal.end());
        maximal.push_back(std::move(cl));
    }
    clusters = std::move(maximal);

    std::sort(clusters.begin(), clusters.end(), [](const Cluster &a, const Cluster &b) {
        if (a.links != b.links)
            return a.links > b.links;
        if (a.origin_distance != b.origin_distance)
            return a.origin_distance < b.origin_distance;
        if (a.x != b.x)
            return a.x < b.x;
        if (a.z != b.z)
            return a.z < b.z;
        return a.y < b.y;
    });
    return clusters;
}

}  // namespace dungeon
