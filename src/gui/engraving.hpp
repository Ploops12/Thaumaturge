#pragma once
#include <charconv>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace icon_catalog {
struct Point {
    float x, y;
};
struct Stroke {
    Point from, to;
    float radius = 0; // Positive: ring; negative: solid dot.
};
using Engraving = std::vector<Stroke>;

// Flatten the curves once, not on each frame. This also lets catalog tests
// compare the resulting linework without a window or graphics context.
inline Engraving engrave(std::string_view source) {
    Engraving result;
    auto skip = [&] {
        while (source.starts_with(' '))
            source.remove_prefix(1);
    };
    auto number = [&]() {
        skip();
        int n;
        const auto [end, ec] = std::from_chars(source.data(), source.data() + source.size(), n);
        if (ec != std::errc{} || n < -4 || n > 20)
            throw std::invalid_argument("Invalid seal coordinate");
        source.remove_prefix(end - source.data());
        return float(n);
    };
    auto point = [&]() { return Point{number(), number()}; };
    bool mirror = false, started = false;
    Point pen{};
    auto line = [&](Point next) {
        if (pen.x == next.x && pen.y == next.y)
            return;
        result.push_back({pen, next});
        if (mirror && (pen.x != 8 || next.x != 8))
            result.push_back({{16 - pen.x, pen.y}, {16 - next.x, next.y}});
        pen = next;
    };
    skip();
    while (!source.empty()) {
        char op = source.front();
        if (op >= 'A' && op <= 'Z')
            source.remove_prefix(1);
        else
            op = 'L';
        if (op == 'M' || op == 'S') {
            pen = point();
            mirror = op == 'S';
            started = true;
        } else if (op == 'O' || op == 'D') {
            auto center = point();
            result.push_back({center, center, op == 'O' ? number() : -0.8f});
            started = false;
        } else if (started && op == 'L') {
            line(point());
        } else if (started && op == 'Q') {
            const auto start = pen, control = point(), end = point();
            for (int i = 1; i <= 8; ++i) {
                float t = i / 8.f, u = 1 - t;
                line({u * u * start.x + 2 * u * t * control.x + t * t * end.x,
                      u * u * start.y + 2 * u * t * control.y + t * t * end.y});
            }
        } else
            throw std::invalid_argument("Invalid seal command");
        skip();
    }
    return result;
}
} // namespace icon_catalog
