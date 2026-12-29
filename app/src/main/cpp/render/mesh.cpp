#include "render/mesh.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;

void pack(Vec3 direction, int8_t (&out)[4]) {
    out[0] = static_cast<int8_t>(std::lround(direction.x * 127.0f));
    out[1] = static_cast<int8_t>(std::lround(direction.y * 127.0f));
    out[2] = static_cast<int8_t>(std::lround(direction.z * 127.0f));
    out[3] = 0;
}

float turn(Point2 a, Point2 b, Point2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

// Cuts a simple outline into triangles by removing one corner ("ear") at a time.
std::vector<int> triangulate(const std::vector<Point2>& outline) {
    std::vector<int> left(outline.size());
    for (std::size_t i = 0; i < left.size(); ++i) {
        left[i] = static_cast<int>(i);
    }
    const auto point = [&](int i) { return outline[static_cast<std::size_t>(i)]; };
    std::vector<int> result;
    while (left.size() >= 3) {
        bool cut = false;
        for (std::size_t i = 0; i < left.size(); ++i) {
            const int a = left[(i + left.size() - 1) % left.size()];
            const int b = left[i];
            const int c = left[(i + 1) % left.size()];
            if (turn(point(a), point(b), point(c)) <= 0.0f) {
                continue;
            }
            const bool blocked = std::any_of(left.begin(), left.end(), [&](int p) {
                return p != a && p != b && p != c && turn(point(a), point(b), point(p)) >= 0.0f &&
                       turn(point(b), point(c), point(p)) >= 0.0f &&
                       turn(point(c), point(a), point(p)) >= 0.0f;
            });
            if (blocked) {
                continue;
            }
            result.insert(result.end(), {a, b, c});
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(i));
            cut = true;
            break;
        }
        if (!cut) {
            break;  // The outline crosses itself or has no area left.
        }
    }
    return result;
}

}  // namespace

uint32_t MeshBuilder::add(Vec3 position, Vec3 normal, Vec3 outline) {
    MeshVertex vertex{};
    vertex.position = transform_.transformPoint(position);
    pack(normalize(transform_.transformDirection(normal)), vertex.normal);
    vertex.normal[3] = static_cast<int8_t>(material_);
    pack(normalize(transform_.transformDirection(outline)), vertex.outline);
    vertex.color = color_;
    vertices_.push_back(vertex);
    return static_cast<uint32_t>(vertices_.size() - 1);
}

void MeshBuilder::triangle(uint32_t a, uint32_t b, uint32_t c) {
    // A mirrored place turns triangles inside out, so make them face their normal again.
    const Vec3 facing = cross(vertices_[b].position - vertices_[a].position,
                              vertices_[c].position - vertices_[a].position);
    Vec3 normal{};
    for (const uint32_t i : {a, b, c}) {
        const int8_t* n = vertices_[i].normal;
        normal = normal + Vec3{static_cast<float>(n[0]), static_cast<float>(n[1]),
                               static_cast<float>(n[2])};
    }
    if (dot(facing, normal) < 0.0f) {
        std::swap(b, c);
    }
    indices_.insert(indices_.end(), {a, b, c});
}

void MeshBuilder::flatFace(const std::vector<Vec3>& corners, Vec3 middle) {
    Vec3 normal = normalize(cross(corners[1] - corners[0], corners[2] - corners[0]));
    if (dot(normal, corners[0] - middle) < 0.0f) {
        normal = normal * -1.0f;
    }
    std::vector<uint32_t> ids;
    for (const Vec3 corner : corners) {
        ids.push_back(add(corner, normal, corner - middle));
    }
    for (std::size_t i = 2; i < ids.size(); ++i) {
        triangle(ids[0], ids[i - 1], ids[i]);
    }
}

