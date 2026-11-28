#pragma once

#include "Layout.h"
#include <string_view>

using Vec3 = glm::vec3;
using Vec2 = glm::vec2;

enum Material { WALL, CARPET, CEILING, METAL, LAMP, INK, CONCRETE };

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 uv;
    Vec3 color;
    float material;
};

struct Light {
    Vec3 position;
    Vec3 power;
};

struct Chunk {
    int start;
    int count;
    std::array<Vec3, 6> lightPositions{};
    std::array<Vec3, 6> lightPowers{};
};

inline unsigned pattern(Grid grid, unsigned salt = 0) {
    unsigned hash = static_cast<unsigned>(grid.first) * 374761393u
                  + static_cast<unsigned>(grid.second) * 668265263u + salt * 2246822519u;
    hash ^= hash >> 13;
    return hash * 1274126177u;
}

inline std::array<unsigned, 7> glyph(char c) {
    switch (c) {
        case '0': return {14,17,19,21,25,17,14};
        case '1': return {4,12,4,4,4,4,14};
        case '2': return {14,17,1,2,4,8,31};
        case '3': return {30,1,1,14,1,1,30};
        case '4': return {2,6,10,18,31,2,2};
        case '5': return {31,16,16,30,1,1,30};
        case '6': return {6,8,16,30,17,17,14};
        case '7': return {31,1,2,4,8,8,8};
        case '8': return {14,17,17,14,17,17,14};
        case '9': return {14,17,17,15,1,2,12};
        case 'A': return {14,17,17,31,17,17,17};
        case 'B': return {30,17,17,30,17,17,30};
        case 'C': return {14,17,16,16,16,17,14};
        case 'D': return {30,17,17,17,17,17,30};
        case 'E': return {31,16,16,30,16,16,31};
        case 'F': return {31,16,16,30,16,16,16};
        case 'G': return {14,17,16,23,17,17,15};
        case 'I': return {14,4,4,4,4,4,14};
        case 'L': return {16,16,16,16,16,16,31};
        case 'M': return {17,27,21,21,17,17,17};
        case 'N': return {17,25,21,19,17,17,17};
        case 'O': return {14,17,17,17,17,17,14};
        case 'P': return {30,17,17,30,16,16,16};
        case 'R': return {30,17,17,30,20,18,17};
        case 'S': return {15,16,16,14,1,1,30};
        case 'T': return {31,4,4,4,4,4,4};
        case 'U': return {17,17,17,17,17,17,14};
        case 'V': return {17,17,17,17,17,10,4};
        case 'W': return {17,17,17,21,21,21,10};
        case 'X': return {17,17,10,4,10,17,17};
        case 'Y': return {17,17,10,4,4,4,4};
        case 'Z': return {31,1,2,4,8,16,31};
        case '-': return {0,0,0,14,0,0,0};
        case '>': return {8,4,2,1,2,4,8};
        default: return {};
    }
}

struct Scene {
    std::vector<Vertex> vertices;
    std::vector<Chunk> chunks;
    std::vector<Light> lights;

    explicit Scene(const Layout& layout, std::uint32_t seed) {
        for (const auto& [g, cell] : layout.cells)
            if (hasLamp(g, cell, seed)) addLight(g, cell);

        for (const auto& [g, cell] : layout.cells) {
            const int start = static_cast<int>(vertices.size());
            const float x = g.first * cellWidth, z = g.second * cellWidth;
            const auto c = center(g);
            const float h = (cell.north + cell.south) / 2.0f;
            const Vec3 up(0, ceilingHeight, 0);
            const std::array<Vec3, 4> corners{{
                {x, cell.north, z}, {x + cellWidth, cell.north, z},
                {x + cellWidth, cell.south, z + cellWidth}, {x, cell.south, z + cellWidth}}};
            const bool service = cell.zone == 7;
            const Vec3 floor = service ? Vec3(.29f, .31f, .28f) : Vec3(.27f, .27f, .20f);
            const Vec3 ceiling = service ? Vec3(.52f, .52f, .42f) : Vec3(.64f, .60f, .46f);
            quad(corners[0], corners[1], corners[2], corners[3], {0,1,0}, floor,
                 service ? CONCRETE : CARPET, cellWidth, cellWidth);
            quad(corners[0] + up, corners[1] + up, corners[2] + up, corners[3] + up,
                 {0,-1,0}, ceiling, CEILING, cellWidth, cellWidth);
            for (std::size_t side = 0; side < corners.size(); ++side) {
                if (layout.cells.count(plus(g, neighbors[side]))) continue;
                const auto a = corners[side], b = corners[(side + 1) % corners.size()];
                const auto wall = (g.first == 1 && g.second == 0 && side == 2)
                    ? std::string_view("A-01") : wallLabel(layout, g, side);
                makeWall(a, b, cell, wall, pattern(g, seed + static_cast<unsigned>(side)));
            }
            if (cell.north == cell.south && cell.zone >= 6) {
                const float y = h + ceilingHeight - .09f;
                box({c.x - 1.35f, y, z}, {c.x - 1.27f, y + .065f, z + cellWidth},
                    {.27f, .27f, .20f}, METAL);
                box({c.x - 1.48f, y + .026f, z}, {c.x - 1.43f, y + .07f, z + cellWidth},
                    {.32f, .28f, .14f}, METAL);
            }
            if (hasLamp(g, cell, seed)) makeLamp(g, cell);
            if (g == layout.runs[1].first) {
                const float y = h + ceilingHeight - .16f;
                box({x + .03f, y, z + cellWidth - .14f},
                    {x + cellWidth - .03f, y + .16f, z + cellWidth - .035f},
                    {.32f, .28f, .16f}, METAL);
                const float edge = z + cellWidth - .22f;
                const float paint = h + .005f;
                quad({x + .13f,paint,edge},{x + 3.22f,paint,edge},
                     {x + 3.22f,paint,edge + .11f},{x + .13f,paint,edge + .11f},
                     {0,1,0},{.19f,.17f,.11f},INK);
                for (int i = 0; i < 18; ++i) {
                    const float mark = x + .16f + .165f * i;
                    quad({mark,paint + .001f,edge},{mark + .087f,paint + .001f,edge},
                         {mark + .147f,paint + .001f,edge + .11f},
                         {mark + .060f,paint + .001f,edge + .11f},
                         {0,1,0},{.57f,.47f,.20f},INK);
                }
            }
            chunks.push_back(makeChunk(start, {c.x, h + 1.5f, c.y}));
        }
    }

private:
    static bool hasLamp(Grid g, const Cell& cell, unsigned seed) {
        if (g == Grid{0, 0} || g == Grid{1, 0}) return true;
        if (cell.north != cell.south) return cell.north == 0;
        const unsigned interval = cell.zone == 6 ? 4u : 3u;
        return (g.first * 923 + g.second * 1123 + static_cast<int>(seed % 200u)) %
                   static_cast<int>(interval) == 0;
    }

