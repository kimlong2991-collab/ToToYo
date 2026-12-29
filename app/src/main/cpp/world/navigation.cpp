#include "world/navigation.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "world/player.h"

namespace totoyo {
namespace {

constexpr float kMostStep = 0.44f;
constexpr int kMostNodes = 15000;
constexpr int kDx[8] = {1, 0, -1, 0, 1, 1, -1, -1};
constexpr int kDz[8] = {0, 1, 0, -1, 1, -1, 1, -1};

}  // namespace

float Navigation::floorAt(float x, float z) const {
    float bridge = 0.0f;
    if (world_.bridgeAt(x, z, &bridge)) {
        return bridge;
    }
    const WorldMap::WithoutDoors open(world_);
    const float ground = std::max(world_.groundAt(x, z), -1.0f);
    const float low = world_.floorAt(x, z, Player::kRadius * 0.7f, ground + 0.75f);
    // Houses on a slope have their floor higher above the ground. Then the low one is inside of the house.
    if (!world_.inTheWay({x, low, z}, Player::kRadius * 0.7f, 1.2f, 0.42f)) {
        // On stairs the feet are on the highest step below them.
        float stands = low;
        for (int i = 0; i < 4; ++i) {
            const float next = world_.floorAt(x, z, Player::kRadius * 0.7f, stands + 0.42f);
            if (next <= stands + 0.001f) {
                break;
            }
            stands = next;
        }
        return stands;
    }
    return world_.floorAt(x, z, Player::kRadius * 0.7f, ground + 2.4f);
}

int Navigation::cellOf(float at) const {
    return static_cast<int>(std::floor(at / kCell)) + cells_ / 2;
}

float Navigation::middleOf(int cell) const {
    return (static_cast<float>(cell - cells_ / 2) + 0.5f) * kCell;
}

float Navigation::heightOf(int column, int row) const {
    return static_cast<float>(heights_[static_cast<std::size_t>(row * cells_ + column)]) * 0.01f;
}

uint8_t Navigation::stateOf(int column, int row) {
    if (states_.empty()) {
        cells_ = static_cast<int>(world_.landRadius() * 2.0f / kCell);
        states_.assign(static_cast<std::size_t>(cells_) * static_cast<std::size_t>(cells_), kUnknown);
        heights_.assign(states_.size(), 0);
        nodes_.resize(kWindow * kWindow);
        // The caller used no size yet, so its cell means nothing. It asks again.
        return kUnknown;
    }
    if (column < 0 || row < 0 || column >= cells_ || row >= cells_) {
        return kClosed;
    }
    uint8_t& state = states_[static_cast<std::size_t>(row * cells_ + column)];
    if (state == kUnknown) {
        const float x = middleOf(column);
        const float z = middleOf(row);
        const float floor = floorAt(x, z);
        const WorldMap::WithoutDoors open(world_);
        float bridge = 0.0f;
        state = kClosed;
        if ((floor > -0.9f || (world_.riverDistance(x, z) < world_.riverWidth() * 0.5f + 8.0f && std::hypot(x, z) < world_.landRadius() * 0.86f)) && floor < 60.0f && (world_.groundNormalAt(x, z).y > 0.68f || floor < -0.5f || world_.bridgeAt(x, z, &bridge))) {
            const Vec3 feet{x, floor, z};
            const Vec3 pushed = world_.pushOut(feet, Player::kRadius, 1.8f, 0.42f);
            if (std::hypot(pushed.x - x, pushed.z - z) < 0.04f &&
                world_.ceilingAt(x, z, Player::kRadius * 0.9f, floor + 0.3f) > floor + 1.8f) {
                state = kOpen;
            }
        }
        heights_[static_cast<std::size_t>(row * cells_ + column)] = static_cast<int16_t>(std::lround(floor * 100.0f));
    }
    return state;
}

bool Navigation::isStraight(Vec3 from, Vec3 to) {
    stateOf(0, 0);
    const float distance = std::hypot(to.x - from.x, to.z - from.z);
    const int steps = static_cast<int>(distance / (kCell * 0.5f)) + 1;
    float height = 0.0f;
    for (int i = 0; i <= steps; ++i) {
        const Vec3 p = mix(from, to, static_cast<float>(i) / static_cast<float>(steps));
        const int column = cellOf(p.x);
        const int row = cellOf(p.z);
        if (stateOf(column, row) != kOpen) {
            // The first and the last place may be right at a wall.
            if (i == 0) {
                height = floorAt(p.x, p.z);
                continue;
            }
            return false;
        }
        const float next = heightOf(column, row);
        if (i > 0 && std::fabs(next - height) > kMostStep) {
            return false;
        }
        height = next;
    }
    return true;
}

bool Navigation::find(Vec3 from, Vec3 to, std::vector<Vec3>* way) {
    beginSearch(from, to);
    int budget = kMostNodes + 1;
    return continueSearch(&budget, way) == Search::kFound;
}

void Navigation::beginSearch(Vec3 from, Vec3 to) {
    stateOf(0, 0);
    job_.from = from;
    job_.possible = false;
    // The window has the start in the middle. Far goals are moved to its edge.
    constexpr float kReach = kWindow * kCell * 0.5f - 4.0f;
    const float dx = to.x - from.x;
    const float dz = to.z - from.z;
    const float distance = std::hypot(dx, dz);
    if (distance > kReach) {
        to = {from.x + dx / distance * kReach, 0.0f, from.z + dz / distance * kReach};
    }
    const int firstColumn = cellOf(from.x) - kWindow / 2;
    const int firstRow = cellOf(from.z) - kWindow / 2;
    const auto nearestOpen = [&](Vec3 place, int most, int* column, int* row) {
        const int c = cellOf(place.x);
        const int w = cellOf(place.z);
        for (int ring = 0; ring <= most; ++ring) {
            float best = 1e9f;
            for (int z = -ring; z <= ring; ++z) {
                for (int x = -ring; x <= ring; ++x) {
                    if (std::max(std::abs(x), std::abs(z)) != ring || stateOf(c + x, w + z) != kOpen) {
                        continue;
                    }
                    const float gap = std::hypot(middleOf(c + x) - place.x, middleOf(w + z) - place.z);
                    if (gap < best) {
                        best = gap;
                        *column = c + x;
                        *row = w + z;
                    }
                }
            }
            if (best < 1e8f) {
                return true;
            }
        }
        return false;
    };
    int startColumn = 0;
    int startRow = 0;
    int goalColumn = 0;
    int goalRow = 0;
    if (!nearestOpen(from, 4, &startColumn, &startRow) || !nearestOpen(to, 14, &goalColumn, &goalRow)) {
        return;
    }
    const auto idOf = [&](int column, int row) { return (row - firstRow) * kWindow + (column - firstColumn); };
    const auto inside = [&](int column, int row) {
        return column >= firstColumn && row >= firstRow && column < firstColumn + kWindow && row < firstRow + kWindow;
    };
    if (!inside(goalColumn, goalRow) || !inside(startColumn, startRow)) {
        return;
    }
    const auto guess = [&](int column, int row) {
        const float x = static_cast<float>(std::abs(column - goalColumn));
        const float z = static_cast<float>(std::abs(row - goalRow));
        return (std::max(x, z) + 0.41f * std::min(x, z)) * 1.35f;
    };
    ++search_;
    job_.possible = true;
    job_.firstColumn = firstColumn;
    job_.firstRow = firstRow;
    job_.goalColumn = goalColumn;
    job_.goalRow = goalRow;
    job_.start = job_.best = idOf(startColumn, startRow);
    job_.goal = idOf(goalColumn, goalRow);
    job_.looked = 0;
    job_.bestGuess = guess(startColumn, startRow);
    nodes_[static_cast<std::size_t>(job_.start)] = {0.0f, search_, -1, false};
    job_.open.assign(1, {job_.bestGuess, job_.start});
}

Navigation::Search Navigation::continueSearch(int* budget, std::vector<Vec3>* way) {
    way->clear();
    if (!job_.possible) {
        return Search::kNone;
    }
    const int firstColumn = job_.firstColumn;
    const int firstRow = job_.firstRow;
    const int start = job_.start;
    const int goal = job_.goal;
    int& best = job_.best;
    std::vector<std::pair<float, int>>& open = job_.open;
    const auto idOf = [&](int column, int row) { return (row - firstRow) * kWindow + (column - firstColumn); };
    const auto inside = [&](int column, int row) {
        return column >= firstColumn && row >= firstRow && column < firstColumn + kWindow && row < firstRow + kWindow;
    };
    const auto guess = [&](int column, int row) {
        const float x = static_cast<float>(std::abs(column - job_.goalColumn));
        const float z = static_cast<float>(std::abs(row - job_.goalRow));
        return (std::max(x, z) + 0.41f * std::min(x, z)) * 1.35f;
    };
    const auto nodeAt = [&](int id) -> Node& {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        if (node.search != search_) {
            node = {1e9f, search_, -1, false};
        }
        return node;
    };
    for (; !open.empty() && job_.looked < kMostNodes; ++job_.looked) {
        if (*budget <= 0) {
            return Search::kWorking;
        }
        --*budget;
        const int id = open.front().second;
        std::pop_heap(open.begin(), open.end(), std::greater<>());
        open.pop_back();
        Node& node = nodeAt(id);
        if (node.done) {
            continue;
        }
        node.done = true;
        const int column = firstColumn + id % kWindow;
        const int row = firstRow + id / kWindow;
        const float far = guess(column, row);
        if (far < job_.bestGuess) {
            job_.bestGuess = far;
            best = id;
        }
        if (id == goal) {
            break;
        }
        const float height = heightOf(column, row);
        for (int d = 0; d < 8; ++d) {
            const int c = column + kDx[d];
            const int w = row + kDz[d];
            if (!inside(c, w) || stateOf(c, w) != kOpen || std::fabs(heightOf(c, w) - height) > kMostStep) {
                continue;
            }
            // Corners are not cut.
            if (d >= 4 && (stateOf(c, row) != kOpen || stateOf(column, w) != kOpen)) {
                continue;
            }
            // Water is slow, so bots go around the lake and take the bridge if one is near.
            const float cost = node.cost + (d < 4 ? 1.0f : 1.414f) * (heightOf(c, w) < -0.2f ? 3.5f : 1.0f);
            Node& other = nodeAt(idOf(c, w));
            if (cost < other.cost) {
                other.cost = cost;
                other.parent = static_cast<int16_t>(d);
                open.push_back({cost + guess(c, w), idOf(c, w)});
                std::push_heap(open.begin(), open.end(), std::greater<>());
            }
        }
    }
    job_.possible = false;
    if (best == start && best != goal) {
        return Search::kNone;
    }
    std::vector<Vec3> cells;
    for (int id = best; id != start;) {
        const int column = firstColumn + id % kWindow;
        const int row = firstRow + id / kWindow;
        cells.push_back({middleOf(column), heightOf(column, row), middleOf(row)});
        const int d = nodeAt(id).parent;
        id = idOf(column - kDx[d], row - kDz[d]);
    }
    std::reverse(cells.begin(), cells.end());
    // Keeps only the places where the way turns.
    Vec3 at = job_.from;
    std::size_t next = 0;
    while (next < cells.size()) {
        std::size_t far = next;
        for (std::size_t jump = 16; jump > 0; jump /= 2) {
            while (far + jump < cells.size() && isStraight(at, cells[far + jump])) {
                far += jump;
            }
        }
        way->push_back(cells[far]);
        at = cells[far];
        next = far + 1;
    }
    return Search::kFound;
}

}  // namespace totoyo