void MeshBuilder::box(Vec3 center, Vec3 size, float taperX, float taperZ) {
    const auto corner = [&](int x, int y, int z) {
        const float narrowX = y > 0 ? taperX : 1.0f;
        const float narrowZ = y > 0 ? taperZ : 1.0f;
        return center + Vec3{static_cast<float>(x) * size.x * 0.5f * narrowX,
                             static_cast<float>(y) * size.y * 0.5f,
                             static_cast<float>(z) * size.z * 0.5f * narrowZ};
    };
    for (const int s : {-1, 1}) {
        flatFace({corner(s, -1, -1), corner(s, 1, -1), corner(s, 1, 1), corner(s, -1, 1)}, center);
        flatFace({corner(-1, s, -1), corner(1, s, -1), corner(1, s, 1), corner(-1, s, 1)}, center);
        flatFace({corner(-1, -1, s), corner(1, -1, s), corner(1, 1, s), corner(-1, 1, s)}, center);
    }
}

void MeshBuilder::surface(const Surface& shape, const std::function<Vec3(float v)>& middle,
                          int slices, int stacks, bool smooth) {
    const auto at = [&](int i, int j) {
        return shape(static_cast<float>(i) / static_cast<float>(slices),
                     static_cast<float>(j) / static_cast<float>(stacks));
    };
    if (!smooth) {
        for (int j = 0; j < stacks; ++j) {
            const Vec3 inside = middle((static_cast<float>(j) + 0.5f) / static_cast<float>(stacks));
            for (int i = 0; i < slices; ++i) {
                const Vec3 a = at(i, j);
                const Vec3 b = at(i + 1, j);
                const Vec3 c = at(i + 1, j + 1);
                const Vec3 d = at(i, j + 1);
                if (length(a - b) > 1e-5f) {
                    flatFace(length(c - d) > 1e-5f ? std::vector<Vec3>{a, b, c, d}
                                                   : std::vector<Vec3>{a, b, c},
                             inside);
                } else if (length(c - d) > 1e-5f) {
                    flatFace({a, c, d}, inside);
                }
            }
        }
        return;
    }
    constexpr float kStep = 0.004f;
    const auto base = static_cast<uint32_t>(vertices_.size());
    for (int j = 0; j <= stacks; ++j) {
        for (int i = 0; i <= slices; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(slices);
            const float v = static_cast<float>(j) / static_cast<float>(stacks);
            const Vec3 position = shape(u, v);
            const Vec3 outward = normalize(position - middle(v));
            const Vec3 alongU = shape(u + kStep, v) - shape(u - kStep, v);
            const Vec3 alongV =
                shape(u, std::min(v + kStep, 1.0f)) - shape(u, std::max(v - kStep, 0.0f));
            // At the poles there is no slope around, so point straight out.
            Vec3 normal = length(alongU) > 1e-5f ? normalize(cross(alongU, alongV), outward)
                                                 : outward;
            if (dot(normal, outward) < 0.0f) {
                normal = normal * -1.0f;
            }
            add(position, normal, normal);
        }
    }
    const auto row = static_cast<uint32_t>(slices + 1);
    for (uint32_t j = 0; j < static_cast<uint32_t>(stacks); ++j) {
        for (uint32_t i = 0; i < static_cast<uint32_t>(slices); ++i) {
            const uint32_t a = base + j * row + i;
            triangle(a, a + 1, a + row + 1);
            triangle(a, a + row + 1, a + row);
        }
    }
}

int MeshBuilder::fine(int wanted, int least) const {
    return std::max(std::min(wanted, least), static_cast<int>(static_cast<float>(wanted) * fineness_ + 0.5f));
}

void MeshBuilder::cylinder(Vec3 bottom, float height, float bottomRadius, float topRadius,
                           int sides, bool smooth) {
    sides = fine(sides, 6);
    const auto shape = [=](float u, float v) {
        const float angle = u * 2.0f * kPi;
        const float r = bottomRadius + (topRadius - bottomRadius) * v;
        return bottom + Vec3{std::cos(angle) * r, height * v, std::sin(angle) * r};
    };
    surface(shape, [=](float v) { return bottom + Vec3{0.0f, height * v, 0.0f}; }, sides, 1,
            smooth);
    const Vec3 middle = bottom + Vec3{0.0f, height * 0.5f, 0.0f};
    for (const float v : {0.0f, 1.0f}) {
        if ((v > 0.5f ? topRadius : bottomRadius) < 1e-4f) {
            continue;
        }
        std::vector<Vec3> cap;
        for (int i = 0; i < sides; ++i) {
            cap.push_back(shape(static_cast<float>(i) / static_cast<float>(sides), v));
        }
        flatFace(cap, middle);
    }
}

