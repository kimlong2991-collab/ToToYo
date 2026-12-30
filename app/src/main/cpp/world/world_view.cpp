#include "world/world_view.h"

#include <algorithm>
#include <cmath>

#include "scenes/khmer.h"
#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr int kMapPixels = 512;

}  // namespace

void WorldView::buildPiece(const WorldMap& world, int column, int row) {
    Piece& piece = pieces_[static_cast<std::size_t>(row * side_ + column)];
    const float x0 = static_cast<float>(column) * kPieceSize - world.halfSize();
    const float z0 = static_cast<float>(row) * kPieceSize - world.halfSize();
    const float x1 = x0 + kPieceSize;
    const float z1 = z0 + kPieceSize;

    float lowest = 1e9f;
    float highest = -1e9f;
    const auto corner = [&](int c, int r) {
        const int gridColumn = column * kCellsPerPiece + c;
        const int gridRow = row * kCellsPerPiece + r;
        return Vec3{static_cast<float>(gridColumn) * WorldMap::kCell - world.halfSize(),
                    world.cornerHeight(gridColumn, gridRow),
                    static_cast<float>(gridRow) * WorldMap::kCell - world.halfSize()};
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
            b.material(Material::kGround);
            // Near ground has corners every 2 meters, so roads and beaches get clean edges.
            const int parts = step == 1 ? kCellsPerPiece * 2 : kCellsPerPiece / step;
            const float size = kPieceSize / static_cast<float>(parts);
            const auto point = [&](int c, int r) {
                const float x = x0 + static_cast<float>(c) * size;
                const float z = z0 + static_cast<float>(r) * size;
                return MeshBuilder::Corner{{x, world.groundAt(x, z), z}, world.smoothNormalAt(x, z),
                                           world.groundColor(x, z)};
            };
            for (int r = 0; r < parts; ++r) {
                for (int c = 0; c < parts; ++c) {
                    const auto nw = point(c, r);
                    const auto ne = point(c + 1, r);
                    const auto sw = point(c, r + 1);
                    const auto se = point(c + 1, r + 1);
                    if (std::max({nw.position.y, ne.position.y, sw.position.y, se.position.y}) < -1.2f) {
                        continue;
                    }
                    b.corners(nw, se, ne);
                    b.corners(nw, sw, se);
                }
            }
            // Short curtains around the edge hide gaps next to pieces with other detail.
            const float drop = step == 1 ? 1.5f : 5.0f;
            for (int i = 0; i < kCellsPerPiece; i += step) {
                const auto curtain = [&](Vec3 a, Vec3 c) {
                    const Vec3 down{0.0f, -drop, 0.0f};
                    // Lit like the ground above, so it cannot be told apart.
                    const Vec3 normal = world.smoothNormalAt((a.x + c.x) * 0.5f, (a.z + c.z) * 0.5f);
                    const Color color = world.groundColor((a.x + c.x) * 0.5f, (a.z + c.z) * 0.5f);
                    b.corners({a, normal, color}, {a + down, normal, color}, {c + down, normal, color});
                    b.corners({a, normal, color}, {c + down, normal, color}, {c, normal, color});
                };
                curtain(corner(i + step, 0), corner(i, 0));
                curtain(corner(i, kCellsPerPiece), corner(i + step, kCellsPerPiece));
                curtain(corner(0, i), corner(0, i + step));
                curtain(corner(kCellsPerPiece, i + step), corner(kCellsPerPiece, i));
            }
            (step == 1 ? piece.ground : piece.groundFar).upload(b, {x0, 0.0f, z0}, kPieceSize, 2);
        }
    }

    MeshBuilder things;
    MeshBuilder simple;
    MeshBuilder trees;
    MeshBuilder treesFar;
    MeshBuilder flowers;  // small, so they lose their detail much earlier
    MeshBuilder flowersFar;
    for (const Block& block : world.blocks()) {
        const Vec3 middle = (block.low + block.high) * 0.5f;
        if (block.hidden || !inside(middle.x, middle.z)) {
            continue;
        }
        const Vec3 size = block.high - block.low;
        things.material(block.material);
        things.paint(block.color);
        things.box(middle, size);
        // Walls and floors hide what is behind them. Small things are not worth the time.
        const float smallest = std::min({size.x, size.y, size.z});
        if (size.x * size.y * size.z / std::max(0.01f, smallest) > 1.2f && block.material != Material::kLeaves) {
            piece.walls.push_back({block.low, block.high});
        }
        // Big single blocks such as containers stay visible from far away.
        float bridge = 0.0f;
        if ((size.x * size.y * size.z > 22.0f && size.y > 1.0f) || (size.x * size.z > 1.5f && world.bridgeAt(middle.x, middle.z, &bridge))) {
            simple.material(block.material);
            simple.paint(block.color);
            simple.box(middle, size);
        }
        highest = std::max(highest, block.high.y);
        lowest = std::min(lowest, block.low.y);
    }
    for (const Block& trim : world.trims()) {
        const Vec3 middle = (trim.low + trim.high) * 0.5f;
        if (inside(middle.x, middle.z)) {
            things.material(trim.material);
            things.paint(trim.color);
            things.box(middle, trim.high - trim.low);
        }
    }
    MeshBuilder glass;
    MeshBuilder splinters;
    glass.material(Material::kPlain);
    splinters.material(Material::kPlain);
    for (std::size_t id = 0; id < world.panes().size(); ++id) {
        const Block& pane = world.panes()[id];
        const Vec3 middle = (pane.low + pane.high) * 0.5f;
        if (!inside(middle.x, middle.z)) {
            continue;
        }
        const Vec3 size = pane.high - pane.low;
        Piece::Pane part;
        part.id = static_cast<uint32_t>(id);
        part.first = static_cast<GLsizei>(glass.indices().size());
        part.firstLeft = static_cast<GLsizei>(splinters.indices().size());
        glass.paint(pane.color, 0.55f);
        glass.box(middle, size);
        // Two slanted streaks of light on both sides.
        const bool alongX = size.x > size.z;
        const float wide = std::max(size.x, size.z);
        glass.paintGlowing(rgb(0xFFFFFF));
        for (const float side : {-1.0f, 1.0f}) {
            for (const auto& [from, thick] : {std::pair{0.12f, 0.16f}, std::pair{0.36f, 0.06f}}) {
                const auto at = [&](float u, float v) {
                    const float along = (u - 0.5f) * wide;
                    const float off = 0.020f * side;
                    return middle + (alongX ? Vec3{along, (v - 0.5f) * size.y, off} : Vec3{off, (v - 0.5f) * size.y, along});
                };
                const Vec3 a = at(from, 0.03f);
                const Vec3 c = at(from + thick, 0.03f);
                const Vec3 d = at(from + thick + 0.32f, 0.97f);
                const Vec3 e = at(from + 0.32f, 0.97f);
                if ((side > 0.0f) == alongX) {
                    glass.quad(a, c, d, e);
                } else {
                    glass.quad(e, d, c, a);
                }
            }
        }
        // Teeth of glass around the frame, each one another length.
        splinters.paint(mix(pane.color, rgb(0xFFFFFF), 0.35f), 0.7f);
        const auto on = [&](float u, float v) {
            return middle + (alongX ? Vec3{(u - 0.5f) * wide, (v - 0.5f) * size.y, 0.0f} : Vec3{0.0f, (v - 0.5f) * size.y, (u - 0.5f) * wide});
        };
        const int teeth = 7;
        for (int side = 0; side < 4; ++side) {
            for (int i = 0; i < teeth; ++i) {
                const float a = static_cast<float>(i) / static_cast<float>(teeth);
                const float b = static_cast<float>(i + 1) / static_cast<float>(teeth);
                const float deep = 0.03f + 0.15f * props::chance(static_cast<int>(id) * 31 + side * 7 + i) * props::chance(static_cast<int>(id) * 17 + side * 5 + i * 3);
                const float tip = a + (b - a) * props::chance(static_cast<int>(id) * 13 + side + i * 11);
                const auto edge = [&](float along, float in) { return side == 0 ? on(along, in) : side == 1 ? on(along, 1.0f - in) : side == 2 ? on(in, along) : on(1.0f - in, along); };
                const Vec3 p = edge(a, 0.0f), q = edge(b, 0.0f), t = edge(tip, deep);
                splinters.quad(p, q, t, t);
                splinters.quad(q, p, t, t);
            }
        }
        part.count = static_cast<GLsizei>(glass.indices().size()) - part.first;
        part.countLeft = static_cast<GLsizei>(splinters.indices().size()) - part.firstLeft;
        piece.panes.push_back(part);
    }
    simple.material(Material::kPlaster);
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
        // Dark windows, so houses still look like houses from far away.
        simple.paint(rgb(0x3A4660));
        for (float y = building.low.y + 1.0f + building.storey * 0.52f; y < building.high.y - 0.8f; y += building.storey) {
            for (const float side : {-0.27f, 0.27f}) {
                simple.box({middle.x + side * size.x, y, middle.z}, {size.x * 0.13f, 1.5f, size.z + 0.06f});
                simple.box({middle.x, y, middle.z + side * size.z}, {size.x + 0.06f, 1.5f, size.z * 0.13f});
            }
        }
    }
    for (const Decoration& d : world.decorations()) {
        if (!inside(d.place.x, d.place.z)) {
            continue;
        }
        const Mat4 at = Mat4::translation(d.place) * Mat4::rotationY(d.turn);
        highest = std::max(highest, d.place.y + d.size * 1.1f);
        const int field = std::clamp(static_cast<int>((d.place.z - z0) / kPieceSize * kFields), 0, kFields - 1) * kFields + std::clamp(static_cast<int>((d.place.x - x0) / kPieceSize * kFields), 0, kFields - 1);
        trees.field(field);
        treesFar.field(field);
        const auto far = [&](float middle, float radius, Color leaves) {
            props::farTree(treesFar, at, d.size, middle, d.size * radius, leaves, d.seed);
        };
        // Every tree has its own shade of green.
        const float tone = props::chance(d.seed * 29);
        const Color green = mix(rgb(0x4C8A32), rgb(0x8CB43C), tone);
        const Color pink = mix(rgb(0xF58CB8), rgb(0xFFC2DC), tone);
        switch (d.kind) {
            case Decoration::Kind::kPine:
                props::pine(trees, at, d.size);
                treesFar.place(at);
                treesFar.material(Material::kPlain);
                // Skirts of boughs, dark like the needles of the fine form.
                for (int i = 0; i < 4; ++i) {
                    const float t = static_cast<float>(i) / 3.0f;
                    const float wide = d.size * (0.205f * (1.0f - t) + 0.030f);
                    const float low = d.size * (0.12f + 0.62f * t);
                    treesFar.paint(mix(rgb(0x173F2C), rgb(0x2C6440), 0.45f * tone + 0.40f * t));
                    treesFar.cylinder({0.0f, low, 0.0f}, d.size * (0.27f - 0.02f * t), wide, i == 3 ? 0.0f : wide * 0.10f, 5);
                }
                break;
            case Decoration::Kind::kPalm:
                props::palm(trees, at, d.size, d.size * 0.12f);
                far(0.98f, 0.30f, rgb(0x4F9A40));
                break;
            case Decoration::Kind::kRoundTree:
                props::roundTree(trees, at, d.size, green, d.seed);
                far(0.68f, 0.38f, green);
                break;
            case Decoration::Kind::kBlossom:
                props::roundTree(trees, at, d.size, pink, d.seed);
                far(0.68f, 0.38f, pink);
                break;
            case Decoration::Kind::kJacaranda:
            case Decoration::Kind::kSakura: {
                const Color flowers = d.kind == Decoration::Kind::kSakura ? mix(rgb(0xFA8CBC), rgb(0xFFBCD8), tone) : mix(rgb(0x9474EC), rgb(0xB49CFA), tone);
                props::flowerTree(trees, at, d.size, flowers, d.seed);
                props::flowerTreeFar(treesFar, at, d.size, flowers, d.seed);
                break;
            }
            case Decoration::Kind::kTulips:
                props::tulips(flowers, at, d.size, d.seed);
                props::tulipsFar(flowersFar, at, d.size, d.seed);
                break;
            case Decoration::Kind::kLotus:
                props::lotus(flowers, at, d.size, d.seed);
                props::lotusFar(flowersFar, at, d.size, d.seed);
                break;
            case Decoration::Kind::kRock:
                props::rock(trees, at, {d.size, d.size, d.size}, rgb(0x8E8C96), d.seed);
                if (d.size > 1.3f) {
                    treesFar.place(at);
                    treesFar.material(Material::kStone);
                    treesFar.paint(rgb(0x8E8C96));
                    treesFar.ball({}, {d.size, d.size * 0.62f, d.size}, 6, 4);
                }
                break;
            case Decoration::Kind::kBush:
                props::bush(trees, at, d.size, d.seed);
                break;
            case Decoration::Kind::kLighthouse:
                props::lighthouse(things, at, 1.0f);
                props::lighthouse(simple, at, 1.0f);
                highest = std::max(highest, d.place.y + 30.0f);
                break;
            case Decoration::Kind::kKhmerRoof: {
                const Mat4 roof = at * Mat4::scaling({d.size, d.size, d.size});
                props::khmerRoof(things, roof, false);
                props::khmerRoof(simple, roof, true);
                simple.material(Material::kPlain);
                simple.paint(rgb(0xB5713C));
                simple.place(roof);
                simple.box({0.0f, -1.35f, -1.15f}, {9.2f, 2.65f, 5.2f});
                simple.paint(rgb(0x8E4E2C));
                for (const float x : {-4.35f, 4.35f}) {
                    for (const float z : {-3.5f, 3.55f}) {
                        simple.box({x, -3.7f, z}, {0.28f, 2.6f, 0.28f});
                    }
                }
                highest = std::max(highest, d.place.y + 4.0f);
                break;
            }
            case Decoration::Kind::kSugarPalm:
                props::sugarPalm(trees, at, d.size, d.seed);
                props::sugarPalmFar(treesFar, at, d.size);
                highest = std::max(highest, d.place.y + d.size + 3.0f);
                break;
            case Decoration::Kind::kBanana:
                props::bananaPlant(trees, at, d.size, d.seed);
                far(0.55f, 0.32f, rgb(0x68803C));
                break;
            case Decoration::Kind::kJar: props::waterJar(things, at, d.size, d.seed); break;
            case Decoration::Kind::kHay:
                props::hayStack(things, at, d.size);
                props::hayStack(simple, at, d.size);
                break;
            case Decoration::Kind::kMast:
                props::mast(things, at);
                props::mast(simple, at);
                highest = std::max(highest, d.place.y + 32.0f);
                break;
        }
        things.place(Mat4::identity());
        simple.place(Mat4::identity());
        trees.place(Mat4::identity());
        treesFar.place(Mat4::identity());
    }
    piece.things.upload(things, {x0, 0.0f, z0}, kPieceSize, 4);
    piece.thingsFar.upload(simple, {x0, 0.0f, z0}, kPieceSize, 2);
    if (!trees.indices().empty()) {
        piece.trees.upload(trees, {x0, 0.0f, z0}, kPieceSize, kFields);
        piece.treesFar.upload(treesFar, {x0, 0.0f, z0}, kPieceSize, kFields);
    }
    if (!flowers.indices().empty()) {
        piece.flowers.upload(flowers, {x0, 0.0f, z0}, kPieceSize, 8);
        piece.flowersFar.upload(flowersFar, {x0, 0.0f, z0}, kPieceSize, 8);
    }
    if (!glass.indices().empty()) {
        piece.glass.upload(glass);
        piece.splinters.upload(splinters);
    }
    piece.center = {(x0 + x1) * 0.5f, (lowest + highest) * 0.5f, (z0 + z1) * 0.5f};
    // A little more than the corner, because trees and roofs reach over the edge.
    piece.radius = length({kPieceSize * 0.5f, (highest - lowest) * 0.5f, kPieceSize * 0.5f}) + 5.0f;
    piece.low = {x0, lowest - 5.0f, z0};
    piece.high = {x1, highest, z1};
    for (const Mesh* mesh : {&piece.ground, &piece.groundFar, &piece.things, &piece.thingsFar, &piece.trees, &piece.treesFar}) {
        for (const Mesh::Part& part : mesh->parts()) {
            piece.low = {std::min(piece.low.x, part.low.x), std::min(piece.low.y, part.low.y), std::min(piece.low.z, part.low.z)};
            piece.high = {std::max(piece.high.x, part.high.x), std::max(piece.high.y, part.high.y), std::max(piece.high.z, part.high.z)};
        }
    }
}

