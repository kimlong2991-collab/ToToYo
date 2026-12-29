// Renders the background of the home screen: a stone terrace, a lake and a temple.
//
//   g++ -O3 -march=native -ffast-math -fopenmp tools/lobby_picture.cpp -o lobby_picture
//   ./lobby_picture day 256 day.raw        (clear, day, sunset or night)
//   python3 tools/finish_lobby.py day.raw content/lobby/day.png
//
// A small path tracer: light flies from the sun and the sky over stone, leaves and water into the camera.
// Every shape is made by this file, so the pictures are fully original.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

using std::vector;
constexpr float kPi = 3.14159265f;

struct V {
    float x = 0, y = 0, z = 0;
};
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline V operator*(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V a) { return std::sqrt(dot(a, a)); }
inline V norm(V a) { const float l = len(a); return l > 1e-12f ? a * (1 / l) : V{0, 1, 0}; }
inline V mix(V a, V b, float t) { return a + (b - a) * t; }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float a, float b) { return std::min(std::max(v, a), b); }
inline float smooth(float a, float b, float v) { const float t = clampf((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
inline V rgb(uint32_t h) {  // sRGB to linear
    const auto c = [](uint32_t v) { return std::pow(static_cast<float>(v) / 255, 2.2f); };
    return {c(h >> 16 & 255), c(h >> 8 & 255), c(h & 255)};
}

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 0x1234567) { next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return static_cast<uint32_t>(s >> 32); }
    float f() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float in(float a, float b) { return a + (b - a) * f(); }
    V ball() { V p; do { p = {in(-1, 1), in(-1, 1), in(-1, 1)}; } while (dot(p, p) > 1); return p; }
};

inline float hash3(int x, int y, int z) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFFFF) * (1.0f / 16777216.0f);
}
inline float noise(V p) {
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    const int x = static_cast<int>(fx), y = static_cast<int>(fy), z = static_cast<int>(fz);
    const auto s = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    const float u = s(p.x - fx), v = s(p.y - fy), w = s(p.z - fz);
    const auto l = [](float a, float b, float t) { return a + (b - a) * t; };
    return l(l(l(hash3(x, y, z), hash3(x + 1, y, z), u), l(hash3(x, y + 1, z), hash3(x + 1, y + 1, z), u), v),
             l(l(hash3(x, y, z + 1), hash3(x + 1, y, z + 1), u), l(hash3(x, y + 1, z + 1), hash3(x + 1, y + 1, z + 1), u), v), w);
}
inline float fbm(V p, int octaves) {
    float sum = 0, amp = 0.5f, all = 0;
    for (int i = 0; i < octaves; ++i) {
        sum += noise(p) * amp;
        all += amp;
        amp *= 0.5f;
        p = V{p.x * 2.03f + 17.1f, p.y * 2.03f + 3.7f, p.z * 2.03f + 9.2f};
    }
    return sum / all;
}
inline float worley(V p) {
    const int x = static_cast<int>(std::floor(p.x)), y = static_cast<int>(std::floor(p.y)), z = static_cast<int>(std::floor(p.z));
    float best = 9;
    for (int i = -1; i < 2; ++i) for (int j = -1; j < 2; ++j) for (int k = -1; k < 2; ++k) {
        const int a = x + i, b = y + j, c = z + k;
        const V q{static_cast<float>(a) + hash3(a, b, c), static_cast<float>(b) + hash3(a + 57, b, c), static_cast<float>(c) + hash3(a, b + 91, c)};
        const V d = q - p;
        best = std::min(best, dot(d, d));
    }
    return std::sqrt(best);
}

// ---------------------------------------------------------------- shapes
enum Mat : uint8_t { kStone, kRoofStone, kLeaf, kBark, kGround, kHill, kFloor, kWater, kGlow, kPetal, kPlain };