void MeshBuilder::ball(Vec3 center, Vec3 radii, int slices, int stacks, bool smooth,
                       const std::function<Vec3(Vec3)>& bend) {
    slices = fine(slices, 6);
    stacks = fine(stacks, 4);
    const auto shape = [&](float u, float v) {
        const float around = u * 2.0f * kPi;
        const float down = v * kPi;
        Vec3 p{std::sin(down) * std::cos(around), std::cos(down), std::sin(down) * std::sin(around)};
        if (bend) {
            p = bend(p);
        }
        return center + Vec3{p.x * radii.x, p.y * radii.y, p.z * radii.z};
    };
    surface(shape, [&](float) { return center; }, slices, stacks, smooth);
}

void MeshBuilder::tube(const std::vector<Vec3>& points, const std::function<float(float)>& radius,
                       int sides) {
    sides = fine(sides, 4);
    const auto spans = static_cast<float>(points.size() - 1);
    const auto spine = [&](float v) {
        const float t = std::clamp(v, 0.0f, 1.0f) * spans;
        const auto i = std::min(static_cast<std::size_t>(t), points.size() - 2);
        return mix(points[i], points[i + 1], t - static_cast<float>(i));
    };
    const auto shape = [&](float u, float v) {
        const Vec3 along = normalize(spine(v + 0.03f) - spine(v - 0.03f));
        const Vec3 side = normalize(
            cross(along, std::fabs(along.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f}));
        const Vec3 up = cross(side, along);
        const float angle = u * 2.0f * kPi;
        return spine(v) + (side * std::cos(angle) + up * std::sin(angle)) * radius(v);
    };
    surface(shape, spine, sides, static_cast<int>(points.size() - 1) * 2, true);
    for (const float v : {0.0f, 1.0f}) {
        if (radius(v) < 1e-4f) {
            continue;
        }
        std::vector<Vec3> cap;
        for (int i = 0; i < sides; ++i) {
            cap.push_back(shape(static_cast<float>(i) / static_cast<float>(sides), v));
        }
        flatFace(cap, spine(0.5f));
    }
}

void MeshBuilder::plate(const std::vector<Point2>& outline, float thickness) {
    std::vector<Point2> points = outline;
    float area = 0.0f;
    Vec3 middle{};
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Point2 a = points[i];
        const Point2 b = points[(i + 1) % points.size()];
        area += a.x * b.y - b.x * a.y;
        middle = middle + Vec3{a.x, a.y, 0.0f} * (1.0f / static_cast<float>(points.size()));
    }
    if (area < 0.0f) {
        std::reverse(points.begin(), points.end());
    }
    const float half = thickness * 0.5f;
    const std::vector<int> triangles = triangulate(points);
    for (const float side : {-1.0f, 1.0f}) {
        const auto base = static_cast<uint32_t>(vertices_.size());
        for (const Point2 p : points) {
            const Vec3 position{p.x, p.y, half * side};
            add(position, {0.0f, 0.0f, side}, position - middle);
        }
        for (std::size_t i = 0; i < triangles.size(); i += 3) {
            triangle(base + static_cast<uint32_t>(triangles[i]),
                     base + static_cast<uint32_t>(triangles[i + 1]),
                     base + static_cast<uint32_t>(triangles[i + 2]));
        }
    }
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Point2 a = points[i];
        const Point2 b = points[(i + 1) % points.size()];
        const Vec3 normal{b.y - a.y, a.x - b.x, 0.0f};
        const auto corner = [&](Point2 p, float z) {
            const Vec3 position{p.x, p.y, z};
            return add(position, normal, position - middle);
        };
        const uint32_t v0 = corner(a, -half);
        const uint32_t v1 = corner(b, -half);
        const uint32_t v2 = corner(b, half);
        const uint32_t v3 = corner(a, half);
        triangle(v0, v1, v2);
        triangle(v0, v2, v3);
    }
}

