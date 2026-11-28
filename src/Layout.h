#pragma once

#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <queue>
#include <random>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

constexpr float cellWidth = 3.35f;
constexpr float ceilingHeight = 2.78f;
constexpr float eyeHeight = 1.61f;
constexpr float playerRadius = 0.26f;
using Grid = std::pair<int, int>;
constexpr std::array<Grid, 4> neighbors{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

inline Grid plus(Grid a, Grid b) {
    return {a.first + b.first, a.second + b.second};
}

inline glm::vec2 center(Grid g) {
    return {(g.first + 0.5f) * cellWidth, (g.second + 0.5f) * cellWidth};
}

inline Grid cellAt(glm::vec2 p) {
    return {static_cast<int>(std::floor(p.x / cellWidth)),
            static_cast<int>(std::floor(p.y / cellWidth))};
}

struct Cell {
    float north = 0.0f;
    float south = 0.0f;
    int zone = 0;
};

struct View {
    const char* name;
    Grid grid;
    float yaw;
    float pitch;
    glm::vec2 offset;
};

struct Layout {
    std::map<Grid, Cell> cells;
    std::vector<std::pair<Grid, Grid>> runs;
    std::vector<View> views;

    explicit Layout(std::uint32_t seed) {
        std::mt19937 random(seed);
        auto choose = [&](int lo, int hi) {
            return std::uniform_int_distribution<int>(lo, hi)(random);
        };
        const int a = choose(4, 6), b = choose(3, 4);
        const int c = a + choose(4, 5), d = -choose(2, 4);
        const int e = c + choose(4, 5), f = d - choose(3, 4);
        const int g = e - choose(3, 4), branch = choose(3, 4);
        const int side = a - choose(2, 3);
        const int storage = c - 2, tail = b + choose(3, 4);
        constexpr float drop = -1.70f;

        addRun({0, 0}, {a, 0}, 0, 0);
        addRun({a, 0}, {a, b}, 0, 1);
        cells.at({a, 1}) = {0, drop / 2, 1};
        cells.at({a, 2}) = {drop / 2, drop, 1};
        for (int z = 3; z <= b; ++z) cells.at({a, z}) = {drop, drop, 1};
        addRun({a, b}, {c, b}, drop, 2);
        addRun({c, b}, {c, d}, drop, 3);
        addRun({c, d}, {e, d}, drop, 4);
        addRun({e, d}, {e, f}, drop, 4);
        addRun({e, f}, {g, f}, drop, 5);
        addRun({side, 0}, {side, -branch}, 0, 6);
        addRun({side, -branch}, {side - choose(2, 3), -branch}, 0, 6);
        addRun({storage, b}, {storage, tail}, drop, 7);
        addRun({storage, tail}, {storage + choose(2, 3), tail}, drop, 7);

        views = {{"01-entry", {0, 0}, 5, -3, {-0.62f, 0.16f}},
                 {"02-ramp", {a, 0}, 92, -8, {0.2f, -0.9f}},
                 {"03-junction", {storage - 1, b}, 26, -5, {0.20f, -0.54f}},
                 {"04-branch", {side, -1}, -90, -4, {0.22f, 0.45f}},
                 {"05-cold-corridor", {c, b - 1}, -88, -2, {0.28f, 0.74f}},
                 {"06-service", {storage, tail}, 4, -4, {-0.82f, -0.16f}}};
    }

    float floorAt(glm::vec2 p) const {
        const auto g = cellAt(p);
        const auto& cell = cells.at(g);
        const float t = p.y / cellWidth - static_cast<float>(g.second);
        return cell.north + (cell.south - cell.north) * t;
    }

    bool walkable(glm::vec2 p) const {
        const auto first = cellAt(p - playerRadius);
        const auto last = cellAt(p + playerRadius);
        const float radiusSquared = playerRadius * playerRadius;
        for (int z = first.second; z <= last.second; ++z) {
            for (int x = first.first; x <= last.first; ++x) {
                if (cells.count({x, z})) continue;
                const glm::vec2 corner(x * cellWidth, z * cellWidth);
                const glm::vec2 nearest(
                    std::clamp(p.x, corner.x, corner.x + cellWidth),
                    std::clamp(p.y, corner.y, corner.y + cellWidth));
                const auto distance = p - nearest;
                if (glm::dot(distance, distance) <= radiusSquared) return false;
            }
        }
        return true;
    }

    void move(glm::vec2& p, glm::vec2 step) const {
        const int count = std::max(1, static_cast<int>(std::ceil(glm::length(step) / 0.075f)));
        step /= static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            const glm::vec2 xMotion(step.x, 0);
            const glm::vec2 zMotion(0, step.y);
            if (walkable(p + xMotion)) p += xMotion;
            if (walkable(p + zMotion)) p += zMotion;
        }
    }

    void verify() const {
        std::set<Grid> visited;
        std::queue<Grid> queue;
        queue.push({0, 0});
        visited.insert({0, 0});
        bool branch = false, incline = false, flat = false;
        while (!queue.empty()) {
            const auto here = queue.front();
            queue.pop();
            const auto& cell = cells.at(here);
            const auto p = center(here);
            const bool sloped = cell.north != cell.south;
            incline |= sloped;
            flat |= !sloped;
            int degree = 0;
            for (auto offset : neighbors) {
                const auto next = plus(here, offset);
                const auto found = cells.find(next);
                auto moved = p;
                move(moved, center(next) - p);
                if (found == cells.end()) {
                    if (cellAt(moved) != here) throw std::runtime_error("Wall collision failed");
                    continue;
                }
                ++degree;
                if (visited.insert(next).second) queue.push(next);
                if (glm::length(moved - center(next)) > 0.002f)
                    throw std::runtime_error("Blocked corridor");
                const auto& adjacent = found->second;
                const bool match = offset.second < 0 ? adjacent.south == cell.north :
                    offset.second > 0 ? adjacent.north == cell.south :
                    adjacent.north == cell.north && adjacent.south == cell.south;
                if (!match) throw std::runtime_error("Discontinuous floor");
            }
            branch |= degree >= 3;
        }
        if (visited.size() != cells.size() || !branch || !incline || !flat || runs.size() < 6)
            throw std::runtime_error("Incomplete layout");
        for (const auto& view : views)
            if (!walkable(center(view.grid) + view.offset))
                throw std::runtime_error("Capture camera intersects geometry");
    }

private:
    void addRun(Grid from, Grid to, float elevation, int zone) {
        runs.emplace_back(from, to);
        const auto sign = [](int n) { return (n > 0) - (n < 0); };
        const Grid direction{sign(to.first - from.first), sign(to.second - from.second)};
        for (Grid p = from;; p = plus(p, direction)) {
            cells.try_emplace(p, Cell{elevation, elevation, zone});
            if (p == to) break;
        }
    }
};