struct Tri {
    V a, e1, e2;
    V na, nb, nc;  // for a round look
    V color;
    Mat mat = kStone;
};
struct Node {
    V lo; int left = 0;   // first triangle or first child
    V hi; int count = 0;  // 0: a branch
};
struct Box { V lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    void add(V p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
    void add(const Box& b) { add(b.lo); add(b.hi); }
    float area() const { const V d = hi - lo; return d.x < 0 ? 0 : d.x * d.y + d.y * d.z + d.z * d.x; } };

// Puts boxes into a tree. order says which box is where.
struct Tree {
    vector<Node> nodes;
    vector<int> order;
    void build(const vector<Box>& boxes, int leaf) {
        order.resize(boxes.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
        nodes.clear();
        nodes.reserve(boxes.size() * 2);
        nodes.push_back({});
        split(boxes, 0, 0, static_cast<int>(boxes.size()), leaf);
    }
    void split(const vector<Box>& boxes, int at, int from, int to, int leaf) {
        Box all, mid;
        for (int i = from; i < to; ++i) { const Box& b = boxes[order[i]]; all.add(b); mid.add((b.lo + b.hi) * 0.5f); }
        nodes[at].lo = all.lo; nodes[at].hi = all.hi;
        const int n = to - from;
        const auto axisOf = [](V v, int a) { return a == 0 ? v.x : a == 1 ? v.y : v.z; };
        int bestAxis = -1, bestBin = 0;
        float best = 1e30f;
        constexpr int kBins = 16;
        if (n > leaf) {
            for (int a = 0; a < 3; ++a) {
                const float lo = axisOf(mid.lo, a), hi = axisOf(mid.hi, a);
                if (hi - lo < 1e-7f) continue;
                Box bins[kBins]; int counts[kBins] = {};
                for (int i = from; i < to; ++i) { const Box& b = boxes[order[i]]; const int k = std::min(kBins - 1, static_cast<int>((axisOf((b.lo + b.hi) * 0.5f, a) - lo) / (hi - lo) * kBins)); bins[k].add(b); ++counts[k]; }
                float right[kBins]; Box r; int rc = 0;
                for (int k = kBins - 1; k > 0; --k) { if (counts[k]) r.add(bins[k]); rc += counts[k]; right[k] = r.area() * static_cast<float>(rc); }
                Box l; int lc = 0;
                for (int k = 0; k < kBins - 1; ++k) { if (counts[k]) l.add(bins[k]); lc += counts[k]; const float cost = l.area() * static_cast<float>(lc) + right[k + 1]; if (lc && lc < n && cost < best) { best = cost; bestAxis = a; bestBin = k; } }
            }
        }
        if (bestAxis < 0) { if (n > leaf && n > 8) { const int m = (from + to) / 2; branch(boxes, at, from, m, to, leaf); return; } nodes[at].left = from; nodes[at].count = n; return; }
        const float lo = axisOf(mid.lo, bestAxis), hi = axisOf(mid.hi, bestAxis);
        const int m = static_cast<int>(std::partition(order.begin() + from, order.begin() + to, [&](int i) { const Box& b = boxes[i]; return std::min(kBins - 1, static_cast<int>((axisOf((b.lo + b.hi) * 0.5f, bestAxis) - lo) / (hi - lo) * kBins)) <= bestBin; }) - order.begin());
        branch(boxes, at, from, m, to, leaf);
    }
    void branch(const vector<Box>& boxes, int at, int from, int m, int to, int leaf) {
        const int child = static_cast<int>(nodes.size());
        nodes.push_back({}); nodes.push_back({});
        nodes[at].left = child; nodes[at].count = 0;
        split(boxes, child, from, m, leaf);
        split(boxes, child + 1, m, to, leaf);
    }
    template <typename F> void walk(V o, V inv, float& tmax, const F& leafHit) const {
        int stack[96]; int top = 0; stack[top++] = 0;
        const auto near = [&](const Node& n) {
            const float x0 = (n.lo.x - o.x) * inv.x, x1 = (n.hi.x - o.x) * inv.x, y0 = (n.lo.y - o.y) * inv.y, y1 = (n.hi.y - o.y) * inv.y, z0 = (n.lo.z - o.z) * inv.z, z1 = (n.hi.z - o.z) * inv.z;
            const float a = std::max(std::max(std::min(x0, x1), std::min(y0, y1)), std::max(std::min(z0, z1), 0.0f));
            const float b = std::min(std::min(std::max(x0, x1), std::max(y0, y1)), std::min(std::max(z0, z1), tmax));
            return a <= b ? a : 1e30f;
        };
        if (near(nodes[0]) > 1e29f) return;
        while (top) {
            const Node& n = nodes[static_cast<size_t>(stack[--top])];
            if (n.count) { for (int i = 0; i < n.count; ++i) if (leafHit(order[static_cast<size_t>(n.left + i)])) return; continue; }
            const float a = near(nodes[static_cast<size_t>(n.left)]), b = near(nodes[static_cast<size_t>(n.left + 1)]);
            const int first = a < b ? n.left : n.left + 1;
            if (std::max(a, b) < 1e29f) stack[top++] = a < b ? n.left + 1 : n.left;
            if (std::min(a, b) < 1e29f) stack[top++] = first;
        }
    }
};

struct Shape {
    vector<Tri> t;
    Tree tree;
    void finish() {
        vector<Box> boxes(t.size());
        for (size_t i = 0; i < t.size(); ++i) { boxes[i].add(t[i].a); boxes[i].add(t[i].a + t[i].e1); boxes[i].add(t[i].a + t[i].e2); }
        tree.build(boxes, 3);
        vector<Tri> sorted; sorted.reserve(t.size());
        for (int i : tree.order) sorted.push_back(t[static_cast<size_t>(i)]);
        t.swap(sorted);
        for (size_t i = 0; i < tree.order.size(); ++i) tree.order[i] = static_cast<int>(i);
    }
    // Building
    V color{0.5f, 0.5f, 0.5f};
    Mat mat = kStone;
    void tri(V a, V b, V c) { const V n = norm(cross(b - a, c - a)); t.push_back({a, b - a, c - a, n, n, n, color, mat}); }
    void tri(V a, V b, V c, V na, V nb, V nc) { t.push_back({a, b - a, c - a, na, nb, nc, color, mat}); }
    void quad(V a, V b, V c, V d) { tri(a, b, c); tri(a, c, d); }
    void quad(V a, V b, V c, V d, V na, V nb, V nc, V nd) { tri(a, b, c, na, nb, nc); tri(a, c, d, na, nc, nd); }
    // top: how wide the upper side is
    void box(V m, V s, float topX = 1, float topZ = 1) {
        const float x = s.x / 2, y = s.y / 2, z = s.z / 2, u = x * topX, w = z * topZ;
        const V p[8] = {m + V{-x, -y, z}, m + V{x, -y, z}, m + V{x, -y, -z}, m + V{-x, -y, -z}, m + V{-u, y, w}, m + V{u, y, w}, m + V{u, y, -w}, m + V{-u, y, -w}};
        quad(p[0], p[1], p[5], p[4]); quad(p[1], p[2], p[6], p[5]); quad(p[2], p[3], p[7], p[6]); quad(p[3], p[0], p[4], p[7]); quad(p[4], p[5], p[6], p[7]);
    }
    void tube(const vector<V>& p, const std::function<float(float)>& radius, int sides) {
        V side = std::fabs(norm(p[1] - p[0]).y) < 0.9f ? V{0, 1, 0} : V{1, 0, 0};
        vector<V> ring, last, rn, ln;
        for (size_t i = 0; i < p.size(); ++i) {
            const V d = norm(p[std::min(i + 1, p.size() - 1)] - p[i ? i - 1 : 0]);
            side = norm(side - d * dot(side, d));
            const V up = cross(d, side);
            const float r = radius(static_cast<float>(i) / static_cast<float>(p.size() - 1));
            ring.clear(); rn.clear();
            for (int k = 0; k <= sides; ++k) { const float a = 2 * kPi * static_cast<float>(k) / static_cast<float>(sides); const V n = side * std::cos(a) + up * std::sin(a); ring.push_back(p[i] + n * r); rn.push_back(n); }
            if (i) for (int k = 0; k < sides; ++k) quad(last[k], last[k + 1], ring[k + 1], ring[k], ln[k], ln[k + 1], rn[k + 1], rn[k]);
            last = ring; ln = rn;
        }
    }
    // Turned on a wheel: x is the radius, y the height
    void lathe(V m, const vector<std::pair<float, float>>& p, int sides) {
        for (size_t i = 0; i + 1 < p.size(); ++i) for (int k = 0; k < sides; ++k) {
            const float a = 2 * kPi * static_cast<float>(k) / static_cast<float>(sides), b = 2 * kPi * static_cast<float>(k + 1) / static_cast<float>(sides);
            const V A{std::cos(a), 0, std::sin(a)}, B{std::cos(b), 0, std::sin(b)};
            quad(m + A * p[i].first + V{0, p[i].second, 0}, m + B * p[i].first + V{0, p[i].second, 0}, m + B * p[i + 1].first + V{0, p[i + 1].second, 0}, m + A * p[i + 1].first + V{0, p[i + 1].second, 0});
        }
    }
};

struct Thing {
    const Shape* shape;
    V at;
    float size, c, s;   // turn around the height
    V tint{1, 1, 1};
};

// ---------------------------------------------------------------- the world
constexpr float kLake = -1.1f;
constexpr float kEdge = -8.3f;  // the terrace ends here

struct World {
    vector<Shape*> shapes;
    vector<Thing> things;
    Tree tree;
    Shape* make() { shapes.push_back(new Shape()); return shapes.back(); }
    void put(const Shape* s, V at, float size = 1, float turn = 0, V tint = {1, 1, 1}) { things.push_back({s, at, size, std::cos(turn), std::sin(turn), tint}); }
    void finish() {
        #pragma omp parallel for schedule(dynamic)
        for (size_t i = 0; i < shapes.size(); ++i) shapes[i]->finish();
        vector<Box> boxes(things.size());
        for (size_t i = 0; i < things.size(); ++i) {
            const Node& n = things[i].shape->tree.nodes[0];
            for (int k = 0; k < 8; ++k) boxes[i].add(out(things[i], {k & 1 ? n.lo.x : n.hi.x, k & 2 ? n.lo.y : n.hi.y, k & 4 ? n.lo.z : n.hi.z}));
        }
        tree.build(boxes, 2);
    }
    static V turn(const Thing& g, V p) { return {p.x * g.c + p.z * g.s, p.y, -p.x * g.s + p.z * g.c}; }
    static V back(const Thing& g, V p) { return {p.x * g.c - p.z * g.s, p.y, p.x * g.s + p.z * g.c}; }
    static V out(const Thing& g, V p) { return turn(g, p) * g.size + g.at; }
};

struct HitAt { float t = 1e30f; const Tri* tri = nullptr; const Thing* thing = nullptr; float u = 0, v = 0; };

bool trace(const World& w, V o, V d, HitAt& h, bool any) {
    const V inv{1 / (std::fabs(d.x) < 1e-9f ? 1e-9f : d.x), 1 / (std::fabs(d.y) < 1e-9f ? 1e-9f : d.y), 1 / (std::fabs(d.z) < 1e-9f ? 1e-9f : d.z)};
    bool found = false;
    w.tree.walk(o, inv, h.t, [&](int id) {
        const Thing& g = w.things[static_cast<size_t>(id)];
        const V lo = World::back(g, o - g.at) * (1 / g.size), ld = World::back(g, d) * (1 / g.size);
        const V li{1 / (std::fabs(ld.x) < 1e-9f ? 1e-9f : ld.x), 1 / (std::fabs(ld.y) < 1e-9f ? 1e-9f : ld.y), 1 / (std::fabs(ld.z) < 1e-9f ? 1e-9f : ld.z)};
        g.shape->tree.walk(lo, li, h.t, [&](int k) {
            const Tri& t = g.shape->t[static_cast<size_t>(k)];
            const V p = cross(ld, t.e2);
            const float det = dot(t.e1, p);
            if (std::fabs(det) < 1e-14f) return false;
            const float f = 1 / det;
            const V s = lo - t.a;
            const float u = dot(s, p) * f;
            if (u < 0 || u > 1) return false;
            const V q = cross(s, t.e1);
            const float v = dot(ld, q) * f;
            if (v < 0 || u + v > 1) return false;
            const float at = dot(t.e2, q) * f;
            if (at < 1e-5f || at >= h.t) return false;
            h.t = at; h.tri = &t; h.thing = &g; h.u = u; h.v = v;
            found = true;
            return any;
        });
        return any && found;
    });
    return found;
}

// ---------------------------------------------------------------- plants
void leafAt(Shape& s, Rng& r, V at, float size, V color, V away) {
    const V n = norm(r.ball() * 0.9f + V{0, 0.55f, 0} + away * 0.5f);
    const V d = norm(cross(n, r.ball()));
    const V e = cross(n, d);
    s.color = color * r.in(0.65f, 1.25f);
    const V tip = at + d * size, side = at + d * (size * 0.45f), sag = n * (size * 0.12f);
    const V round = norm(n + away * 0.7f);
    s.tri(at, side + e * (size * 0.27f) + sag, tip, round, round, round);
    s.tri(at, tip, side - e * (size * 0.27f) + sag, round, round, round);
}

struct TreeLook { float height, spread, trunk, first; int depth, leaves; float leaf, clump; V green, flower; float flowers; bool twisted; };

void growTree(Shape& s, uint64_t seed, const TreeLook& look) {
    Rng r(seed);
    vector<std::pair<V, V>> tips;
    const std::function<void(V, V, float, float, int)> branch = [&](V p, V d, float l, float rad, int depth) {
        vector<V> way{p};
        V at = p, dir = d;
        const int steps = depth == 0 ? 7 : 5;
        for (int i = 0; i < steps; ++i) {
            dir = norm(dir + r.ball() * (look.twisted ? 0.42f : 0.20f) + V{0, depth == 0 ? 0.10f : 0.05f, 0});
            at = at + dir * (l / static_cast<float>(steps));
            way.push_back(at);
        }
        const float end = rad * (depth == 0 ? 0.72f : 0.55f);
        s.mat = kBark; s.color = rgb(0x6A5A4C);
        s.tube(way, [&](float t) { return mixf(rad * (depth == 0 && t < 0.08f ? 1.5f : 1), end, t); }, depth == 0 ? 12 : depth < 3 ? 7 : 4);
        if (depth >= look.depth) { tips.push_back({at, dir}); return; }
        if (depth >= look.depth - 1) tips.push_back({way[3], dir});
        const int kids = depth == 0 ? 5 : 3 + (r.f() < 0.4f ? 1 : 0);
        const float around = r.f() * 6.28f;
        for (int i = 0; i < kids; ++i) {
            const float a = around + 6.283f * (static_cast<float>(i) + r.in(-0.25f, 0.25f)) / static_cast<float>(kids);
            const V side = norm(cross(dir, V{std::cos(a), 0.12f, std::sin(a)}));
            const float open = depth == 0 ? look.spread : look.spread * 0.85f;
            const V from = i == 0 || depth > 0 ? at : way[static_cast<size_t>(steps - (i % 3))];
            branch(from, norm(dir * (1 - 0.35f * open) + side * open + V{0, 0.10f, 0}), l * r.in(0.62f, 0.82f), end * r.in(0.60f, 0.78f), depth + 1);
        }
    };
    branch({0, -0.2f, 0}, {r.in(-0.08f, 0.08f), 1, r.in(-0.08f, 0.08f)}, look.height * look.first, look.trunk, 0);
    V middle;
    for (const auto& t : tips) middle = middle + t.first * (1 / static_cast<float>(tips.size()));
    const int each = std::max(1, look.leaves / static_cast<int>(tips.size()));
    for (const auto& t : tips) {
        const float own = r.in(0.75f, 1.2f);
        const bool blooms = r.f() < look.flowers;
        for (int i = 0; i < each; ++i) {
            const V o = r.ball();
            const V at = t.first + V{o.x, o.y * 0.65f, o.z} * look.clump;
            const bool flower = blooms && r.f() < 0.93f;
            s.mat = flower ? kPetal : kLeaf;
            const V c = flower ? mix(look.flower, V{0.95f, 0.88f, 0.92f}, r.f() * r.f() * 0.6f) : look.green * V{own * r.in(0.8f, 1.35f), own, own * r.in(0.6f, 1.0f)};
            leafAt(s, r, at, look.leaf * r.in(0.6f, 1.2f) * (flower ? 0.8f : 1), c, norm(at - middle));
        }
    }
}

void growPalm(Shape& s, uint64_t seed) {  // sugar palm, 13 high
    Rng r(seed);
    const float high = 13;
    vector<V> way;
    const float bend = r.in(-0.7f, 0.7f);
    for (int i = 0; i <= 26; ++i) { const float t = static_cast<float>(i) / 26; way.push_back({bend * t * t, high * t - 0.3f, 0.3f * std::sin(t * 3)}); }
    s.mat = kBark; s.color = rgb(0x5E554C);
    s.tube(way, [](float t) { return 0.26f - 0.06f * t + 0.012f * std::sin(t * 160) + 0.18f * std::exp(-t * 25); }, 12);
    const V top = way.back();
    for (int i = 0; i < 46; ++i) {
        const float a = static_cast<float>(i) * 2.39996f, e = i < 36 ? 1.45f - 1.9f * static_cast<float>(i) / 36 : r.in(-1.35f, -0.9f);
        const bool dry = i >= 36;
        const V d = norm(V{std::cos(a) * std::cos(e), std::sin(e), std::sin(a) * std::cos(e)});
        const float stem = r.in(1.1f, 1.5f);
        const V end = top + d * stem + V{0, -0.12f, 0};
        s.mat = kBark; s.color = dry ? rgb(0x6A5638) : rgb(0x6C7A3A);
        s.tube({top, top + d * stem * 0.5f, end}, [](float) { return 0.03f; }, 4);
        s.mat = kLeaf;
        const V side = norm(cross(d, V{0, 1, 0.01f})), up = cross(side, d);
        constexpr int kRays = 34;
        for (int k = 0; k < kRays; ++k) {
            const float b = (static_cast<float>(k) / (kRays - 1) - 0.5f) * 4.6f;
            const V ray = norm(d * std::cos(b) + side * std::sin(b) + up * r.in(0.02f, 0.22f));
            const V wide = norm(cross(ray, up)) * 0.055f;
            const float l = r.in(1.0f, 1.25f);
            s.color = (dry ? rgb(0x7A6644) : rgb(0x4C6A2C)) * r.in(0.7f, 1.2f);
            const V mid = end + ray * (l * 0.6f), tip = end + ray * l + V{0, -0.10f * l, 0};
            s.quad(end - wide * 0.4f, end + wide * 0.4f, mid + wide + up * 0.02f, mid - wide - up * 0.02f);
            s.tri(mid - wide - up * 0.02f, mid + wide + up * 0.02f, tip);
        }
    }
}

void growGrass(Shape& s, uint64_t seed, float high, float room, int count, V color) {
    Rng r(seed);
    s.mat = kLeaf;
    for (int i = 0; i < count; ++i) {
        const float a = r.f() * 6.283f, q = std::sqrt(r.f()) * room;
        const V at{std::cos(a) * q, -0.03f, std::sin(a) * q};
        const V lean = V{r.in(-1, 1), 0, r.in(-1, 1)} * (high * 0.35f);
        const float h = high * r.in(0.5f, 1.15f), w = 0.010f + high * 0.012f;
        const V side = norm(V{r.in(-1, 1), 0, r.in(-1, 1)}) * w;
        s.color = color * r.in(0.6f, 1.3f);
        const V mid = at + lean * 0.35f + V{0, h * 0.62f, 0};
        s.quad(at - side, at + side, mid + side * 0.7f, mid - side * 0.7f);
        s.tri(mid - side * 0.7f, mid + side * 0.7f, at + lean + V{0, h, 0});
    }
}

void lotusLeaf(Shape& s, uint64_t seed) {  // half a meter wide, on the water
    Rng r(seed);
    s.mat = kLeaf;
    const float lift = r.f() < 0.4f ? r.in(0.12f, 0.30f) : 0.012f;
    const float cup = lift > 0.05f ? 0.10f : 0.02f;
    s.color = rgb(0x4E7A3C) * r.in(0.8f, 1.2f);
    constexpr int kSides = 40;
    const auto rim = [&](int k, float q) { const float a = 6.1f * static_cast<float>(k) / kSides + 0.09f; const float w = q * (0.5f + 0.012f * std::sin(a * 9)); return V{std::cos(a) * w, lift + cup * q * q + (q > 0.8f ? 0.012f * std::sin(a * 11 + static_cast<float>(seed)) : 0), std::sin(a) * w}; };
    for (int k = 0; k < kSides; ++k) for (int q = 0; q < 4; ++q) s.quad(rim(k, 0.25f * q), rim(k, 0.25f * (q + 1)), rim(k + 1, 0.25f * (q + 1)), rim(k + 1, 0.25f * q));
}
void lotusFlower(Shape& s, uint64_t seed) {
    Rng r(seed);
    const float stem = r.in(0.22f, 0.42f);
    s.mat = kLeaf; s.color = rgb(0x5C7E3E);
    s.tube({{0, -0.1f, 0}, {0.02f, stem * 0.6f, 0}, {0, stem, 0}}, [](float) { return 0.009f; }, 6);
    s.mat = kPetal;
    const float open = r.in(0.5f, 1.05f);
    for (int ring = 0; ring < 3; ++ring) for (int k = 0; k < 8; ++k) {
        const float a = 0.7854f * (static_cast<float>(k) + 0.33f * static_cast<float>(ring)), e = 1.45f - open * (0.35f + 0.42f * static_cast<float>(ring));
        const V o{std::cos(a), 0, std::sin(a)}, side{-std::sin(a), 0, std::cos(a)};
        const float l = 0.17f + 0.015f * static_cast<float>(ring);
        V last[2]; V at{0, stem, 0};
        for (int i = 0; i <= 6; ++i) {
            const float t = static_cast<float>(i) / 6, w = 0.052f * std::pow(std::max(0.0f, std::sin(kPi * std::pow(t * 0.94f + 0.05f, 0.8f))), 0.8f);
            const float now = e + 0.7f * t * (1 - open * 0.4f);
            s.color = mix(rgb(0xF8E0EA), rgb(0xE0508C), smooth(0.25f, 1.0f, t));
            const V l0 = at - side * w, r0 = at + side * w;
            if (i) s.quad(last[0], last[1], r0, l0);
            last[0] = l0; last[1] = r0;
            at = at + (o * std::cos(now) + V{0, std::sin(now), 0}) * (l / 6);
        }
    }
    s.color = rgb(0xE8C040); s.lathe({0, stem, 0}, {{0.0f, 0.0f}, {0.03f, 0.045f}, {0.036f, 0.06f}, {0.0f, 0.062f}}, 10);
}

// ---------------------------------------------------------------- stone
// Tower like a closed lotus: steps that get smaller, each with small gables and points at its corners.
void tower(Shape& s, V foot, float wide, float high) {
    const auto plan = [](float half) {  // a square with stepped corners
        const float a = half, b = half * 0.84f, c = half * 0.66f, d = half * 0.46f;
        return vector<std::pair<float, float>>{{d, a}, {c, b}, {b, c}, {a, d}};
    };
    const auto block = [&](float y, float h, float half, float top) {
        const auto p = plan(half);
        for (const auto& q : p) s.box(foot + V{0, y + h / 2, 0}, {q.first * 2, h, q.second * 2}, top, top);
    };
    s.mat = kRoofStone;
    const float base = high * 0.27f;
    block(0, base * 0.12f, wide * 0.62f, 0.97f);
    block(base * 0.12f, base * 0.88f, wide * 0.5f, 1);
    block(base * 0.92f, base * 0.10f, wide * 0.56f, 1.02f);
    // Doors with pillars and pointed gables on all sides.
    for (int side = 0; side < 4; ++side) {
        const float a = static_cast<float>(side) * kPi / 2;
        const V out{std::sin(a), 0, std::cos(a)}, along{std::cos(a), 0, -std::sin(a)};
        const auto at = [&](float u, float y, float o) { return foot + along * u + out * (wide * 0.5f + o) + V{0, y, 0}; };
        const auto slab = [&](float u, float y, float w, float h, float o, float d) {
            const V x = along * (w / 2), z = out * d;
            const V p0 = at(u, y, o) - x, p1 = at(u, y, o) + x, up{0, h, 0};
            s.quad(p0 + z, p1 + z, p1 + z + up, p0 + z + up); s.quad(p1 + z, p1, p1 + up, p1 + z + up); s.quad(p0, p0 + z, p0 + z + up, p0 + up); s.quad(p0 + z + up, p1 + z + up, p1 + up, p0 + up);
        };
        const float w = wide * 0.46f;
        slab(-w * 0.42f, 0, w * 0.16f, base * 0.62f, 0, wide * 0.22f);
        slab(w * 0.42f, 0, w * 0.16f, base * 0.62f, 0, wide * 0.22f);
        slab(0, base * 0.60f, w * 1.1f, base * 0.09f, 0, wide * 0.25f);
        s.mat = kPlain; s.color = rgb(0x0E0C0A);
        slab(0, 0, w * 0.55f, base * 0.60f, 0, wide * 0.02f);
        s.mat = kRoofStone;
        for (int layer = 0; layer < 3; ++layer) {  // flame shaped gable, three behind each other
            const float gw = w * (1.15f - 0.26f * static_cast<float>(layer)), gh = base * (0.55f + 0.20f * static_cast<float>(layer)), o = wide * (0.24f - 0.10f * static_cast<float>(layer)), y = base * 0.68f;
            V last = at(-gw / 2, y, o), lastBack = at(-gw / 2, y, o - wide * 0.09f);
            const V mid = at(0, y, o);
            for (int i = 1; i <= 16; ++i) {
                const float t = static_cast<float>(i) / 16 * 2 - 1;
                const float h = gh * std::pow(std::max(0.0f, 1 - std::fabs(t)), 0.62f) * (1 + 0.05f * std::cos(t * 34));
                const V now = at(t * gw / 2, y + h, o), nowBack = at(t * gw / 2, y + h, o - wide * 0.09f);
                s.tri(mid, now, last); s.quad(last, now, nowBack, lastBack);
                last = now; lastBack = nowBack;
            }
        }
    }
    // The bud.
    constexpr int kSteps = 9;
    float y = base;
    for (int i = 0; i < kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps;
        const float h = high * 0.62f / kSteps * (1.18f - 0.36f * t);
        const float half = wide * 0.5f * std::pow(std::cos(t * 1.30f), 0.62f) * (1.0f + 0.05f * std::sin(t * 3.1f));
        block(y, h * 0.55f, half * 0.93f, 0.97f);
        block(y + h * 0.55f, h * 0.18f, half * 1.04f, 1.03f);
        block(y + h * 0.73f, h * 0.27f, half * 0.90f, 0.92f);
        for (const auto& q : plan(half * 1.02f)) for (int k = 0; k < 4; ++k) {
            const V p = foot + V{(k & 1 ? 1.0f : -1.0f) * q.first, y + h * 0.73f, (k & 2 ? 1.0f : -1.0f) * q.second};
            s.box(p + V{0, h * 0.40f, 0}, {half * 0.13f, h * 0.80f, half * 0.13f}, 0.12f, 0.12f);
        }
        for (int side = 0; side < 4; ++side) {
            const float a = static_cast<float>(side) * kPi / 2;
            for (const float u : {-0.24f, 0.0f, 0.24f}) {
                const V p = foot + V{std::sin(a), 0, std::cos(a)} * (half * 1.03f) + V{std::cos(a), 0, -std::sin(a)} * (half * u) + V{0, y + h * 0.73f, 0};
                const float big = u == 0 ? 1.25f : 0.9f;
                s.box(p + V{0, h * 0.42f * big, 0}, {half * 0.20f * big, h * 0.84f * big, half * 0.20f * big}, 0.08f, 0.08f);
            }
        }
        y += h;
    }
    s.lathe(foot + V{0, y - high * 0.01f, 0}, {{wide * 0.17f, 0}, {wide * 0.19f, high * 0.02f}, {wide * 0.13f, high * 0.04f}, {wide * 0.14f, high * 0.052f}, {wide * 0.07f, high * 0.075f}, {wide * 0.05f, high * 0.10f}, {0.0f, high * 0.15f}}, 16);
}

// A gallery along x: base, pillars and a ribbed roof.
void gallery(Shape& s, V a, V b, float high, bool pillars) {
    const V d = b - a;
    const float l = len(d);
    const V x = d * (1 / l), z{-x.z, 0, x.x};
    const float deep = high * 0.42f;
    const auto bar = [&](float from, float to, float y0, float y1, float z0, float z1) {
        const V p[4] = {a + x * from + z * z0, a + x * to + z * z0, a + x * to + z * z1, a + x * from + z * z1};
        const V l0{0, y0, 0}, h0{0, y1, 0};
        for (int i = 0; i < 4; ++i) { const V m = p[i], n = p[(i + 1) % 4]; s.quad(m + l0, n + l0, n + h0, m + h0); }
        s.quad(p[0] + h0, p[1] + h0, p[2] + h0, p[3] + h0);
    };
    s.mat = kRoofStone;
    bar(0, l, 0, high * 0.22f, -deep * 1.25f, deep * 1.25f);
    bar(0, l, high * 0.05f, high * 0.10f, -deep * 1.33f, deep * 1.33f);
    if (pillars) {
        const int n = std::max(2, static_cast<int>(l / (high * 0.26f)));
        for (int i = 0; i <= n; ++i) for (const float side : {-1.0f, 1.0f}) { const float c = l * static_cast<float>(i) / static_cast<float>(n), w = high * 0.045f; bar(c - w, c + w, high * 0.22f, high * 0.68f, side * deep - w, side * deep + w); }
        s.mat = kPlain; s.color = rgb(0x1C1814);
        bar(0, l, high * 0.22f, high * 0.68f, -deep * 0.35f, deep * 0.35f);
        s.mat = kRoofStone;
    } else {
        bar(0, l, high * 0.22f, high * 0.68f, -deep, deep);
        s.mat = kPlain; s.color = rgb(0x14110E);
        const int n = static_cast<int>(l / (high * 0.55f));
        for (int i = 0; i < n; ++i) { const float c = l * (static_cast<float>(i) + 0.5f) / static_cast<float>(n), w = high * 0.14f; bar(c - w, c + w, high * 0.34f, high * 0.58f, -deep * 1.012f, deep * 1.012f); }
        s.mat = kRoofStone;
        for (int i = 0; i < n; ++i) for (int k = 0; k < 5; ++k) { const float c = l * (static_cast<float>(i) + 0.5f) / static_cast<float>(n) + high * 0.056f * static_cast<float>(k - 2), w = high * 0.012f; bar(c - w, c + w, high * 0.34f, high * 0.58f, -deep * 1.03f, deep * 1.03f); }
    }
    bar(0, l, high * 0.68f, high * 0.76f, -deep * 1.15f, deep * 1.15f);
    const int ribs = static_cast<int>(l / (high * 0.05f));
    V last[13]; 
    for (int i = 0; i <= ribs * 2; ++i) {
        const float c = l * static_cast<float>(i) / static_cast<float>(ribs * 2), r = i % 2 ? 1.0f : 0.965f;
        V now[13];
        for (int k = 0; k <= 12; ++k) { const float g = kPi * static_cast<float>(k) / 12; const float cs = std::cos(g); now[k] = a + x * c + z * (deep * 1.12f * r * (cs < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(cs), 0.75f)) + V{0, high * 0.76f + high * 0.30f * r * std::pow(std::max(0.0f, std::sin(g)), 0.85f), 0}; }
        if (i) for (int k = 0; k < 12; ++k) s.quad(last[k], now[k], now[k + 1], last[k + 1]);
        std::copy(now, now + 13, last);
    }
    for (int i = 0; i < ribs / 3; ++i) { const float c = l * (static_cast<float>(i) + 0.5f) / static_cast<float>(ribs / 3); s.box(a + x * c + V{0, high * 1.10f, 0}, {high * 0.05f, high * 0.12f, high * 0.05f}, 0.1f, 0.1f); }
}

void stairs(Shape& s, V top, float wide, float high, float run, int steps) {  // down to +z
    s.mat = kRoofStone;
    for (int i = 0; i < steps; ++i) { const float t = static_cast<float>(i) / static_cast<float>(steps); s.box(top + V{0, -high * t - high * 0.5f * (1 - t) - 0, run * (t + 0.5f / static_cast<float>(steps))}, {wide, high * (1 - t), run / static_cast<float>(steps)}); }
    for (const float side : {-1.0f, 1.0f}) for (int k = 0; k < 3; ++k) { const float t = (static_cast<float>(k) + 0.5f) / 3; s.box(top + V{side * wide * 0.56f, -high * t - high * (1 - t) * 0.5f + high * 0.06f, run * t}, {wide * 0.10f, high * (1 - t) + high * 0.12f, run / 3}); }
}

void temple(Shape& s) {  // about 74 wide, 34 high, looks to +z
    s.mat = kRoofStone; s.color = {1, 1, 1};
    // Three terraces with moldings.
    const auto terrace = [&](float y, float h, float w, float d, float z) {
        constexpr float kProfile[][3] = {{0, 0.16f, 1.02f}, {0.16f, 0.24f, 1.0f}, {0.24f, 0.44f, 0.985f}, {0.44f, 0.54f, 1.0f}, {0.54f, 0.78f, 0.985f}, {0.78f, 0.88f, 1.0f}, {0.88f, 1.0f, 1.015f}};
        s.mat = kRoofStone;
        for (const auto& p : kProfile) s.box({0, y + h * (p[0] + p[1]) / 2, z}, {w * p[2], h * (p[1] - p[0]), d * p[2] + (p[2] - 1) * w * 0.5f});
    };
    terrace(-2, 4.0f, 74, 40, -8);
    terrace(2.0f, 4.2f, 50, 30, -9);
    terrace(6.2f, 5.6f, 27, 22, -10);
    const auto ring = [&](float y, float w, float d, float z, float h, bool pillars) {
        gallery(s, {-w / 2, y, z + d / 2}, {w / 2, y, z + d / 2}, h, pillars);
        gallery(s, {w / 2, y, z + d / 2}, {w / 2, y, z - d / 2}, h, false);
        gallery(s, {-w / 2, y, z - d / 2}, {-w / 2, y, z + d / 2}, h, false);
    };
    ring(2.0f, 68, 34, -8, 4.4f, true);
    ring(6.2f, 45, 25, -9, 4.6f, false);
    ring(11.8f, 21, 16, -10, 3.4f, false);
    tower(s, {0, 11.8f, -10}, 7.4f, 24.5f);
    for (const float x : {-1.0f, 1.0f}) {
        tower(s, {x * 10.5f, 11.8f, -2}, 5.0f, 15.5f);
        tower(s, {x * 10.5f, 11.8f, -18}, 5.0f, 15.0f);
        tower(s, {x * 22.5f, 6.2f, 3.5f}, 4.6f, 12.0f);
        tower(s, {x * 34, 2.0f, 9}, 4.6f, 9.5f);
    }
    tower(s, {0, 6.2f, 3.8f}, 4.4f, 9.0f);
    tower(s, {0, 2.0f, 9.2f}, 5.4f, 9.5f);
    for (const float x : {-1.0f, 1.0f}) tower(s, {x * 6.6f, 2.0f, 9.2f}, 3.8f, 7.6f);
    stairs(s, {0, 11.8f, 1.2f}, 4, 5.6f, 4.0f, 18);
    stairs(s, {0, 2.0f, 12.2f}, 7, 4.0f, 6.5f, 12);
    // The way to the water.
    s.box({0, -1.1f, 32}, {8.4f, 1.5f, 27});
    for (const float x : {-4.0f, 4.0f}) { gallery(s, {x, -0.4f, 19}, {x, -0.4f, 45}, 0.9f, true); }
    // Two libraries in the garden.
    for (const float x : {-22.0f, 22.0f}) { s.mat = kRoofStone; s.box({x, -1, 25}, {13, 1.6f, 8}); gallery(s, {x - 5, -0.2f, 25}, {x + 5, -0.2f, 25}, 4.4f, false); s.box({x, 2.2f, 25}, {3.2f, 4.8f, 6.0f}); s.box({x, 5.3f, 25}, {3.4f, 1.6f, 6.2f}, 0.1f, 1); }
}

void nagaRail(Shape& s, float from, float to) {
    s.mat = kStone; s.color = {1, 1, 1};
    const float way = to > from ? 1.0f : -1.0f;
    const int posts = static_cast<int>(std::fabs(to - from) / 1.35f);
    for (int i = 0; i <= posts; ++i) {
        const float x = from + way * (0.9f + 1.35f * static_cast<float>(i));
        s.box({x, 0.07f, -7.85f}, {0.52f, 0.14f, 0.40f}, 0.94f, 0.94f);
        s.box({x, 0.19f, -7.85f}, {0.40f, 0.10f, 0.30f}, 0.80f, 0.80f);
        s.box({x, 0.36f, -7.85f}, {0.30f, 0.24f, 0.22f});
        s.box({x, 0.53f, -7.85f}, {0.34f, 0.10f, 0.26f}, 1.25f, 1.2f);
        s.box({x, 0.61f, -7.85f}, {0.44f, 0.06f, 0.32f});
    }
    // Low curb below.
    s.box({(from + to) / 2, 0.05f, -8.16f}, {std::fabs(to - from), 0.12f, 0.22f});
    vector<V> body;
    const float r0 = 0.155f;
    for (int i = 0; i <= 90; ++i) { const float t = static_cast<float>(i) / 90; body.push_back({to + (from + way * 0.55f - to) * t, 0.78f, -7.85f}); }
    for (int i = 1; i <= 26; ++i) { const float t = static_cast<float>(i) / 26, a = t * 1.65f; body.push_back({from + way * (0.55f - 0.62f * std::sin(a)), 0.78f + 0.62f * (1 - std::cos(a)) + 0.30f * t, -7.85f + 0.10f * t}); }
    s.tube(body, [&](float t) { return r0 * (1 + 0.035f * std::sin(t * 900)) * (t > 0.86f ? 1 + 0.35f * (t - 0.86f) / 0.14f : 1); }, 18);
    // Seven heads in a fan that looks to the hero.
    const V neck = body.back();
    for (int layer = 0; layer < 2; ++layer) {
        constexpr int kRim = 40;
        const float z = layer == 0 ? 0.00f : 0.05f, big = layer == 0 ? 1.0f : 0.80f;
        const V mid = neck + V{0, 0.25f, z};
        V last;
        for (int i = 0; i <= kRim; ++i) {
            const float a = (static_cast<float>(i) / kRim - 0.5f) * 3.7f;
            const float lobe = 0.62f + 0.10f * std::pow(std::fabs(std::cos(a * 3.5f / 1.85f * kPi / 2)), 0.6f) + 0.10f * std::cos(a);
            const V now = mid + V{std::sin(a) * lobe * 0.86f * big, std::cos(a) * lobe * 1.10f * big, 0.06f * std::cos(a * 3.4f)};
            if (i) { s.tri(mid, last, now); s.quad(last, now, now + V{0, 0, -0.10f}, last + V{0, 0, -0.10f}); }
            last = now;
        }
    }
    for (int h = 0; h < 7; ++h) {
        const float a = static_cast<float>(h - 3) * 0.50f, tall = 0.62f - 0.035f * std::fabs(static_cast<float>(h - 3));
        const V o{std::sin(a), std::cos(a) * 1.15f, 0};
        const V base = neck + V{0, 0.10f, 0.05f};
        // Neck, a wide hood, then the snout. It bends forward and looks a little down.
        vector<V> way;
        for (int i = 0; i <= 24; ++i) {
            const float t = static_cast<float>(i) / 24, up = std::min(1.0f, t / 0.62f), out = smooth(0.50f, 1.0f, t);
            way.push_back(base + o * (tall * (std::sin(up * 1.5708f) * 0.98f + 0.02f)) + V{0, -0.07f * out * out, 0.07f * up + 0.27f * out});
        }
        s.tube(way, [](float t) {
            const float head = std::exp(-std::pow((t - 0.72f) / 0.13f, 2.0f)) * 0.042f;
            return (0.066f + head) * std::sqrt(std::max(0.0f, 1 - std::pow(std::max(0.0f, (t - 0.72f) / 0.28f), 2.2f))) + 0.0005f; }, 14);
        for (const float e : {-1.0f, 1.0f}) s.lathe(way[17] + V{e * 0.075f * std::cos(a) , 0.05f, 0.03f}, {{0.0f, -0.026f}, {0.024f, -0.012f}, {0.028f, 0.0f}, {0.022f, 0.014f}, {0.0f, 0.026f}}, 10);
        s.box(base + o * (tall + 0.11f) + V{0, 0, 0.12f}, {0.07f, 0.16f, 0.06f}, 0.1f, 0.2f);
    }
}

void lantern(Shape& s, bool lit) {
    s.mat = kStone; s.color = {1, 1, 1};
    s.box({0, 0.06f, 0}, {0.70f, 0.12f, 0.70f}, 0.95f, 0.95f);
    s.lathe({0, 0.12f, 0}, {{0.30f, 0}, {0.30f, 0.05f}, {0.20f, 0.12f}, {0.13f, 0.22f}, {0.115f, 0.62f}, {0.15f, 0.66f}, {0.115f, 0.70f}, {0.13f, 0.90f}, {0.28f, 1.02f}, {0.31f, 1.05f}, {0.31f, 1.10f}, {0.0f, 1.10f}}, 24);
    for (int k = 0; k < 4; ++k) s.box({k & 1 ? 0.17f : -0.17f, 1.41f, k & 2 ? 0.17f : -0.17f}, {0.07f, 0.38f, 0.07f});
    s.box({0, 1.24f, 0}, {0.42f, 0.05f, 0.42f}); 
    s.mat = kGlow; s.color = lit ? V{1, 0.55f, 0.20f} : V{1, 0.62f, 0.28f};
    s.box({0, 1.41f, 0}, {0.27f, 0.32f, 0.27f}, 0.9f, 0.9f);
    s.mat = kStone; s.color = {1, 1, 1};
    s.box({0, 1.63f, 0}, {0.66f, 0.07f, 0.66f}, 1.05f, 1.05f);
    s.box({0, 1.73f, 0}, {0.66f, 0.15f, 0.66f}, 0.55f, 0.55f);
    s.lathe({0, 1.80f, 0}, {{0.17f, 0}, {0.12f, 0.05f}, {0.14f, 0.09f}, {0.07f, 0.16f}, {0.0f, 0.30f}}, 16);
}

// ---------------------------------------------------------------- ground
float shore(float x, float z) {  // height of the far land
    const float line = -60 + 5 * std::sin(x * 0.045f) + 7 * (noise({x * 0.05f, 3, 0}) - 0.5f) - 10 * smooth(-14, -44, x) * smooth(-120, -60, x);
    const float in = line - z;
    return kLake - 0.8f + 1.9f * smooth(-3, 6, in) + 2.2f * smooth(10, 70, in) + 0.5f * (fbm({x * 0.12f, 0, z * 0.12f}, 3) - 0.5f);
}
float hills(float x, float z) {
    const float far = smooth(-190, -420, z);
    float ridge = 0, amp = 1; V p{x * 0.0042f + 5.3f, 0, z * 0.0042f};
    for (int i = 0; i < 7; ++i) { ridge += amp * (1 - std::fabs(2 * noise(p) - 1)); amp *= 0.48f; p = p * 2.1f + V{1.7f, 0, 9.2f}; }
    const float low = smooth(120, 260, std::fabs(x - 60));  // lower behind the temple
    return kLake + far * (std::pow(ridge / 1.9f, 2.4f) * (70 + 95 * low) + 4) - 3 * (1 - far);
}

// ---------------------------------------------------------------- light
struct Theme {
    V sun, sunColor, zenith, horizon, glow;  // glow: around the sun
    float cover, haze, exposure;
    V hazeColor, cloudShade;
    bool night;
};
Theme themeOf(const std::string& name) {
    Theme t;
    if (name == "sunset") {
        t = {norm({-0.40f, 0.150f, -0.92f}), V{13.0f, 6.0f, 2.3f}, V{0.10f, 0.14f, 0.36f}, V{0.80f, 0.34f, 0.18f}, V{1.5f, 0.52f, 0.12f}, 0.48f, 0.00055f, 1.20f, V{0.62f, 0.34f, 0.26f}, V{0.15f, 0.12f, 0.24f}, false};
    } else if (name == "night") {
        t = {norm({-0.62f, 0.55f, 0.56f}), V{0.50f, 0.62f, 0.95f}, V{0.006f, 0.011f, 0.038f}, V{0.050f, 0.075f, 0.160f}, V{0.05f, 0.06f, 0.09f}, 0.44f, 0.0022f, 1.9f, V{0.050f, 0.072f, 0.150f}, V{0.016f, 0.022f, 0.052f}, true};
    } else if (name == "day") {
        t = {norm({-0.52f, 0.72f, 0.46f}), V{9.8f, 9.2f, 8.2f}, V{0.07f, 0.24f, 0.80f}, V{0.50f, 0.80f, 1.20f}, V{0.9f, 0.85f, 0.7f}, 0.435f, 0.0010f, 0.50f, V{0.62f, 0.86f, 1.15f}, V{0.42f, 0.52f, 0.72f}, false};
    } else {  // a clear golden morning
        t = {norm({-0.80f, 0.36f, 0.48f}), V{11.5f, 8.1f, 4.9f}, V{0.10f, 0.26f, 0.72f}, V{0.80f, 0.80f, 0.86f}, V{1.0f, 0.62f, 0.30f}, 0.425f, 0.0013f, 0.58f, V{0.74f, 0.70f, 0.70f}, V{0.30f, 0.34f, 0.48f}, false};
    }
    return t;
}

V airColor(const Theme& t, V d) {
    const float up = std::max(d.y, 0.0f);
    V c = mix(t.horizon, t.zenith, 1 - std::exp(-up * (t.night ? 5.0f : 4.6f)));
    const float s = std::max(dot(d, t.sun), 0.0f);
    c = c + t.glow * (0.55f * std::pow(s, 9) * std::exp(-up * 2.5f) + 0.9f * std::pow(s, 90));
    return c;
}

float cloudAt(V p, const Theme& t, int octaves) {  // meters
    const float h = (p.y - 900) / 2300;
    if (h < 0 || h > 1) return 0;
    const V q = p * (1 / 1900.0f) + V{t.night ? 31.0f : 4.0f, 0, t.cover * 40};
    const float where = fbm({q.x, 1.5f, q.z}, 4);
    const float tall = smooth(1 - t.cover - 0.04f, 1 - t.cover + 0.24f, where);
    if (tall <= 0) return 0;
    // Bulges as large as the cloud push its whole outline in and out.
    const V b = p * (1 / 900.0f);
    const float bulge = 1 - worley(b);
    const float top = tall * (0.45f + 0.75f * bulge);
    const float shape = smooth(0, 0.35f, tall) * smooth(-0.01f, 0.05f, h - 0.05f * bulge) * (1 - smooth(top * 0.55f, top + 0.02f, h));
    if (shape <= 0.01f) return 0;
    const V w = (p + V{60 * noise(p * 0.004f), 60 * noise(p * 0.004f + V{9, 1, 2}), 0}) * (1 / 330.0f);
    float puff = (1 - worley(w)) * 0.60f + (1 - worley(w * 2.4f + V{3, 1, 7})) * 0.26f;
    puff += octaves > 2 ? (1 - worley(w * 5.8f)) * 0.14f + (fbm(w * 11, 3) - 0.5f) * 0.16f : 0.05f;
    return std::max(0.0f, shape * 1.05f - (1 - puff) * 0.98f) * 4.5f;
}

V skyRay(const Theme& t, V d, Rng& r, bool fine) {
    V back = airColor(t, d);
    if (t.night && fine) {
        const V q = d * 380.0f;
        const float star = hash3(static_cast<int>(std::floor(q.x)), static_cast<int>(std::floor(q.y)), static_cast<int>(std::floor(q.z)));
        const V f{q.x - std::floor(q.x) - 0.5f, q.y - std::floor(q.y) - 0.5f, q.z - std::floor(q.z) - 0.5f};
        if (star > 0.9965f) back = back + V{0.8f, 0.9f, 1.1f} * (std::exp(-dot(f, f) * 60) * (0.25f + 1.2f * (star - 0.9965f) / 0.0035f));
    }
    if (d.y < 0.008f) return back;
    const float from = 900 / d.y, to = std::min(3200 / d.y, 42000.0f);
    if (from > 42000) return back;
    // High thin veils.
    {
        const float at = 7000 / (d.y + 0.05f);
        const float veil = smooth(0.52f, 0.86f, fbm({d.x * at * 0.00030f, d.z * at * 0.00012f + 4, 2.0f}, 5)) * 0.34f * smooth(0.02f, 0.10f, d.y);
        back = mix(back, mix(t.horizon, V{1, 1, 1} * (t.sunColor.x * 0.12f), 0.6f), t.night ? veil * 0.35f : veil);
    }
    const int steps = fine ? 150 : 48;
    const float step = (to - from) / static_cast<float>(steps);
    float through = 1, dist = 0, weight = 0;
    V light;
    const float c = dot(d, t.sun);
    const auto hg = [](float g, float x) { return (1 - g * g) / std::pow(1 + g * g - 2 * g * x, 1.5f) * 0.0796f; };
    const float phase = (hg(0.72f, c) * 0.55f + hg(-0.15f, c) * 0.75f) * 9.0f;
    for (int i = 0; i < steps && through > 0.01f; ++i) {
        const float at = from + (static_cast<float>(i) + r.f()) * step;
        const V p = d * at + V{0, 0, 0};
        const float n = cloudAt(p, t, 4);
        if (n <= 0) continue;
        float deep = 0;
        for (int k = 0; k < 6; ++k) deep += cloudAt(p + t.sun * (70.0f * static_cast<float>(1 << k) * 0.6f), t, 2) * 70.0f * static_cast<float>(1 << k) * 0.6f;
        const float sun = std::exp(-deep * 0.0060f) * 0.78f + 0.22f * std::exp(-deep * 0.0012f);
        const float powder = 1 - 0.55f * std::exp(-n * 5);
        const float h = (p.y - 900) / 2300;
        const V lit = t.sunColor * (sun * powder * phase * 0.185f) + mix(t.cloudShade, t.zenith + t.cloudShade, h) * (0.42f + 0.55f * h);
        const float gone = std::exp(-n * step * 0.0060f);
        light = light + lit * (through * (1 - gone));
        dist += at * through * (1 - gone); weight += through * (1 - gone);
        through *= gone;
    }
    V col = back * through + light;
    if (weight > 0.001f) {  // haze in front of far clouds
        const float hz = 1 - std::exp(-(dist / weight) * 0.000030f);
        col = mix(col, back * through + airColor(t, d) * (1 - through), hz);
    }
    return col;
}

struct Sky {
    Theme t;
    static constexpr int W = 2560, H = 460;     // in front of the camera, sharp
    static constexpr int LW = 512, LH = 192;    // all around, soft
    vector<V> front, round;
    static constexpr float kTanX = 0.98f, kTanY = 0.36f;
    void build() {
        front.resize(W * H); round.resize(LW * LH);
        #pragma omp parallel for schedule(dynamic, 4)
        for (int y = 0; y < H; ++y) { Rng r(static_cast<uint64_t>(y) + 99); for (int x = 0; x < W; ++x) { V sum; for (int k = 0; k < 4; ++k) sum = sum + skyRay(t, norm({((static_cast<float>(x) + r.f()) / W * 2 - 1) * kTanX, (static_cast<float>(y) + r.f()) / H * kTanY, -1}), r, true); front[static_cast<size_t>(y * W + x)] = sum * 0.25f; } }
        #pragma omp parallel for schedule(dynamic, 4)
        for (int y = 0; y < LH; ++y) { Rng r(static_cast<uint64_t>(y) + 9999); for (int x = 0; x < LW; ++x) { const float e = (static_cast<float>(y) + 0.5f) / LH * kPi / 2, a = (static_cast<float>(x) + 0.5f) / LW * 2 * kPi; round[static_cast<size_t>(y * LW + x)] = skyRay(t, {std::cos(e) * std::sin(a), std::sin(e), -std::cos(e) * std::cos(a)}, r, false); } }
    }
    static V pick(const vector<V>& m, int w, int h, float x, float y, bool wrap) {
        x -= 0.5f; y -= 0.5f;
        const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
        const float u = x - static_cast<float>(x0), v = y - static_cast<float>(y0);
        const auto at = [&](int a, int b) { a = wrap ? (a % w + w) % w : std::clamp(a, 0, w - 1); b = std::clamp(b, 0, h - 1); return m[static_cast<size_t>(b * w + a)]; };
        return mix(mix(at(x0, y0), at(x0 + 1, y0), u), mix(at(x0, y0 + 1), at(x0 + 1, y0 + 1), u), v);
    }
    V look(V d) const {
        d.y = std::fabs(d.y);
        if (d.z < -0.2f) { const float x = d.x / -d.z, y = d.y / -d.z; if (std::fabs(x) < kTanX && y < kTanY) return pick(front, W, H, (x / kTanX * 0.5f + 0.5f) * W, y / kTanY * H, false); }
        const float a = std::atan2(d.x, -d.z), e = std::asin(clampf(d.y, 0, 1));
        return pick(round, LW, LH, (a / (2 * kPi) + (a < 0 ? 1.0f : 0.0f)) * LW, e / (kPi / 2) * LH, true);
    }
};

struct Lamp { V at, color; };

struct Scene {
    World world;
    Sky sky;
    vector<Lamp> lamps;
    V ambient;  // light of the whole sky, for the body of the water
};

// How a surface looks at a point.
struct Surface { V color; V n; float rough = 1; float shine = 0; bool thin = false; V glow; };

float tileJoint(V p, float* id) {  // the floor: long slabs in shifted rows
    const float row = std::floor(p.z / 1.15f), x = p.x + 0.93f * hash3(static_cast<int>(row), 5, 1), col = std::floor(x / 1.86f);
    *id = hash3(static_cast<int>(row), static_cast<int>(col), 77);
    const float a = std::fabs(p.z / 1.15f - row - 0.5f) * 1.15f, b = std::fabs(x / 1.86f - col - 0.5f) * 1.86f;
    const float wobble = 0.006f * noise(p * 9);
    return std::min(0.575f - a, 0.93f - b) - wobble;
}

Surface surfaceAt(const Scene& sc, const HitAt& h, V p, V d) {
    const Tri& t = *h.tri;
    Surface s;
    V n = norm(World::turn(*h.thing, t.na * (1 - h.u - h.v) + t.nb * h.u + t.nc * h.v));
    if (dot(n, d) > 0) n = n * -1;
    s.n = n;
    const V tint = h.thing->tint;
    switch (t.mat) {
        case kLeaf: case kPetal: s.color = t.color * tint; s.thin = true; s.shine = t.mat == kLeaf ? 0.03f : 0; s.rough = 0.35f; break;
        case kBark: { const float k = fbm({p.x * 9, p.y * 2.2f, p.z * 9}, 4); s.color = t.color * (0.55f + 0.9f * k); break; }
        case kPlain: s.color = t.color; break;
        case kGlow: s.color = {0.8f, 0.7f, 0.5f}; s.glow = t.color * (sc.sky.t.night ? 9.0f : 2.6f); break;
        case kGround: { const float k = fbm(p * 0.6f, 4), m = fbm(p * 5, 3); s.color = mix(rgb(0x56663A), rgb(0x8A7A50), smooth(0.45f, 0.68f, k)) * (0.6f + 0.8f * m); s.color = mix(s.color, rgb(0x5E4E3A), smooth(kLake + 0.5f, kLake + 0.05f, p.y)); break; }
        case kHill: {
            const float k = fbm(p * 0.035f, 4), m = fbm(p * 0.22f, 4);
            const V wood = mix(rgb(0x2E4A26), rgb(0x5C7038), k) * (0.35f + 1.3f * m * m * 1.6f);
            const V rock = mix(rgb(0x8E867C), rgb(0xB8AC9A), noise(p * 0.08f)) * (0.6f + 0.7f * fbm({p.x * 0.10f, p.y * 0.02f, p.z * 0.10f}, 4));
            s.color = mix(rock, wood, smooth(0.50f, 0.68f, n.y + (k - 0.5f) * 0.35f));
            const float e = 0.9f; const V g{noise((p + V{e, 0, 0}) * 0.22f) - noise((p - V{e, 0, 0}) * 0.22f), 0, noise((p + V{0, 0, e}) * 0.22f) - noise((p - V{0, 0, e}) * 0.22f)};
            s.n = norm(n - g * 1.6f);
            break;
        }
        case kStone: case kRoofStone: {
            const bool far = t.mat == kRoofStone;
            const float size = far ? 0.32f : 3.2f;
            const float big = fbm(p * size, 5), small = fbm(p * (size * 11), 3);
            const float streak = fbm({p.x * size * 3.2f, p.y * size * 0.35f, p.z * size * 3.2f}, 4);
            V c = mix(rgb(0xA89880), rgb(0xCDBEA4), big);
            c = mix(c, rgb(0x4E4A44), smooth(0.50f, 0.72f, streak) * (far ? 0.78f : 0.55f));           // rain
            c = mix(c, rgb(0x7E8A54), smooth(0.58f, 0.74f, fbm(p * (size * 1.7f) + V{7, 3, 1}, 4)) * (n.y > 0.3f ? 0.75f : 0.35f));  // moss
            c = c * (0.50f + 0.62f * small);
            if (far) {  // courses of blocks
                const float row = p.y / 0.55f, col = (std::fabs(n.x) > 0.6f ? p.z : p.x) / 1.1f + 0.5f * hash3(static_cast<int>(std::floor(row)), 1, 2);
                const float joint = std::min(std::fabs(row - std::floor(row) - 0.5f) * 0.55f, 1.1f * std::fabs(col - std::floor(col) - 0.5f));
                (void)joint;
                const float edge = std::min(0.275f - std::fabs(row - std::floor(row) - 0.5f) * 0.55f, 0.55f - std::fabs(col - std::floor(col) - 0.5f) * 1.1f);
                c = c * (0.55f + 0.45f * smooth(0.0f, 0.05f, edge)) * (0.84f + 0.32f * hash3(static_cast<int>(std::floor(row)), static_cast<int>(std::floor(col)), 9));
            }
            s.color = c;
            const float e = far ? 0.05f : 0.004f, q = size * (far ? 4.0f : 7.0f);
            const float m = noise(p * q);
            const V g{noise((p + V{e, 0, 0}) * q) - m, noise((p + V{0, e, 0}) * q) - m, noise((p + V{0, 0, e}) * q) - m};
            s.n = norm(n - g * ((far ? 0.10f : 0.0035f) / e));
            break;
        }
        case kFloor: {
            float id; const float edge = tileJoint(p, &id);
            const float joint = smooth(0.012f, 0.002f, edge);
            const float a = fbm(p * 1.3f + V{id * 40, 0, 0}, 5), b = fbm(p * 14, 3);
            V c = mix(rgb(0x8C7E6C), rgb(0xBAAA92), 0.55f * a + 0.45f * id) * (0.46f + 0.52f * b);
            c = mix(c, rgb(0x4A443C), smooth(0.52f, 0.75f, fbm(p * 2.6f + V{3, 0, 8}, 4)) * 0.6f);
            c = mix(c, mix(rgb(0x2E2A22), rgb(0x55642E), noise(p * 2.2f)), joint * 0.92f);
            const float wet = smooth(0.42f, 0.60f, fbm(p * 0.42f + V{11, 0, 2.2f}, 4)) * (1 - joint);
            s.color = c * (1 - 0.45f * wet);
            s.shine = mixf(0.035f, 0.05f, wet);
            s.rough = mixf(0.26f, 0.012f, wet);
            const float e = 0.01f, m = noise(p * 6);
            s.n = norm(V{-(noise((p + V{e, 0, 0}) * 6) - m) / e * 0.004f * (1 - wet * 0.93f) + (joint > 0 && joint < 1 ? 0.10f * (hash3(static_cast<int>(p.x * 90), 0, static_cast<int>(p.z * 90)) - 0.5f) : 0), 1, -(noise((p + V{0, 0, e}) * 6) - m) / e * 0.004f * (1 - wet * 0.93f)});
            break;
        }
        case kWater: break;
    }
    return s;
}

V waterNormal(V p) {
    const auto wave = [](float x, float z) {
        return 0.060f * noise({x * 0.55f, 0, z * 0.9f}) + 0.024f * noise({x * 1.7f + 4, 1, z * 2.8f}) + 0.0075f * noise({x * 5.5f, 2, z * 8.0f}) + 0.0022f * noise({x * 15, 3, z * 19});
    };
    const float calm = 0.35f + 0.9f * smooth(0.35f, 0.65f, fbm({p.x * 0.05f, 0, p.z * 0.13f}, 3));
    const float e = 0.02f, m = wave(p.x, p.z);
    return norm(V{-(wave(p.x + e, p.z) - m) / e * calm, 1, -(wave(p.x, p.z + e) - m) / e * calm});
}

V haze(const Theme& t, V color, V d, float dist, float y0) {
    // Thick near the water, thin higher up.
    const float k = 1 / 38.0f, dy = std::fabs(d.y) < 1e-4f ? 1e-4f : d.y;
    const float low = std::exp(-std::max(0.0f, y0 - kLake) * k) * (1 - std::exp(-clampf(dist * dy * k, -20, 40))) / (dy * k);
    const float deep = dist * t.haze * 0.42f + low * t.haze * 0.75f;
    const float s = std::max(dot(d, t.sun), 0.0f);
    const V air = t.hazeColor + t.glow * (0.30f * std::pow(s, 6));
    const V gone{std::exp(-deep * 0.85f), std::exp(-deep), std::exp(-deep * 1.2f)};
    return color * gone + air * (V{1, 1, 1} - gone);
}

V hemisphere(V n, Rng& r) {
    const float a = 2 * kPi * r.f(), u = r.f(), q = std::sqrt(u);
    const V x = norm(std::fabs(n.y) < 0.9f ? cross(n, {0, 1, 0}) : cross(n, {1, 0, 0})), z = cross(n, x);
    return norm(x * (q * std::cos(a)) + z * (q * std::sin(a)) + n * std::sqrt(1 - u));
}

V sunLight(const Scene& sc, V p, V n, bool thin, Rng& r) {
    const Theme& t = sc.sky.t;
    const V s = norm(t.sun + r.ball() * (t.night ? 0.012f : 0.0085f));
    const float c = dot(n, s);
    if (c <= 0 && !thin) return {};
    HitAt h;
    if (trace(sc.world, p + (c > 0 ? n : n * -1) * 0.002f, s, h, true)) return {};
    return t.sunColor * (c > 0 ? (thin ? c * 0.62f : c) : -c * 0.52f);
}
V lampLight(const Scene& sc, V p, V n, bool thin, Rng& r) {
    if (sc.lamps.empty()) return {};
    const Lamp& l = sc.lamps[r.next() % sc.lamps.size()];
    const V to = l.at + r.ball() * 0.12f - p;
    const float d2 = dot(to, to), far = std::sqrt(d2);
    const V d = to * (1 / far);
    float c = dot(n, d);
    if (thin) c = std::fabs(c) * 0.55f;
    if (c <= 0) return {};
    HitAt h; h.t = far - 0.25f;
    if (trace(sc.world, p + n * 0.002f, d, h, true)) return {};
    return l.color * (c * static_cast<float>(sc.lamps.size()) / std::max(d2, 0.05f));
}

V fly(const Scene& sc, V o, V d, Rng& r, float* kind) {
    V through{1, 1, 1}, sum;
    const Theme& t = sc.sky.t;
    for (int bounce = 0; bounce < 5; ++bounce) {
        HitAt h;
        const bool hit = trace(sc.world, o, d, h, false);
        const float water = d.y < 0 ? (kLake - o.y) / d.y : 1e30f;
        const V eye = o;
        if (water > 1e-3f && water < h.t && (!hit || water < h.t)) {
            const V p = o + d * water;
            if (p.z < kEdge) {
                if (bounce == 0 && kind) *kind = 1;
                V n = waterNormal(p);
                if (dot(n, d) > -0.01f) n = norm(n - d * (dot(n, d) + 0.02f));
                const float c = -dot(n, d), f = 0.02f + 0.98f * std::pow(1 - c, 5.0f);
                const V body = sc.ambient * V{0.030f, 0.062f, 0.058f} + t.sunColor * V{0.0018f, 0.0048f, 0.0042f};
                V refl = d + n * (2 * c);
                if (refl.y < 0.004f) { refl.y = 0.004f; refl = norm(refl); }
                // Haze only for what is seen directly.
                if (bounce == 0) { const V one = haze(t, {1, 1, 1}, d, water, eye.y), zero = haze(t, {}, d, water, eye.y); sum = sum + zero; through = through * (one - zero); }
                sum = sum + through * body * (1 - f);
                through = through * f;
                o = p + V{0, 0.003f, 0}; d = refl;
                if (std::max(through.x, through.y) < 0.02f) break;
                continue;
            }
        }
        if (!hit) {
            if (bounce == 0 && kind) *kind = 0;
            V c = sc.sky.look(d);
            const float s = dot(d, t.sun);
            if (!t.night && s > 0.99985f && d.y > 0) c = c + t.sunColor * (bounce == 0 ? 3.0f : 1.5f);
            sum = sum + through * V{std::min(c.x, 60.0f), std::min(c.y, 60.0f), std::min(c.z, 60.0f)};
            break;
        }
        if (bounce == 0 && kind) *kind = 0.5f;
        const V p = o + d * h.t;
        const Surface s = surfaceAt(sc, h, p, d);
        { const V one = haze(t, {1, 1, 1}, d, h.t, eye.y), zero = haze(t, {}, d, h.t, eye.y); sum = sum + through * zero; through = through * (one - zero); }
        sum = sum + through * s.glow * (bounce == 0 ? 1.0f : 0.25f);
        if (s.shine > 0) {
            const float c = std::max(0.0f, -dot(s.n, d)), f = s.shine + (1 - s.shine) * std::pow(1 - c, 5.0f) * (1 - s.rough * 1.6f);
            if (r.f() < f) {
                const V m = norm(s.n + r.ball() * s.rough);
                V to = d - m * (2 * dot(d, m));
                if (dot(to, s.n) < 0.002f) to = norm(to + s.n * (0.004f - dot(to, s.n)));
                o = p + s.n * 0.002f; d = norm(to);
                continue;
            }
        }
        const V light = sunLight(sc, p, s.n, s.thin, r) + lampLight(sc, p, s.n, s.thin, r);
        sum = sum + through * s.color * light * (1 / kPi) * 1.35f;
        through = through * s.color;
        if (bounce >= 2) { const float keep = clampf(std::max(through.x, std::max(through.y, through.z)) * 1.6f, 0.05f, 1); if (r.f() > keep) break; through = through * (1 / keep); }
        V n = s.n;
        if (s.thin && r.f() < 0.40f) n = n * -1;
        o = p + n * 0.002f; d = hemisphere(n, r);
    }
    return sum;
}

int main(int argc, char** argv) {
    const std::string name = argc > 1 ? argv[1] : "clear";
    const int samples = argc > 2 ? std::atoi(argv[2]) : 16;
    const char* outName = argc > 3 ? argv[3] : "out.raw";
    const float scale = argc > 4 ? static_cast<float>(std::atof(argv[4])) : 1.0f;
    Scene sc;
    sc.sky.t = themeOf(name);
    if (!std::getenv("NOSKY")) sc.sky.build(); else { sc.sky.front.assign(2560 * 460, sc.sky.t.horizon); sc.sky.round.assign(512 * 192, sc.sky.t.horizon); }
    for (int i = 0; i < 4000; ++i) { static Rng r(5); sc.ambient = sc.ambient + sc.sky.look(hemisphere({0, 1, 0}, r)) * (1 / 4000.0f); }
    std::fprintf(stderr, "sky ready\n");
    if (std::getenv("SKYONLY")) { FILE* f = std::fopen(outName, "wb"); const int32_t size[2] = {Sky::W, Sky::H}; std::fwrite(size, 4, 2, f); for (int y = Sky::H - 1; y >= 0; --y) for (int x = 0; x < Sky::W; ++x) { const V c = sc.sky.front[static_cast<size_t>(y * Sky::W + x)] * sc.sky.t.exposure; const float p[4] = {c.x, c.y, c.z, 0}; std::fwrite(p, 4, 4, f); } std::fclose(f); return 0; }
    World& w = sc.world;

    // Trees, a few of each kind, seen again and again with other turns and sizes.
    vector<Shape*> woods, pinks, violets, palms, grass, reeds, pads, blooms;
    for (int i = 0; i < 6; ++i) { woods.push_back(w.make()); growTree(*woods.back(), 11 + i, {11, 0.62f + 0.05f * i, 0.42f, 0.34f, 4, 52000, 0.26f, 1.05f, i % 2 ? rgb(0x4E6E2E) : rgb(0x3C5E2C), {}, 0, i % 3 == 0}); }
    for (int i = 0; i < 2; ++i) { pinks.push_back(w.make()); growTree(*pinks.back(), 40 + i, {8, 0.80f, 0.30f, 0.30f, 4, 60000, 0.17f, 0.80f, rgb(0x5C7434), rgb(0xE48AAE), 0.92f, true}); }
    for (int i = 0; i < 2; ++i) { violets.push_back(w.make()); growTree(*violets.back(), 60 + i, {8.6f, 0.76f, 0.30f, 0.32f, 4, 60000, 0.17f, 0.85f, rgb(0x56703A), rgb(0x9A86D4), 0.90f, true}); }
    for (int i = 0; i < 4; ++i) { palms.push_back(w.make()); growPalm(*palms.back(), 80 + i); }
    for (int i = 0; i < 3; ++i) { grass.push_back(w.make()); growGrass(*grass.back(), 90 + i, 0.42f, 1.5f, 1100, rgb(0x6C8038)); }
    for (int i = 0; i < 3; ++i) { reeds.push_back(w.make()); growGrass(*reeds.back(), 95 + i, 1.7f, 1.4f, 420, rgb(0x7C8A44)); }
    for (int i = 0; i < 5; ++i) { pads.push_back(w.make()); lotusLeaf(*pads.back(), 100 + i); }
    for (int i = 0; i < 4; ++i) { blooms.push_back(w.make()); lotusFlower(*blooms.back(), 110 + i); }
    // Close trees have many small flowers.
    Shape* nearPink = w.make(); growTree(*nearPink, 47, {6.2f, 0.86f, 0.24f, 0.30f, 5, 420000, 0.062f, 0.42f, rgb(0x64803A), rgb(0xE894B4), 0.95f, true});
    Shape* nearViolet = w.make(); growTree(*nearViolet, 63, {6.6f, 0.84f, 0.25f, 0.30f, 5, 420000, 0.062f, 0.44f, rgb(0x64803A), rgb(0x9C88D8), 0.93f, true});

    Shape* temp = w.make(); temple(*temp);
    const V templeAt{22.5f, 1.2f, -110};
    w.put(temp, templeAt, 0.92f, -0.13f);

    // The land behind the lake.
    Shape* land = w.make(); land->mat = kGround;
    const auto field = [](Shape& s, float x0, float x1, float z0, float z1, int nx, int nz, const std::function<float(float, float)>& f) {
        const auto at = [&](int i, int k) { const float x = mixf(x0, x1, static_cast<float>(i) / static_cast<float>(nx)), z = mixf(z0, z1, static_cast<float>(k) / static_cast<float>(nz)); return V{x, f(x, z), z}; };
        const float dx = (x1 - x0) / static_cast<float>(nx), dz = (z1 - z0) / static_cast<float>(nz);
        const auto n = [&](V p) { return norm(V{f(p.x - dx, p.z) - f(p.x + dx, p.z), 2 * std::fabs(dx), 0} + V{0, 2 * std::fabs(dz), f(p.x, p.z - dz) - f(p.x, p.z + dz)}); };
        for (int k = 0; k < nz; ++k) for (int i = 0; i < nx; ++i) { const V a = at(i, k), b = at(i + 1, k), c = at(i + 1, k + 1), d = at(i, k + 1); s.quad(a, b, c, d, n(a), n(b), n(c), n(d)); }
    };
    field(*land, -260, 260, -45, -300, 420, 220, shore);
    w.put(land, {});
    Shape* hill = w.make(); hill->mat = kHill;
    field(*hill, -900, 900, -190, -1100, 700, 380, hills);
    w.put(hill, {});

    Rng r(3);
    const auto inTemple = [&](float x, float z, float more) { const float a = std::fabs(x - templeAt.x), b = z - templeAt.z; return a < 34 + more && b < 14 + more && b > -30; };
    const auto onWay = [&](float x, float z) { return std::fabs(x - templeAt.x + (z - templeAt.z) * 0.13f) < 7 && z > templeAt.z; };
    for (int i = 0; i < 2600; ++i) {
        const float z = -62 - 230 * std::pow(r.f(), 1.4f), x = r.in(-1, 1) * (60 - z * 0.95f);
        const float y = shore(x, z);
        if (y < kLake + 0.5f || inTemple(x, z, 4) || onWay(x, z)) continue;
        if (z > templeAt.z + 8 && std::fabs(x - templeAt.x) < 38 && r.f() < 0.93f) continue;  // a view of the temple
        const float k = r.f();
        const float turn = r.f() * 6.283f;
        const V tint{r.in(0.8f, 1.15f), r.in(0.85f, 1.1f), r.in(0.8f, 1.1f)};
        if (k < 0.13f) w.put(palms[r.next() % palms.size()], {x, y, z}, r.in(0.8f, 1.25f), turn, tint);
        else if (k < 0.20f && z > -100) w.put(pinks[r.next() % 2], {x, y, z}, r.in(0.75f, 1.2f), turn);
        else if (k < 0.26f && z > -100) w.put(violets[r.next() % 2], {x, y, z}, r.in(0.75f, 1.2f), turn);
        else w.put(woods[r.next() % woods.size()], {x, y, z}, r.in(0.65f, 1.35f) * (z < -150 ? 1.4f : 1), turn, tint);
    }
    // Chosen ones at the water.
    for (const auto& p : vector<std::pair<float, float>>{{-13, -68}, {-16.5f, -71}, {-24, -76}, {-20, -66.5f}, {-31, -74}, {1.5f, -70}}) w.put(palms[r.next() % 4], {p.first, shore(p.first, p.second) - 0.1f, p.second}, r.in(0.9f, 1.25f), r.f() * 6);
    for (const auto& p : vector<std::pair<float, float>>{{-9, -70}, {49, -74}, {-27.5f, -71}}) w.put(pinks[r.next() % 2], {p.first, shore(p.first, p.second), p.second}, r.in(0.9f, 1.15f), r.f() * 6);
    for (const auto& p : vector<std::pair<float, float>>{{5.5f, -75}, {55, -78}, {-36, -77}}) w.put(violets[r.next() % 2], {p.first, shore(p.first, p.second), p.second}, r.in(0.9f, 1.15f), r.f() * 6);
    for (int i = 0; i < 9000; ++i) {
        const float z = r.in(-54, -95), x = r.in(-1, 1) * (20 - z * 0.95f), y = shore(x, z);
        if (y < kLake - 0.12f || inTemple(x, z, 0) || (onWay(x, z) && z < -62)) continue;
        if (y < kLake + 0.35f) { if (r.f() < 0.04f + 0.4f * smooth(0.55f, 0.65f, noise({x * 0.09f, 8, z * 0.09f}))) w.put(reeds[r.next() % 3], {x, y, z}, r.in(0.4f, 0.8f), r.f() * 6); }
        else w.put(grass[r.next() % 3], {x, y, z}, r.in(0.8f, 2.0f), r.f() * 6);
    }
    // Lotus in groups.
    for (int g = 0; g < 30; ++g) {
        const float z = -11 - 40 * std::pow(r.f(), 1.3f), x = r.in(-1, 1) * (3.0f - z * 0.80f);
        const int many = 10 + static_cast<int>(r.next() % 34);
        const float room = r.in(0.9f, 3.0f);
        for (int i = 0; i < many; ++i) {
            const float a = r.f() * 6.283f, q = room * std::sqrt(r.f());
            const V at{x + std::cos(a) * q * 1.6f, kLake, z + std::sin(a) * q};
            if (at.z > -9.4f) continue;
            if (r.f() < 0.16f) w.put(blooms[r.next() % 4], at, r.in(1.2f, 1.9f), a);
            else w.put(pads[r.next() % 5], at, r.in(0.7f, 1.7f), r.f() * 6, V{r.in(0.75f, 1.2f), r.in(0.85f, 1.1f), 0.9f});
        }
    }

    // The terrace.
    Shape* floor = w.make(); floor->mat = kFloor;
    floor->quad({-14, 0, 14}, {14, 0, 14}, {14, 0, kEdge}, {-14, 0, kEdge});
    floor->mat = kStone; floor->color = {1, 1, 1};
    floor->box({0, -0.10f, kEdge - 0.05f}, {28, 0.20f, 0.26f}); floor->box({0, -0.75f, kEdge - 0.02f}, {28, 1.2f, 0.12f});
    floor->box({0, -0.36f, kEdge - 0.45f}, {3.2f, 0.18f, 0.8f}); floor->box({0, -0.68f, kEdge - 0.95f}, {3.2f, 0.18f, 0.8f}); floor->box({0, -1.0f, kEdge - 1.45f}, {3.2f, 0.18f, 0.8f});
    w.put(floor, {});
    Shape* rail = w.make(); nagaRail(*rail, -3.5f, -14); nagaRail(*rail, 3.5f, 14); w.put(rail, {});
    Shape* lamp = w.make(); lantern(*lamp, sc.sky.t.night);
    const V lampsAt[] = {{-5.1f, 0, -6.7f}, {5.1f, 0, -6.7f}, {-7.4f, 0, -7.0f}, {7.4f, 0, -7.0f}};
    for (const V& p : lampsAt) w.put(lamp, p, 1.0f);
    // Low stone beds with a flower tree.
    Shape* bed = w.make(); bed->color = {1, 1, 1};
    bed->mat = kStone; bed->box({0, 0.20f, 0}, {2.5f, 0.40f, 2.5f}, 0.98f, 0.98f); bed->box({0, 0.44f, 0}, {2.66f, 0.09f, 2.66f});
    bed->mat = kGround; bed->box({0, 0.45f, 0}, {2.3f, 0.10f, 2.3f});
    for (const float x : {-8.3f, 8.5f}) { const float z = x < 0 ? -5.0f : -5.2f; w.put(bed, {x, 0, z}); for (int i = 0; i < 5; ++i) w.put(grass[i % 3], {x + r.in(-0.4f, 0.4f), 0.48f, z + r.in(-0.4f, 0.4f)}, 0.55f, r.f() * 6); }
    w.put(nearPink, {8.5f, 0.45f, -5.2f}, 0.92f, 0.4f);
    w.put(nearViolet, {-8.3f, 0.45f, -5.0f}, 0.92f, 1.9f);
    // Fallen flowers.
    Shape* fallen = w.make(); fallen->mat = kPetal;
    for (int i = 0; i < 5200; ++i) {
        const bool right = r.f() < 0.55f;
        const float q = 6.5f * std::sqrt(r.f()) * r.in(0.3f, 1), a = r.f() * 6.283f;
        const V at{(right ? 7.2f : -7.2f) + std::cos(a) * q, 0.006f + 0.01f * r.f(), -4.6f + std::sin(a) * q};
        if (at.z < kEdge + 0.2f || at.z > 3 || std::fabs(at.x) > 13.5f) continue;
        const V d = V{r.in(-1, 1), 0, r.in(-1, 1)}; const V l = norm(d) * r.in(0.016f, 0.028f), s2 = norm(cross(l, {0, 1, 0})) * 0.011f;
        fallen->color = right ? mix(rgb(0xF08AB4), rgb(0xF8D0E0), r.f()) : mix(rgb(0x8A70E0), rgb(0xC4B4F4), r.f());
        fallen->quad(at - l, at + s2 + V{0, 0.004f, 0}, at + l + V{0, r.f() * 0.008f, 0}, at - s2 + V{0, 0.004f, 0});
    }
    w.put(fallen, {});

    if (sc.sky.t.night) {
        for (const V& p : lampsAt) sc.lamps.push_back({p + V{0, 1.42f, 0}, V{1.5f, 0.78f, 0.30f}});
        // Lights at the feet of the towers.
        const auto on = [&](V p) { Thing g{temp, templeAt, 0.92f, std::cos(-0.13f), std::sin(-0.13f)}; return World::out(g, p); };
        for (const V p : {V{-28, 4, 19}, V{-14, 4, 20}, V{14, 4, 20}, V{28, 4, 19}, V{-5, 4, 22}, V{5, 4, 22}}) sc.lamps.push_back({on(p), V{60, 32, 12}});
        for (const V p : {V{-7, 12.5f, 6}, V{7, 12.5f, 6}, V{0, 17, 2}, V{-16, 13, 6}, V{16, 13, 6}}) sc.lamps.push_back({on(p), V{46, 25, 10}});
    }
    w.finish();
    size_t triangles = 0; for (const Shape* s : w.shapes) triangles += s->t.size();
    std::fprintf(stderr, "%zu things, %zu triangles\n", w.things.size(), triangles);

    // The camera of the home screen, wider than any phone.
    const int width = static_cast<int>(2560 * scale), height = static_cast<int>(840 * scale);
    constexpr float kWideX = 0.945f;
    const float highY = kWideX * static_cast<float>(height) / static_cast<float>(width);
    const V eye{0, 1.10f, 4.6f}, forward = norm(V{0, 1.02f, 0} - eye), right{1, 0, 0}, up = cross(right, forward);
    vector<float> pixels(static_cast<size_t>(width * height) * 4);
    int done = 0;
    #pragma omp parallel for schedule(dynamic, 2)
    for (int y = 0; y < height; ++y) {
        Rng q(static_cast<uint64_t>(y) * 7919 + 13);
        for (int x = 0; x < width; ++x) {
            V sum; float kinds = 0;
            for (int s = 0; s < samples; ++s) {
                const float u = (static_cast<float>(x) + q.f()) / static_cast<float>(width) * 2 - 1, v = 1 - (static_cast<float>(y) + q.f()) / static_cast<float>(height) * 2;
                float kind = 0.5f;
                V c = fly(sc, eye, norm(forward + right * (u * kWideX) + up * (v * highY)), q, &kind);
                const float most = std::max(c.x, std::max(c.y, c.z)), limit = 14.0f * (sc.sky.t.night ? 0.25f : 1);
                if (most > limit) c = c * (limit / most);
                sum = sum + c; kinds += kind;
            }
            float* p = &pixels[static_cast<size_t>(y * width + x) * 4];
            const float k = sc.sky.t.exposure / static_cast<float>(samples);
            p[0] = sum.x * k; p[1] = sum.y * k; p[2] = sum.z * k; p[3] = kinds / static_cast<float>(samples);
        }
        #pragma omp critical
        if (++done % 60 == 0) std::fprintf(stderr, "%d/%d\n", done, height);
    }
    FILE* f = std::fopen(outName, "wb");
    const int32_t size[2] = {width, height};
    std::fwrite(size, 4, 2, f); std::fwrite(pixels.data(), 4, pixels.size(), f); std::fclose(f);
}
