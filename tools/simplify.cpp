// Makes a triangle mesh lighter: joins corners step by step where it changes the shape least
// (quadric error, Garland and Heckbert). Used by tools/rig_angel.py.
//   c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
//   simplify in.bin out.bin triangles
// in: int corners, int triangles, corners * float4 (place, importance), triangles * int3.
// out: the same, but with the number of the first corner it came from instead of the importance.
// Open edges keep their line.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <queue>
#include <unordered_map>
#include <vector>

namespace {

struct V { double x, y, z; };
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct Quadric {
    std::array<double, 10> m{};
    void plane(V n, double d, double w) {
        const double p[4] = {n.x, n.y, n.z, d};
        for (int i = 0, k = 0; i < 4; ++i) {
            for (int j = i; j < 4; ++j) m[static_cast<std::size_t>(k++)] += w * p[i] * p[j];
        }
    }
    void add(const Quadric& o) { for (std::size_t i = 0; i < 10; ++i) m[i] += o.m[i]; }
    double at(V v) const {
        return m[0] * v.x * v.x + 2 * m[1] * v.x * v.y + 2 * m[2] * v.x * v.z + 2 * m[3] * v.x + m[4] * v.y * v.y +
               2 * m[5] * v.y * v.z + 2 * m[6] * v.y + m[7] * v.z * v.z + 2 * m[8] * v.z + m[9];
    }
};

struct Join { double cost; int a, b, stampA, stampB; V to; bool operator<(const Join& o) const { return cost > o.cost; } };

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    std::FILE* file = std::fopen(argv[1], "rb");
    int counts[2];
    if (file == nullptr || std::fread(counts, 4, 2, file) != 2) return 1;
    std::vector<std::array<float, 4>> in(static_cast<std::size_t>(counts[0]));
    std::vector<std::array<int, 3>> faces(static_cast<std::size_t>(counts[1]));
    if (std::fread(in.data(), 16, in.size(), file) != in.size() || std::fread(faces.data(), 12, faces.size(), file) != faces.size()) return 1;
    std::fclose(file);
    const std::size_t n = in.size();
    std::vector<V> at(n);
    std::vector<Quadric> q(n);
    std::vector<std::vector<int>> around(n);
    std::vector<int> stamp(n, 0);
    std::vector<char> dead(n, 0), gone(faces.size(), 0);
    for (std::size_t i = 0; i < n; ++i) at[i] = {in[i][0], in[i][1], in[i][2]};
    const auto id = [](int i) { return static_cast<std::size_t>(i); };
    for (std::size_t f = 0; f < faces.size(); ++f) {
        const auto [a, b, c] = faces[f];
        V normal = cross(at[id(b)] - at[id(a)], at[id(c)] - at[id(a)]);
        const double size = std::sqrt(dot(normal, normal));
        for (const int i : faces[f]) around[id(i)].push_back(static_cast<int>(f));
        if (size < 1e-14) continue;
        normal = {normal.x / size, normal.y / size, normal.z / size};
        for (const int i : faces[f]) q[id(i)].plane(normal, -dot(normal, at[id(a)]), size * in[id(i)][3]);
    }
    // An edge with only one face is a border. A steep plane through it keeps it in place.
    std::unordered_map<long long, int> uses;
    const auto key = [n](int a, int b) { return static_cast<long long>(std::min(a, b)) * static_cast<long long>(n) + std::max(a, b); };
    for (const auto& f : faces) for (std::size_t k = 0; k < 3; ++k) ++uses[key(f[k], f[(k + 1) % 3])];
    for (const auto& f : faces) {
        for (std::size_t k = 0; k < 3; ++k) {
            const int a = f[k], b = f[(k + 1) % 3];
            if (uses[key(a, b)] != 1) continue;
            const V way = at[id(b)] - at[id(a)];
            V normal = cross(way, cross(at[id(f[1])] - at[id(f[0])], at[id(f[2])] - at[id(f[0])]));
            const double size = std::sqrt(dot(normal, normal));
            if (size < 1e-16) continue;
            normal = {normal.x / size, normal.y / size, normal.z / size};
            for (const int i : {a, b}) q[id(i)].plane(normal, -dot(normal, at[id(a)]), 12.0 * dot(way, way));
        }
    }
    std::priority_queue<Join> queue;
    const auto offer = [&](int a, int b) {
        Quadric both = q[id(a)];
        both.add(q[id(b)]);
        const V p = at[id(a)], r = at[id(b)];
        V best = p;
        double cost = 1e30;
        for (const double t : {0.0, 0.25, 0.5, 0.75, 1.0}) {
            const V v{p.x + (r.x - p.x) * t, p.y + (r.y - p.y) * t, p.z + (r.z - p.z) * t};
            const double c = both.at(v);
            if (c < cost) { cost = c; best = v; }
        }
        const V way = p - r;
        queue.push({std::max(cost, 0.0) + 1e-9 * dot(way, way), a, b, stamp[id(a)], stamp[id(b)], best});
    };
    for (const auto& f : faces) {
        for (std::size_t k = 0; k < 3; ++k) if (f[k] < f[(k + 1) % 3]) offer(f[k], f[(k + 1) % 3]);
    }
    auto left = static_cast<int>(faces.size());
    const int wanted = std::atoi(argv[3]);
    // Does a face turn over or get very thin when one corner moves?
    const auto spoils = [&](int moving, int other, V to) {
        for (const int f : around[id(moving)]) {
            if (gone[id(f)]) continue;
            const auto& t = faces[id(f)];
            if (t[0] == other || t[1] == other || t[2] == other) continue;
            V p[3], r[3];
            for (std::size_t k = 0; k < 3; ++k) { p[k] = at[id(t[k])]; r[k] = t[k] == moving ? to : p[k]; }
            const V a = cross(p[1] - p[0], p[2] - p[0]), b = cross(r[1] - r[0], r[2] - r[0]);
            const double la = std::sqrt(dot(a, a)), lb = std::sqrt(dot(b, b));
            if (la > 1e-14 && (lb < 1e-13 || dot(a, b) < 0.25 * la * lb)) return true;
        }
        return false;
    };
    std::vector<int> mark(n, -1);
    int round = 0;
    while (left > wanted && !queue.empty()) {
        const Join j = queue.top();
        queue.pop();
        if (dead[id(j.a)] || dead[id(j.b)] || stamp[id(j.a)] != j.stampA || stamp[id(j.b)] != j.stampB) continue;
        // More than two common neighbours would fold the surface onto itself.
        ++round;
        int common = 0;
        for (const int f : around[id(j.a)]) if (!gone[id(f)]) for (const int v : faces[id(f)]) mark[id(v)] = round;
        std::vector<int> seen;
        for (const int f : around[id(j.b)]) if (!gone[id(f)]) for (const int v : faces[id(f)]) {
            if (v != j.a && v != j.b && mark[id(v)] == round && std::find(seen.begin(), seen.end(), v) == seen.end()) { seen.push_back(v); ++common; }
        }
        if (common > 2 || spoils(j.a, j.b, j.to) || spoils(j.b, j.a, j.to)) continue;
        at[id(j.a)] = j.to;
        q[id(j.a)].add(q[id(j.b)]);
        in[id(j.a)][3] = std::max(in[id(j.a)][3], in[id(j.b)][3]);
        dead[id(j.b)] = 1;
        ++stamp[id(j.a)];
        std::vector<int> kept;
        for (const int from : {j.a, j.b}) for (const int f : around[id(from)]) {
            if (gone[id(f)]) continue;
            auto& t = faces[id(f)];
            for (int& v : t) if (v == j.b) v = j.a;
            if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2]) { gone[id(f)] = 1; --left; continue; }
            if (std::find(kept.begin(), kept.end(), f) == kept.end()) kept.push_back(f);
        }
        around[id(j.a)] = kept;
        around[id(j.b)].clear();
        std::vector<int> next;
        for (const int f : kept) for (const int v : faces[id(f)]) if (v != j.a && std::find(next.begin(), next.end(), v) == next.end()) { next.push_back(v); offer(j.a, v); }
    }
    std::vector<int> place(n, -1);
    std::vector<std::array<float, 4>> out;
    std::vector<std::array<int, 3>> shapes;
    for (std::size_t f = 0; f < faces.size(); ++f) {
        if (gone[f]) continue;
        std::array<int, 3> t = faces[f];
        for (int& v : t) {
            if (place[id(v)] < 0) { place[id(v)] = static_cast<int>(out.size()); out.push_back({static_cast<float>(at[id(v)].x), static_cast<float>(at[id(v)].y), static_cast<float>(at[id(v)].z), static_cast<float>(v)}); }
            v = place[id(v)];
        }
        shapes.push_back(t);
    }
    counts[0] = static_cast<int>(out.size());
    counts[1] = static_cast<int>(shapes.size());
    file = std::fopen(argv[2], "wb");
    if (file == nullptr) return 1;
    std::fwrite(counts, 4, 2, file);
    std::fwrite(out.data(), 16, out.size(), file);
    std::fwrite(shapes.data(), 12, shapes.size(), file);
    std::fclose(file);
    std::printf("%d triangles\n", counts[1]);
}
