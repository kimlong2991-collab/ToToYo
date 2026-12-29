#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <utility>
#include <vector>

#include "core/color.h"
#include "core/mat4.h"
#include "core/material.h"

namespace totoyo {

struct MeshVertex {
    Vec3 position;
    int8_t normal[4];   // the fourth value is the Material
    int8_t outline[4];  // direction that the ink outline grows in, or a place in the leaf picture
    Color color;
};

struct Point2 {
    float x = 0.0f;
    float y = 0.0f;
};

// The four quarters of the leaf picture.
enum class LeafKind { kBroad, kBlossom, kNeedles, kPad };

// Builds low-poly models from simple shapes. Every shape uses the current paint and place.
// Places may move, turn, mirror and scale evenly.
class MeshBuilder {
public:
    // glow 0 takes all light from the sun, 1 ignores it. In between softens the shading.
    void paint(Color color, float glow = 0.0f) { color_ = color.withAlpha(glow); }
    // Stays in use until it is changed.
    void material(Material material) { material_ = material; }
    void paintGlowing(Color color) { paint(color, 1.0f); }
    void place(const Mat4& transform) { transform_ = transform; }
    // Round shapes and sheets get this part of their points, for models that are seen from far away.
    void fineness(float part) { fineness_ = part; }

    // taper is the size of the top compared with the bottom.
    void box(Vec3 center, Vec3 size, float taperX = 1.0f, float taperZ = 1.0f);
    // Upright round shape with a radius at the bottom and at the top. Ends are closed.
    void cylinder(Vec3 bottom, float height, float bottomRadius, float topRadius, int sides,
                  bool smooth = true);
    // bend, if given, reshapes the ball: it gets a unit-ball point and returns the new one.
    void ball(Vec3 center, Vec3 radii, int slices, int stacks, bool smooth = true,
              const std::function<Vec3(Vec3)>& bend = {});
    // Round tube through the points. radius is asked for at 0 (start) to 1 (end).
    void tube(const std::vector<Vec3>& points, const std::function<float(float)>& radius,
              int sides);
    // Flat outline in x and y, given thickness in z and centered on z = 0.
    void plate(const std::vector<Point2>& outline, float thickness);
    // One-sided quad, corners in counter-clockwise order.
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d);
    // Smooth ground: a triangle whose corners have their own light and color.
    struct Corner {
        Vec3 position;
        Vec3 normal;
        Color color;
    };
    void corners(const Corner& a, const Corner& b, const Corner& c);
    // Several triangles that share their corners.
    void patch(std::initializer_list<Corner> corners, std::initializer_list<uint32_t> triangles);
    // Free smooth surface: shape and color are asked for with u and v from 0 to 1. It looks towards
    // the side from which u goes right and v goes up. thick > 0 adds a back that far behind it.
    void sheet(const std::function<Vec3(float u, float v)>& shape, const std::function<Color(float u, float v)>& color,
               int slices, int stacks, float thick = 0.0f, float glow = 0.0f);
    // Two-sided picture of a leafy twig. Light treats it as part of a round crown around middle.
    void leafCard(Vec3 center, Vec3 right, Vec3 up, Vec3 middle, LeafKind kind = LeafKind::kBroad);
    // The same picture on a bent sheet of parts x parts quads, seen from both sides. u and v go from -1 to 1.
    void leafSheet(const std::function<Vec3(float u, float v)>& shape, int parts, LeafKind kind);

    const std::vector<MeshVertex>& vertices() const { return vertices_; }
    const std::vector<uint32_t>& indices() const { return indices_; }
    // Everything from now on belongs to this field of the map piece, wherever its triangles are. So a tree is never
    // cut in two. -1: every triangle to the field where it is.
    void field(int number) { fields_.push_back({indices_.size(), number}); }
    const std::vector<std::pair<std::size_t, int>>& fields() const { return fields_; }

private:
    using Surface = std::function<Vec3(float u, float v)>;

    uint32_t add(Vec3 position, Vec3 normal, Vec3 outline);
    void triangle(uint32_t a, uint32_t b, uint32_t c);
    void flatFace(const std::vector<Vec3>& corners, Vec3 middle);
    void surface(const Surface& shape, const std::function<Vec3(float v)>& middle, int slices,
                 int stacks, bool smooth);

    std::vector<MeshVertex> vertices_;
    std::vector<uint32_t> indices_;
    std::vector<std::pair<std::size_t, int>> fields_;
    Mat4 transform_ = Mat4::identity();
    int fine(int wanted, int least) const;

    float fineness_ = 1.0f;
    Color color_{255, 255, 255, 0};
    Material material_ = Material::kPlain;
};

// A model stored on the GPU. All calls need a current OpenGL context.
class Mesh {
public:
    Mesh() = default;
    ~Mesh() { destroy(); }
    Mesh(Mesh&& other) noexcept { *this = std::move(other); }
    Mesh& operator=(Mesh&& other) noexcept;

    void upload(const MeshBuilder& builder);
    // Sorts the triangles into squares x squares fields of a map piece, so that only the ones in
    // view have to be drawn.
    void upload(const MeshBuilder& builder, Vec3 corner, float size, int squares);
    void destroy();
    void draw() const;
    void draw(GLsizei first, GLsizei count) const;
    int triangleCount() const { return indexCount_ / 3; }
    // A field of a map piece: a part of the triangles and the box around it.
    struct Part {
        GLsizei first = 0;
        GLsizei count = 0;
        bool leaves = false;
        Vec3 low;
        Vec3 high;
        // The square of the field on the ground.
        float x0 = 0.0f, z0 = 0.0f, size = 0.0f;
        float distance(Vec3 eye) const;
    };
    const std::vector<Part>& parts() const { return parts_; }
    // Leaves have holes. Everything else is drawn with faster shaders.
    bool hasLeaves() const { return hasLeaves_; }

private:
    void send(const MeshBuilder& builder, const std::vector<uint32_t>& indices);

    std::vector<Part> parts_;
    GLuint vertexArray_ = 0;
    GLuint vertexBuffer_ = 0;
    GLuint indexBuffer_ = 0;
    GLsizei indexCount_ = 0;
    bool hasLeaves_ = false;
};

}  // namespace totoyo