    static Vec3 lampColor(const Cell& cell) {
        switch (cell.zone) {
            case 3: return {.62f, .83f, 1.0f};
            case 4: return {.81f, .91f, .70f};
            case 6: return {.65f, .72f, .48f};
            case 7: return {.53f, .93f, .84f};
            default: return {1.0f, .88f, .64f};
        }
    }

    void addLight(Grid g, const Cell& cell) {
        const auto p = center(g);
        const auto tint = lampColor(cell);
        const float y = (cell.north + cell.south) / 2.0f + ceilingHeight;
        float power = cell.zone == 6 ? 1.60f : 3.35f;
        if (cell.zone == 3 || cell.zone == 7) power = 3.85f;
        const float lightOffset = cell.north == cell.south ? .24f : .48f;
        lights.push_back({{p.x, y - lightOffset, p.y}, tint * power});
    }

    Chunk makeChunk(int start, Vec3 p) const {
        Chunk chunk{start, static_cast<int>(vertices.size()) - start};
        std::vector<const Light*> nearest;
        for (const auto& l : lights) nearest.push_back(&l);
        auto distance = [p](const Light* l) {
            const auto offset = l->position - p;
            return glm::dot(offset, offset);
        };
        const auto count = std::min(nearest.size(), chunk.lightPositions.size());
        std::partial_sort(nearest.begin(), nearest.begin() + count, nearest.end(),
            [&](auto a, auto b) { return distance(a) < distance(b); });
        for (std::size_t i = 0; i < count; ++i) {
            chunk.lightPositions[i] = nearest[i]->position;
            chunk.lightPowers[i] = nearest[i]->power;
        }
        return chunk;
    }

    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 reference, Vec3 color,
              Material type, float u = 1, float v = 1) {
        auto normal = glm::normalize(glm::cross(b - a, d - a));
        if (glm::dot(normal, reference) < 0) normal = -normal;
        const auto vertex = [&](Vec3 p, Vec2 uv) {
            vertices.push_back({p, normal, uv, color, static_cast<float>(type)});
        };
        vertex(a, {0,0}); vertex(b, {u,0}); vertex(c, {u,v});
        vertex(a, {0,0}); vertex(c, {u,v}); vertex(d, {0,v});
    }

    void box(Vec3 a, Vec3 b, Vec3 color, Material type) {
        const Vec3 x(b.x - a.x, 0, 0), y(0, b.y - a.y, 0), z(0, 0, b.z - a.z);
        quad(a,a+x,a+x+z,a+z, {0,-1,0}, color,type);
        quad(a+y,a+x+y,b,a+y+z, {0,1,0}, color,type);
        quad(a,a+x,a+x+y,a+y, {0,0,-1}, color,type);
        quad(a+z,a+x+z,b,a+y+z, {0,0,1}, color,type);
        quad(a,a+z,a+y+z,a+y, {-1,0,0}, color,type);
        quad(a+x,a+x+z,b,a+x+y, {1,0,0}, color,type);
    }

    void makeLamp(Grid g, const Cell& cell) {
        const auto c = center(g);
        const float h = (cell.north + cell.south) / 2.0f + ceilingHeight;
        float hx = .33f, hz = .67f;
        if (cell.zone == 0 || cell.zone == 2 || cell.zone == 7) std::swap(hx, hz);
        if (cell.north != cell.south) {
            const float low = std::min(cell.north, cell.south) + ceilingHeight;
            for (const float side : {-1.0f, 1.0f}) {
                const float px = c.x + side * (hx - .09f);
                box({px - .025f, low - .04f, c.y - .17f},
                    {px + .025f, h + .24f, c.y - .11f}, {.30f,.29f,.23f}, METAL);
            }
        }
        const float base = cell.north == cell.south ? h - .08f : h - .37f;
        box({c.x - hx, base, c.y - hz}, {c.x + hx, base + .12f, c.y + hz},
            {.38f, .36f, .27f}, METAL);
        quad({c.x - hx + .055f, base - .004f, c.y - hz + .055f},
             {c.x + hx - .055f, base - .004f, c.y - hz + .055f},
             {c.x + hx - .055f, base - .004f, c.y + hz - .055f},
             {c.x - hx + .055f, base - .004f, c.y + hz - .055f},
             {0,-1,0}, lampColor(cell), LAMP);
    }

    static std::string_view wallLabel(const Layout& layout, Grid g, std::size_t side) {
        if (g == layout.runs[1].first && side == 0) return "RAMP >";
        if (g == layout.runs[2].first && side == 3) return "LEVEL B";
        if (g == layout.runs[7].second && side == 0) return "RETURN";
        if (g == layout.runs[9].second && side == 2) return "SERVICE";
        if (g == layout.runs[10].second && side == 1) return "B-07";
        return {};
    }

    void makeWall(Vec3 a, Vec3 b, const Cell& cell, std::string_view label, unsigned hash) {
        const auto along = (b - a) / cellWidth;
        const Vec3 inward(-along.z, 0, along.x);
        auto point = [&](float u, float y, float depth) {
            return a + along * u + Vec3(0, y, 0) + inward * depth;
        };
        auto panel = [&](float x0, float y0, float x1, float y1, float depth, Vec3 color,
                         Material type) {
            quad(point(x0,y0,depth), point(x1,y0,depth), point(x1,y1,depth),
                 point(x0,y1,depth), inward, color, type, x1 - x0, y1 - y0);
        };
        const Vec3 base = cell.zone == 3 ? Vec3(.53f, .54f, .39f) :
            cell.zone == 7 ? Vec3(.49f, .51f, .38f) :
            cell.zone == 6 ? Vec3(.64f, .56f, .34f) : Vec3(.74f, .66f, .42f);
        panel(0, 0, cellWidth, ceilingHeight, 0, base, WALL);
        panel(0, .0f, cellWidth, .106f, .03f, {.24f, .21f, .133f}, METAL);
        panel(0, .106f, cellWidth, .128f, .034f, {.43f, .38f, .24f}, METAL);
        panel(0, ceilingHeight - .045f, cellWidth, ceilingHeight, .018f,
              {.39f, .34f, .24f}, METAL);
        if (label == "B-07") {
            panel(.96f,.13f,2.39f,2.51f,.046f,{.19f,.22f,.17f},METAL);
            panel(1.03f,.15f,2.32f,2.45f,.051f,{.46f,.47f,.33f},METAL);
            panel(2.10f,1.04f,2.25f,1.07f,.058f,{.15f,.17f,.13f},METAL);
            panel(1.57f,2.56f,1.78f,2.62f,.049f,{.41f,.87f,.69f},LAMP);
        }
        if (!label.empty()) {
            constexpr float size = .022f;
            const float textWidth = static_cast<float>(label.size() * 6 - 1) * size;
            const float left = (cellWidth - textWidth) / 2.0f;
            const float signDepth = label == "B-07" ? .058f : .034f;
            panel(left - .13f, 1.69f, left + textWidth + .13f, 2.02f, signDepth,
                  {.27f, .25f, .18f}, METAL);
            panel(left - .11f, 1.71f, left + textWidth + .11f, 2.00f, signDepth + .006f,
                  {.75f, .70f, .51f}, INK);
            for (std::size_t i = 0; i < label.size(); ++i) {
                const auto rows = glyph(label[i]);
                for (int row = 0; row < 7; ++row) {
                    for (int col = 0; col < 5; ++col) {
                        if ((rows[row] & (16u >> col)) == 0) continue;
                        const float x = left + static_cast<float>(i * 6 + col) * size;
                        const float y = 1.93f - static_cast<float>(row) * size;
                        panel(x, y, x + size * .97f, y + size * .97f, signDepth + .011f,
                              {.105f, .11f, .075f}, INK);
                    }
                }
            }
        } else if (cell.north == cell.south && (hash % 13 == 0)) {
            panel(1.16f,.33f,2.19f,.56f,.034f,{.36f,.33f,.22f},METAL);
            for (int i = 0; i < 5; ++i) {
                const float y = .36f + .034f * i;
                panel(1.21f,y,2.14f,y + .012f,.041f,{.14f,.15f,.10f},INK);
            }
        }
    }
};
