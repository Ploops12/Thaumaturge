#include "ui.hpp"
#include "icon_catalog.hpp"
#include "engraving.hpp"

using namespace icon_catalog;
namespace {
const Engraving& linework(string_view id) {
    static map<string, Engraving, less<>> cache;
    if (auto found = cache.find(id); found != cache.end())
        return found->second;
    // Do not retain an unbounded history of user-created designs.
    if (cache.size() >= 2048)
        cache.clear();
    auto drawing = drawings.find(id);
    auto glyph = drawing == drawings.end() ? engrave(inscription(id)) : engrave(drawing->second);
    return cache.emplace(id, move(glyph)).first->second;
}
} // namespace

void insignia(float x, float y, float radius, string_view id, Color color) {
    id = motifFor(id);
    if (auto it = traditional.find(id); it != traditional.end()) {
        emblem(x, y, radius, it->second, color);
        return;
    }
    if (int count = sizeTally(id)) {
        id = id.substr(0, id.rfind('_'));
        for (int i = 0; i < count; ++i) {
            float px = x + (i - (count - 1) * .5f) * radius * .23f;
            stroke(px, y + radius * .65f, px, y + radius * .94f, color, 1.35f);
        }
        y -= radius * .21f;
        radius *= .8f;
    }
    float k = radius / 8.f, weight = max(1.1f, k);
    auto place = [&](Point p) { return V{x + (p.x - 8) * k, y + (p.y - 8) * k}; };
    for (const auto& mark : linework(id)) {
        V a = place(mark.from);
        if (mark.radius > 0)
            DrawRing(a, k * mark.radius - weight / 2, k * mark.radius + weight / 2, 0, 360, 28, color);
        else if (mark.radius < 0)
            DrawCircleV(a, -mark.radius * k, color);
        else {
            V b = place(mark.to);
            // Slightly overlap the ends so angled joins stay closed at 18 px.
            float scale = weight * .28f / hypotf(b.x - a.x, b.y - a.y);
            float dx = (b.x - a.x) * scale, dy = (b.y - a.y) * scale;
            DrawLineEx({a.x - dx, a.y - dy}, {b.x + dx, b.y + dy}, weight, color);
        }
    }
}