void MeshBuilder::quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    const Vec3 normal = cross(b - a, c - a);
    const uint32_t v0 = add(a, normal, normal);
    const uint32_t v1 = add(b, normal, normal);
    const uint32_t v2 = add(c, normal, normal);
    const uint32_t v3 = add(d, normal, normal);
    triangle(v0, v1, v2);
    triangle(v0, v2, v3);
}

void MeshBuilder::patch(std::initializer_list<Corner> corners, std::initializer_list<uint32_t> triangles) {
    const Color before = color_;
    const auto first = static_cast<uint32_t>(vertices_.size());
    for (const Corner& corner : corners) {
        color_ = corner.color;
        add(corner.position, corner.normal, corner.normal);
    }
    for (const uint32_t id : triangles) {
        indices_.push_back(first + id);
    }
    color_ = before;
}

void MeshBuilder::corners(const Corner& a, const Corner& b, const Corner& c) {
    uint32_t ids[3];
    int i = 0;
    for (const Corner* corner : {&a, &b, &c}) {
        color_ = corner->color.withAlpha(0.0f);
        ids[i++] = add(corner->position, corner->normal, corner->normal);
    }
    triangle(ids[0], ids[1], ids[2]);
}

void MeshBuilder::sheet(const std::function<Vec3(float u, float v)>& shape, const std::function<Color(float u, float v)>& color,
                        int slices, int stacks, float thick, float glow) {
    slices = fine(slices, 4);
    stacks = fine(stacks, 3);
    constexpr float kStep = 0.004f;
    const auto row = static_cast<uint32_t>(slices + 1);
    for (const float side : {1.0f, -1.0f}) {
        if (side < 0.0f && thick <= 0.0f) {
            return;
        }
        const auto base = static_cast<uint32_t>(vertices_.size());
        for (int j = 0; j <= stacks; ++j) {
            for (int i = 0; i <= slices; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(slices);
                const float v = static_cast<float>(j) / static_cast<float>(stacks);
                const Vec3 alongU = shape(std::min(u + kStep, 1.0f), v) - shape(std::max(u - kStep, 0.0f), v);
                const Vec3 alongV = shape(u, std::min(v + kStep, 1.0f)) - shape(u, std::max(v - kStep, 0.0f));
                const Vec3 normal = normalize(cross(alongU * 100.0f, alongV * 100.0f), {0.0f, 0.0f, 1.0f}) * side;
                color_ = color(u, v).withAlpha(glow);
                add(shape(u, v) + normal * (side < 0.0f ? thick : 0.0f), normal, normal);
            }
        }
        for (uint32_t j = 0; j < static_cast<uint32_t>(stacks); ++j) {
            for (uint32_t i = 0; i < static_cast<uint32_t>(slices); ++i) {
                const uint32_t a = base + j * row + i;
                triangle(a, a + 1, a + row + 1);
                triangle(a, a + row + 1, a + row);
            }
        }
    }
}

namespace {

// A place inside one quarter of the leaf picture, as it is stored in the outline.
void setLeafPlace(MeshVertex& vertex, LeafKind kind, float u, float v) {
    const float column = kind == LeafKind::kBlossom || kind == LeafKind::kPad ? 0.5f : -0.5f;
    const float row = kind == LeafKind::kNeedles || kind == LeafKind::kPad ? 0.5f : -0.5f;
    vertex.outline[0] = static_cast<int8_t>(std::lround((column + u * 0.5f) * 127.0f));
    vertex.outline[1] = static_cast<int8_t>(std::lround((row + v * 0.5f) * 127.0f));
}

}  // namespace

