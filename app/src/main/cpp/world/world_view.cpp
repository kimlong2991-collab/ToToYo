#include "world/world_view.h"

#include <algorithm>
#include <cmath>

#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kNear = 115.0f;     // full models up to here
constexpr float kInkedNear = 42.0f; // outlines up to here
constexpr int kMapPixels = 512;

void groundTriangle(MeshBuilder& b, const WorldMap& world, Vec3 p0, Vec3 p1, Vec3 p2) {
    const Vec3 middle = (p0 + p1 + p2) * (1.0f / 3.0f);
    b.paint(world.groundColor(middle.x, middle.z));
    b.quad(p0, p1, p2, p2);
}

// A tuft of flat blades, cheap enough for thousands.
void grassTuft(MeshBuilder& b, const Decoration& d) {
    b.place(Mat4::translation(d.place) * Mat4::rotationY(d.turn));
    constexpr int kBlades = 5;
    for (int i = 0; i < kBlades; ++i) {
        const float a = static_cast<float>(i) * 6.2831853f / kBlades;
        const Vec3 out{std::cos(a), 0.0f, std::sin(a)};
        const Vec3 side{-out.z * d.size * 0.13f, 0.0f, out.x * d.size * 0.13f};
        const Vec3 root = out * (d.size * 0.12f);
        const float tall = d.size * (0.65f + 0.45f * props::chance(d.seed * 7 + i));
        const Vec3 tip = out * (d.size * 0.42f) + Vec3{0.0f, tall, 0.0f};
        b.paint(mix(rgb(0x55AE42), rgb(0xA2E468), props::chance(d.seed * 3 + i)), 0.6f);
        b.quad(root - side, root + side, tip, tip);
        b.quad(root + side, root - side, tip, tip);
    }
    b.place(Mat4::identity());
}

}  // namespace