void WorldView::buildMapPicture(const WorldMap& world) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(kMapPixels * kMapPixels * 3));
    const float half = world.halfSize();
    const float kMeters = half * 2.0f / kMapPixels;
    const Vec3 sun = normalize({-1.0f, 1.4f, -1.0f});
    for (int row = 0; row < kMapPixels; ++row) {
        for (int column = 0; column < kMapPixels; ++column) {
            const float x = (static_cast<float>(column) + 0.5f) * kMeters - world.halfSize();
            const float z = (static_cast<float>(row) + 0.5f) * kMeters - world.halfSize();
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
        const auto pixel = [&](float at) {
            return std::clamp(static_cast<int>((at + world.halfSize()) / kMeters), 0, kMapPixels - 1);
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
        if (!block.hidden && size.x * size.z > 3.5f && block.high.y > 0.0f) {
            fill(block.low, block.high, block.color);
        }
    }
    for (const Building& building : world.buildings()) {
        fill(building.low, building.high, building.roof);
    }
    for (const Landmark& m : world.models()) {
        fill(m.place - Vec3{9.5f, 0.0f, 10.0f}, m.place + Vec3{11.5f, 0.0f, 8.5f}, rgb(0x2C3A58));
        fill(m.place - Vec3{9.5f, 0.0f, 6.5f}, m.place + Vec3{-2.5f, 0.0f, 0.7f}, rgb(0xE08A2C));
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

void WorldView::buildGroundPictures(const WorldMap& world) {
    const int kCorners = world.cells() + 1;
    std::vector<float>& heights = heights_;
    heights.clear();
    heights.reserve(static_cast<std::size_t>(kCorners * kCorners));
    for (int row = 0; row < kCorners; ++row) {
        for (int column = 0; column < kCorners; ++column) {
            heights.push_back(world.cornerHeight(column, row));
        }
    }
    const auto finish = [] {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &ground_.height);
    glBindTexture(GL_TEXTURE_2D, ground_.height);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, kCorners, kCorners, 0, GL_RED, GL_FLOAT, heights.data());
    finish();

    // Color of the ground and, in alpha, where grass grows.
    const int kSize = world.cells() * 4;  // one meter per pixel
    std::vector<uint8_t> cover(static_cast<std::size_t>(kSize * kSize * 4));
    for (int row = 0; row < kSize; ++row) {
        for (int column = 0; column < kSize; ++column) {
            const float x = static_cast<float>(column) + 0.5f - world.halfSize();
            const float z = static_cast<float>(row) + 0.5f - world.halfSize();
            const Color color = world.groundColor(x, z);
            uint8_t* p = &cover[static_cast<std::size_t>((row * kSize + column) * 4)];
            p[0] = color.r;
            p[1] = color.g;
            p[2] = color.b;
            p[3] = world.grassGrowsAt(x, z) ? 255 : 0;
        }
    }
    const auto clear = [&](Vec3 low, Vec3 high) {
        const auto pixel = [&](float at) {
            return std::clamp(static_cast<int>(at + world.halfSize()), 0, kSize - 1);
        };
        for (int row = pixel(low.z - 0.4f); row <= pixel(high.z + 0.4f); ++row) {
            for (int column = pixel(low.x - 0.4f); column <= pixel(high.x + 0.4f); ++column) {
                cover[static_cast<std::size_t>((row * kSize + column) * 4 + 3)] = 0;
            }
        }
    };
    for (const Block& block : world.blocks()) {
        const Vec3 middle = (block.low + block.high) * 0.5f;
        if (block.low.y < world.groundAt(middle.x, middle.z) + 0.5f) {
            clear(block.low, block.high);
        }
    }
    // No long grass between the tulips of a field.
    for (const Decoration& d : world.decorations()) {
        if (d.kind == Decoration::Kind::kTulips && d.size > 1.1f) {
            clear(d.place - Vec3{0.3f, 0.0f, 0.3f}, d.place + Vec3{0.3f, 0.0f, 0.3f});
        }
    }
    glGenTextures(1, &ground_.cover);
    glBindTexture(GL_TEXTURE_2D, ground_.cover);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, cover.data());
    finish();
    ground_.halfSize = world.halfSize();
    ground_.heightCells = static_cast<float>(world.cells());
    ground_.heights = &heights_;
}

void WorldView::buildMountains(const MapPlan& plan) {
    // Other islands and ridges on the horizon. Fog turns them blue.
    MeshBuilder b;
    b.material(Material::kStone);
    for (int i = 0; i < 26; ++i) {
        const float angle = (static_cast<float>(i) + 0.7f * props::chance(i * 3)) / 26.0f * 6.2831853f;
        const float far = 980.0f + 420.0f * props::chance(i * 5 + 1);
        const float height = 50.0f + 130.0f * props::chance(i * 7 + 2) * props::chance(i * 11);
        const float wide = 130.0f + 120.0f * props::chance(i * 13);
        b.place(Mat4::translation({std::cos(angle) * far, -8.0f, std::sin(angle) * far}) *
                Mat4::rotationY(-angle + 1.5707963f));
        b.paint(mix(plan.mountain, plan.mountainLight, props::chance(i * 17)));
        const float s = static_cast<float>(i);
        b.ball({}, {wide, height, wide * 0.5f}, 26, 12, true, [s](Vec3 p) {
            const float ridge = 0.72f + 0.28f * std::sin(p.x * 7.0f + s) * std::sin(p.x * 13.0f - s * 2.0f) +
                                0.10f * std::sin(p.x * 31.0f + p.z * 9.0f);
            p.y = std::fmax(p.y, -0.05f) * ridge;
            return p;
        });
    }
    mountains_.upload(b);
}

void WorldView::drawGlass(SceneRenderer& renderer, Vec3 eye, const std::vector<uint8_t>& broken) const {
    constexpr float kReach[] = {34.0f, 60.0f, 90.0f};
    for (const Piece& piece : pieces_) {
        if (piece.glass.triangleCount() == 0 || !renderer.sees(piece.center, piece.radius) || !renderer.seesBox(piece.low, piece.high)) {
            continue;
        }
        const float dx = std::max(0.0f, std::fabs(eye.x - piece.center.x) - kPieceSize * 0.5f);
        const float dz = std::max(0.0f, std::fabs(eye.z - piece.center.z) - kPieceSize * 0.5f);
        if (std::hypot(dx, dz) < kReach[renderer.quality()]) {
            const auto gone = [&](const Piece::Pane& pane) { return pane.id < broken.size() && broken[pane.id] != 0; };
            if (std::none_of(piece.panes.begin(), piece.panes.end(), gone)) {
                renderer.clearMesh(piece.glass, Mat4::identity(), 0.26f, false);
                continue;
            }
            // Whole neighbours are drawn together.
            ranges_.clear();
            splinters_.clear();
            const auto add = [](std::vector<std::pair<GLsizei, GLsizei>>& list, GLsizei first, GLsizei count) {
                if (!list.empty() && list.back().first + list.back().second == first) {
                    list.back().second += count;
                } else {
                    list.push_back({first, count});
                }
            };
            for (const Piece::Pane& pane : piece.panes) {
                if (gone(pane)) {
                    add(splinters_, pane.firstLeft, pane.countLeft);
                } else {
                    add(ranges_, pane.first, pane.count);
                }
            }
            renderer.clearMesh(piece.glass, Mat4::identity(), 0.26f, false, &ranges_);
            renderer.clearMesh(piece.splinters, Mat4::identity(), 0.45f, false, &splinters_);
        }
    }
}

bool WorldView::buildSome(const WorldMap& world, int pieces) {
    if (next_ == 0) {
        static unsigned worlds = 0;
        version_ = ++worlds;
        side_ = world.cells() / kCellsPerPiece;
        pieces_ = std::vector<Piece>(static_cast<std::size_t>(side_ * side_));
        buildMapPicture(world);
        buildGroundPictures(world);
        buildMountains(world.plan());
    }
    for (int i = 0; i < pieces && next_ < side_ * side_; ++i, ++next_) {
        buildPiece(world, next_ % side_, next_ / side_);
    }
    return next_ == side_ * side_;
}

void WorldView::destroy() {
    pieces_.clear();
    mountains_.destroy();
    next_ = 0;
    glDeleteTextures(1, &mapPicture_);
    glDeleteTextures(1, &ground_.height);
    glDeleteTextures(1, &ground_.cover);
    mapPicture_ = 0;
    ground_ = {};
}

void WorldView::hideBehindWalls(SceneRenderer& renderer, Vec3 eye) const {
    constexpr float kReach = 46.0f;
    constexpr std::size_t kMost = 140;
    Occlusion& hidden = renderer.occlusion();
    walls_.clear();
    for (const Piece& piece : pieces_) {
        const float dx = std::max(0.0f, std::fabs(eye.x - piece.center.x) - kPieceSize * 0.5f);
        const float dz = std::max(0.0f, std::fabs(eye.z - piece.center.z) - kPieceSize * 0.5f);
        if (piece.walls.empty() || std::hypot(dx, dz) > kReach) {
            continue;
        }
        for (const Wall& wall : piece.walls) {
            const float worth = hidden.worth(wall.low, wall.high);
            if (worth > 0.006f) {
                walls_.push_back({worth, &wall});
            }
        }
    }
    if (walls_.size() > kMost) {
        std::nth_element(walls_.begin(), walls_.begin() + kMost, walls_.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        walls_.resize(kMost);
    }
    for (const auto& [worth, wall] : walls_) {
        hidden.add(wall->low, wall->high);
    }
}

void WorldView::draw(SceneRenderer& renderer, Vec3 eye, float zoom) const {
    // Low quality changes to simple models earlier.
    constexpr float kNear[] = {46.0f, 72.0f, 115.0f};
    // Shadows of simple models look the same from a few steps away.
    const float limit = renderer.drawingShadows() ? std::min(kNear[renderer.quality()], 24.0f) : kNear[renderer.quality()] * zoom;
    order_.clear();
    for (const Piece& piece : pieces_) {
        if (piece.radius <= 0.0f || !renderer.sees(piece.center, piece.radius) || !renderer.seesBox(piece.low, piece.high)) {
            continue;
        }
        const float dx = std::max(0.0f, std::fabs(eye.x - piece.center.x) - kPieceSize * 0.5f);
        const float dz = std::max(0.0f, std::fabs(eye.z - piece.center.z) - kPieceSize * 0.5f);
        order_.push_back({std::hypot(dx, dz, std::max(0.0f, eye.y - piece.center.y - 20.0f)), &piece});
    }
    // Trees far away look the same with simple crowns. Each group of trees decides by its own distance.
    constexpr float kTrees[] = {30.0f, 44.0f, 62.0f};
    const float fine = renderer.drawingShadows() ? 24.0f : kTrees[renderer.quality()] * zoom;
    const auto trees = [&](float distance, const Piece& piece) {
        if (piece.trees.triangleCount() == 0) {
            return;
        }
        // Seen from above, the height counts too.
        const float up = std::max(0.0f, eye.y - piece.center.y - 20.0f);
        const float to = up < fine ? std::sqrt(fine * fine - up * up) : 0.0f;
        if (distance < fine) {
            renderer.fields(piece.trees, eye, -1.0f, to);
        }
        if (distance + kPieceSize * 1.5f >= to) {
            renderer.fields(piece.treesFar, eye, to, 1.0e9f);
        }
    };
    if (renderer.drawingShadows()) {
        for (const auto& [distance, piece] : order_) {
            renderer.fields(distance < limit ? piece->things : piece->thingsFar);
            trees(distance, *piece);
        }
        return;
    }
    // From near to far, houses before the ground: what is hidden costs almost nothing then.
    std::sort(order_.begin(), order_.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    renderer.layers([&](bool leaves) {
        for (const auto& [distance, piece] : order_) {
            const Mesh& things = distance < limit ? piece->things : piece->thingsFar;
            if (!leaves || things.hasLeaves()) {
                renderer.fields(things);
            }
            trees(distance, *piece);
        }
    });
    for (const auto& [distance, piece] : order_) {
        renderer.fields(distance < limit ? piece->ground : piece->groundFar);
        // Flowers throw no shadow, are fine only nearby, and are too small to be seen from far away. Every small
        // field of them decides by its own distance: a whole piece of fine tulips costs more than all houses.
        constexpr float kFine[] = {7.0f, 13.0f, 20.0f};
        constexpr float kSeen[] = {60.0f, 100.0f, 150.0f};
        if (piece->flowers.triangleCount() > 0 && distance < kSeen[renderer.quality()] * zoom) {
            const float to = kFine[renderer.quality()] * zoom;
            if (distance < to) {
                renderer.fields(piece->flowers, eye, -1.0f, to);
            }
            renderer.fields(piece->flowersFar, eye, to, kSeen[renderer.quality()] * zoom);
        }
    }
    renderer.mesh(mountains_, Mat4::identity());
}

}  // namespace totoyo