void MeshBuilder::leafCard(Vec3 center, Vec3 right, Vec3 up, Vec3 middle, LeafKind kind) {
    const Material before = material_;
    material_ = Material::kLeaves;
    uint32_t ids[4];
    const float places[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    for (int i = 0; i < 4; ++i) {
        const Vec3 position = center + right * places[i][0] + up * places[i][1];
        ids[i] = add(position, position - middle, {1.0f, 0.0f, 0.0f});
        setLeafPlace(vertices_.back(), kind, places[i][0], places[i][1]);
    }
    indices_.insert(indices_.end(), {ids[0], ids[1], ids[2], ids[0], ids[2], ids[3]});
    indices_.insert(indices_.end(), {ids[0], ids[2], ids[1], ids[0], ids[3], ids[2]});
    material_ = before;
}

void MeshBuilder::leafSheet(const std::function<Vec3(float u, float v)>& shape, int parts, LeafKind kind) {
    const Material before = material_;
    material_ = Material::kLeaves;
    const auto at = [parts](int i) { return static_cast<float>(i) / static_cast<float>(parts) * 2.0f - 1.0f; };
    const auto first = static_cast<uint32_t>(vertices_.size());
    for (int row = 0; row <= parts; ++row) {
        for (int column = 0; column <= parts; ++column) {
            const float u = at(column);
            const float v = at(row);
            const Vec3 across = shape(u + 0.05f, v) - shape(u - 0.05f, v);
            const Vec3 along = shape(u, v + 0.05f) - shape(u, v - 0.05f);
            add(shape(u, v), normalize(cross(across, along), {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
            setLeafPlace(vertices_.back(), kind, u, v);
        }
    }
    const auto id = [&](int column, int row) { return first + static_cast<uint32_t>(row * (parts + 1) + column); };
    for (int row = 0; row < parts; ++row) {
        for (int column = 0; column < parts; ++column) {
            const uint32_t a = id(column, row);
            const uint32_t b = id(column + 1, row);
            const uint32_t c = id(column + 1, row + 1);
            const uint32_t d = id(column, row + 1);
            indices_.insert(indices_.end(), {a, b, c, a, c, d, a, c, b, a, d, c});
        }
    }
    material_ = before;
}

Mesh& Mesh::operator=(Mesh&& other) noexcept {
    std::swap(vertexArray_, other.vertexArray_);
    std::swap(vertexBuffer_, other.vertexBuffer_);
    std::swap(indexBuffer_, other.indexBuffer_);
    std::swap(hasLeaves_, other.hasLeaves_);
    std::swap(indexCount_, other.indexCount_);
    std::swap(parts_, other.parts_);
    return *this;
}

void Mesh::upload(const MeshBuilder& builder) { send(builder, builder.indices()); }

void Mesh::upload(const MeshBuilder& builder, Vec3 corner, float size, int squares) {
    const auto& vertices = builder.vertices();
    const auto& indices = builder.indices();
    // Solid fields first, then the ones with leaves: these need a slower shader.
    const int fields = squares * squares;
    std::vector<std::vector<uint32_t>> sorted(static_cast<std::size_t>(fields * 2));
    std::size_t next = 0;
    int own = -1;
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        for (; next < builder.fields().size() && builder.fields()[next].first <= i; ++next) {
            own = builder.fields()[next].second;
        }
        const MeshVertex& a = vertices[indices[i]];
        const Vec3 middle = (a.position + vertices[indices[i + 1]].position + vertices[indices[i + 2]].position) * (1.0f / 3.0f);
        const auto square = [&](float at) { return std::clamp(static_cast<int>(at / size * static_cast<float>(squares)), 0, squares - 1); };
        const bool leaves = a.normal[3] == static_cast<int8_t>(Material::kLeaves);
        const int field = (own >= 0 && own < fields ? own : square(middle.z - corner.z) * squares + square(middle.x - corner.x)) + (leaves ? fields : 0);
        sorted[static_cast<std::size_t>(field)].insert(sorted[static_cast<std::size_t>(field)].end(),
                                                       {indices[i], indices[i + 1], indices[i + 2]});
    }
    std::vector<uint32_t> all;
    all.reserve(indices.size());
    std::vector<Part> parts;
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        if (sorted[i].empty()) {
            continue;
        }
        Part part;
        part.first = static_cast<GLsizei>(all.size());
        part.count = static_cast<GLsizei>(sorted[i].size());
        part.leaves = static_cast<int>(i) >= fields;
        part.size = size / static_cast<float>(squares);
        const int place = static_cast<int>(i) % fields;
        part.x0 = corner.x + static_cast<float>(place % squares) * part.size;
        part.z0 = corner.z + static_cast<float>(place / squares) * part.size;
        part.low = {1e9f, 1e9f, 1e9f};
        part.high = {-1e9f, -1e9f, -1e9f};
        for (const uint32_t index : sorted[i]) {
            const Vec3 at = vertices[index].position;
            part.low = {std::min(part.low.x, at.x), std::min(part.low.y, at.y), std::min(part.low.z, at.z)};
            part.high = {std::max(part.high.x, at.x), std::max(part.high.y, at.y), std::max(part.high.z, at.z)};
        }
        // Leaves move a little in the wind.
        const float loose = part.leaves ? 0.4f : 0.01f;
        part.low = part.low - Vec3{loose, loose, loose};
        part.high = part.high + Vec3{loose, loose, loose};
        parts.push_back(part);
        all.insert(all.end(), sorted[i].begin(), sorted[i].end());
    }
    send(builder, all);
    parts_ = std::move(parts);
}

float Mesh::Part::distance(Vec3 eye) const {
    return std::hypot(std::max({0.0f, x0 - eye.x, eye.x - x0 - size}), std::max({0.0f, z0 - eye.z, eye.z - z0 - size}));
}

void Mesh::send(const MeshBuilder& builder, const std::vector<uint32_t>& indices) {
    destroy();
    hasLeaves_ = std::any_of(builder.vertices().begin(), builder.vertices().end(), [](const MeshVertex& v) {
        return v.normal[3] == static_cast<int8_t>(Material::kLeaves);
    });
    const auto& vertices = builder.vertices();
    indexCount_ = static_cast<GLsizei>(indices.size());

    glGenVertexArrays(1, &vertexArray_);
    glGenBuffers(1, &vertexBuffer_);
    glGenBuffers(1, &indexBuffer_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(MeshVertex)),
                 vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)), indices.data(),
                 GL_STATIC_DRAW);

    const auto attribute = [](GLuint index, GLint count, GLenum type, GLboolean normalized,
                              std::size_t offset) {
        glEnableVertexAttribArray(index);
        glVertexAttribPointer(index, count, type, normalized, sizeof(MeshVertex),
                              reinterpret_cast<const void*>(offset));
    };
    attribute(0, 3, GL_FLOAT, GL_FALSE, offsetof(MeshVertex, position));
    attribute(1, 4, GL_BYTE, GL_FALSE, offsetof(MeshVertex, normal));
    attribute(2, 4, GL_BYTE, GL_TRUE, offsetof(MeshVertex, outline));
    attribute(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(MeshVertex, color));
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (vertexArray_ != 0) {
        glDeleteBuffers(1, &vertexBuffer_);
        glDeleteBuffers(1, &indexBuffer_);
        glDeleteVertexArrays(1, &vertexArray_);
    }
    vertexArray_ = 0;
    vertexBuffer_ = 0;
    indexBuffer_ = 0;
    indexCount_ = 0;
    parts_.clear();
}

void Mesh::draw() const {
    if (indexCount_ == 0) {
        return;
    }
    glBindVertexArray(vertexArray_);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
}

void Mesh::draw(GLsizei first, GLsizei count) const {
    glBindVertexArray(vertexArray_);
    glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, reinterpret_cast<const void*>(static_cast<std::size_t>(first) * sizeof(uint32_t)));
}

}  // namespace totoyo