void WorldView::buildPiece(const WorldMap& world, int column, int row) {
    Piece& piece = pieces_[static_cast<std::size_t>(row * kPieces + column)];
    const float x0 = static_cast<float>(column) * kPieceSize - WorldMap::kHalfSize;
    const float z0 = static_cast<float>(row) * kPieceSize - WorldMap::kHalfSize;
    const float x1 = x0 + kPieceSize;
    const float z1 = z0 + kPieceSize;

    float lowest = 1e9f;
    float highest = -1e9f;
    const auto corner = [&](int c, int r) {
        const int gridColumn = column * kCellsPerPiece + c;
        const int gridRow = row * kCellsPerPiece + r;
        return Vec3{static_cast<float>(gridColumn) * WorldMap::kCell - WorldMap::kHalfSize,
                    world.cornerHeight(gridColumn, gridRow),
                    static_cast<float>(gridRow) * WorldMap::kCell - WorldMap::kHalfSize};
    };
    for (int r = 0; r <= kCellsPerPiece; ++r) {
        for (int c = 0; c <= kCellsPerPiece; ++c) {
            lowest = std::min(lowest, corner(c, r).y);
            highest = std::max(highest, corner(c, r).y);
        }
    }
    const auto inside = [&](float x, float z) { return x >= x0 && x < x1 && z >= z0 && z < z1; };
    const bool underWater = highest < -0.4f;
    if (!underWater) {
        for (const int step : {1, 4}) {
            MeshBuilder b;
            for (int r = 0; r < kCellsPerPiece; r += step) {
                for (int c = 0; c < kCellsPerPiece; c += step) {
                    const Vec3 nw = corner(c, r);
                    const Vec3 ne = corner(c + step, r);
                    const Vec3 sw = corner(c, r + step);
                    const Vec3 se = corner(c + step, r + step);
                    if (std::max({nw.y, ne.y, sw.y, se.y}) < -0.4f) {
                        continue;
                    }
                    groundTriangle(b, world, nw, se, ne);
                    groundTriangle(b, world, nw, sw, se);
                }
            }
            // Short curtains around the edge hide gaps next to pieces with other detail.
            const float drop = step == 1 ? 1.5f : 5.0f;
            for (int i = 0; i < kCellsPerPiece; i += step) {
                const auto curtain = [&](Vec3 a, Vec3 c) {
                    b.paint(world.groundColor((a.x + c.x) * 0.5f, (a.z + c.z) * 0.5f));
                    const Vec3 down{0.0f, -drop, 0.0f};
                    b.quad(a, a + down, c + down, c);
                };
                curtain(corner(i + step, 0), corner(i, 0));
                curtain(corner(i, kCellsPerPiece), corner(i + step, kCellsPerPiece));
                curtain(corner(0, i), corner(0, i + step));
                curtain(corner(kCellsPerPiece, i + step), corner(kCellsPerPiece, i));
            }
            for (const Decoration& d : world.decorations()) {
                if (step == 1 && d.kind == Decoration::Kind::kGrass && inside(d.place.x, d.place.z)) {
                    grassTuft(b, d);
                }
            }
            (step == 1 ? piece.ground : piece.groundFar).upload(b);
        }
    }

    MeshBuilder things;
    MeshBuilder simple;
    for (const Block& block : world.blocks()) {
        const Vec3 middle = (block.low + block.high) * 0.5f;
        if (!inside(middle.x, middle.z)) {
            continue;
        }
        const Vec3 size = block.high - block.low;
        things.paint(block.color);
        things.box(middle, size);
        // Big single blocks such as containers stay visible from far away.
        if (size.x * size.y * size.z > 22.0f && size.y > 1.0f) {
            simple.paint(block.color);
            simple.box(middle, size);
        }
        highest = std::max(highest, block.high.y);
        lowest = std::min(lowest, block.low.y);
    }
    for (const Building& building : world.buildings()) {
        const Vec3 middle = (building.low + building.high) * 0.5f;
        if (!inside(middle.x, middle.z)) {
            continue;
        }
        const Vec3 size = building.high - building.low;
        simple.paint(building.wall);
        simple.box(middle, size);
        simple.paint(building.roof);
        simple.box({middle.x, building.high.y + 0.15f, middle.z}, {size.x + 0.7f, 0.5f, size.z + 0.7f});
    }
    for (const Decoration& d : world.decorations()) {
        if (!inside(d.place.x, d.place.z)) {
            continue;
        }
        const Mat4 at = Mat4::translation(d.place) * Mat4::rotationY(d.turn);
        const auto crown = [&](Color color, float height, float radius) {
            simple.place(Mat4::translation(d.place));
            simple.paint(color);
            simple.ball({0.0f, height, 0.0f}, {radius, radius * 0.8f, radius}, 5, 3, false);
            simple.place(Mat4::identity());
        };
        highest = std::max(highest, d.place.y + d.size * 1.1f);
        switch (d.kind) {
            case Decoration::Kind::kPine:
                props::pine(things, at, d.size);
                simple.place(at);
                simple.paint(rgb(0x3B9A66));
                simple.cylinder({0.0f, d.size * 0.16f, 0.0f}, d.size * 0.86f, d.size * 0.22f, 0.0f, 5,
                                false);
                simple.place(Mat4::identity());
                break;
            case Decoration::Kind::kPalm:
                props::palm(things, at, d.size, d.size * 0.12f);
                crown(rgb(0x3FAE55), d.size * 0.98f, d.size * 0.30f);
                break;
            case Decoration::Kind::kRoundTree:
                props::roundTree(things, at, d.size, rgb(0x57B34A), d.seed);
                crown(rgb(0x5DB850), d.size * 0.68f, d.size * 0.34f);
                break;
            case Decoration::Kind::kBlossom:
                props::roundTree(things, at, d.size, rgb(0xFF9FC8), d.seed);
                crown(rgb(0xFFA9CF), d.size * 0.68f, d.size * 0.34f);
                break;
            case Decoration::Kind::kRock:
                props::rock(things, at, {d.size, d.size, d.size}, rgb(0x9C98B4), d.seed);
                if (d.size > 1.3f) {
                    crown(rgb(0x9C98B4), 0.0f, d.size);
                }
                break;
            case Decoration::Kind::kBush:
                things.place(at);
                things.paint(rgb(0x4FA548), 0.1f);
                things.ball({0.0f, d.size * 0.35f, 0.0f}, {d.size, d.size * 0.75f, d.size * 0.9f}, 7,
                            4, false);
                break;
            case Decoration::Kind::kGrass:
                break;  // part of the ground, because it has no outline
            case Decoration::Kind::kLighthouse:
                props::lighthouse(things, at, 1.0f);
                props::lighthouse(simple, at, 1.0f);
                highest = std::max(highest, d.place.y + 30.0f);
                simple.place(Mat4::identity());
                break;
            case Decoration::Kind::kMast:
                props::mast(things, at);
                props::mast(simple, at);
                highest = std::max(highest, d.place.y + 32.0f);
                simple.place(Mat4::identity());
                break;
        }
        things.place(Mat4::identity());
    }
    piece.things.upload(things);
    piece.thingsFar.upload(simple);
    piece.center = {(x0 + x1) * 0.5f, (lowest + highest) * 0.5f, (z0 + z1) * 0.5f};
    // A little more than the corner, because trees and roofs reach over the edge.
    piece.radius = length({kPieceSize * 0.5f, (highest - lowest) * 0.5f, kPieceSize * 0.5f}) + 5.0f;
}

void WorldView::buildMapPicture(const WorldMap& world) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(kMapPixels * kMapPixels * 3));
    constexpr float kMeters = WorldMap::kHalfSize * 2.0f / kMapPixels;
    const Vec3 sun = normalize({-1.0f, 1.4f, -1.0f});
    for (int row = 0; row < kMapPixels; ++row) {
        for (int column = 0; column < kMapPixels; ++column) {
            const float x = (static_cast<float>(column) + 0.5f) * kMeters - WorldMap::kHalfSize;
            const float z = (static_cast<float>(row) + 0.5f) * kMeters - WorldMap::kHalfSize;
            const float height = world.groundAt(x, z);
            Color color = world.groundColor(x, z);
            if (height < 0.0f) {
                color = mix(rgb(0x4FA8EC), rgb(0x1C62B8), std::min(1.0f, -height * 0.12f));
            } else {
                color = mix(rgb(0x14304A), color, 0.62f + 0.38f * dot(world.groundNormalAt(x, z), sun));
            }
            uint8_t* pixel = &pixels[static_cast<std::size_t>((row * kMapPixels + column) * 3)];
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
        }
    }
    const auto fill = [&](Vec3 low, Vec3 high, Color color) {
        const auto pixel = [](float at) {
            return std::clamp(static_cast<int>((at + WorldMap::kHalfSize) / kMeters), 0, kMapPixels - 1);
        };
        for (int row = pixel(low.z); row <= pixel(high.z); ++row) {
            for (int column = pixel(low.x); column <= pixel(high.x); ++column) {
                uint8_t* p = &pixels[static_cast<std::size_t>((row * kMapPixels + column) * 3)];
                p[0] = color.r;
                p[1] = color.g;
                p[2] = color.b;
            }
        }
    };
    for (const Block& block : world.blocks()) {
        const Vec3 size = block.high - block.low;
        if (size.x * size.z > 3.5f && block.high.y > 0.0f) {
            fill(block.low, block.high, block.color);
        }
    }
    for (const Building& building : world.buildings()) {
        fill(building.low, building.high, building.roof);
    }
    glGenTextures(1, &mapPicture_);
    glBindTexture(GL_TEXTURE_2D, mapPicture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, kMapPixels, kMapPixels, 0, GL_RGB, GL_UNSIGNED_BYTE,
                 pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

bool WorldView::buildSome(const WorldMap& world, int pieces) {
    if (next_ == 0) {
        pieces_ = std::vector<Piece>(static_cast<std::size_t>(kPieces * kPieces));
        buildMapPicture(world);
    }
    for (int i = 0; i < pieces && next_ < kPieces * kPieces; ++i, ++next_) {
        buildPiece(world, next_ % kPieces, next_ / kPieces);
    }
    return next_ == kPieces * kPieces;
}

void WorldView::destroy() {
    pieces_.clear();
    next_ = 0;
    glDeleteTextures(1, &mapPicture_);
    mapPicture_ = 0;
}

void WorldView::draw(SceneRenderer& renderer, Vec3 eye) const {
    for (const Piece& piece : pieces_) {
        if (piece.radius <= 0.0f || !renderer.sees(piece.center, piece.radius)) {
            continue;
        }
        const float dx = std::max(0.0f, std::fabs(eye.x - piece.center.x) - kPieceSize * 0.5f);
        const float dz = std::max(0.0f, std::fabs(eye.z - piece.center.z) - kPieceSize * 0.5f);
        const float distance = std::hypot(dx, dz, std::max(0.0f, eye.y - piece.center.y - 20.0f));
        const bool near = distance < kNear;
        renderer.mesh(near ? piece.ground : piece.groundFar, Mat4::identity());
        renderer.mesh(near ? piece.things : piece.thingsFar, Mat4::identity(),
                      distance < kInkedNear ? 0.006f : 0.0f);
    }
}

}  // namespace totoyo
