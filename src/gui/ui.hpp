#pragma once
#include "thaumaturge/session.hpp"
#include "thaumaturge/serialization.hpp"
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <sstream>
#include <iomanip>
using namespace thaumaturge;
using namespace std;
using R = Rectangle;
using V = Vector2;
using S = Section;
inline Color ink = {58, 33, 21, 255}, night = {62, 32, 24, 255}, deep = {32, 19, 19, 255}, dim = {97, 66, 44, 255},
             gold = {239, 188, 92, 255}, ochre = {126, 57, 21, 255}, paper = {226, 194, 137, 255},
             cream = {255, 233, 187, 255}, sand = {207, 166, 108, 255}, line = {156, 108, 63, 255},
             oxblood = {101, 29, 24, 255}, honey = {244, 208, 140, 255}, red = {142, 27, 16, 255};
const Options pages = {"Race & Attributes", "Class", "Traits & Skills", "Thaumaturgy", "Equipment", "Review"};
void wingedSun(float x, float y, float length);
const Options stats = {"Focus", "Endurance", "Intelligence", "Speed", "Will", "Strength"};
// Keep source citations in engine diagnostics and exports, not player-facing prompts.
inline string playerMessage(string s) {
    for (auto prefix : {" (Rules.pdf p.", " (Rules.pdf pp.", " (p. ", " (pp. "}) {
        size_t from;
        while ((from = s.find(prefix)) != string::npos) {
            auto end = s.find(')', from);
            if (end == string::npos)
                break;
            s.erase(from, end - from + 1);
        }
    }
    return s;
}
inline string pretty(string v) {
    bool cap = true;
    for (auto& c : v) {
        if (c == '_' || c == '.')
            c = ' ';
        else if (cap && c >= 'a' && c <= 'z')
            c -= 32;
        cap = c == ' ';
    }
    return v;
}
inline string join(const Options& list, string sep = "  /  ") {
    string s;
    for (auto& x : list) {
        if (!s.empty())
            s += sep;
        s += pretty(x);
    }
    return s;
}
inline bool contains(const Options& list, const string& s) {
    return find(list.begin(), list.end(), s) != list.end();
}
inline bool matches(string s, string query) {
    for (auto& c : s)
        c = tolower((unsigned char)c);
    for (auto& c : query)
        c = tolower((unsigned char)c);
    return s.find(query) != string::npos;
}
inline string ep(long long n) {
    ostringstream out;
    out << fixed << setprecision(n % 840 ? 2 : 0) << n / double(EncumbranceSubunitsPerEp);
    return out.str();
}
inline string countOf(int n, int limit) {
    return to_string(n) + " / " + to_string(limit);
}
inline void box(R r, Color c) {
    DrawRectangleRec(r, c);
}
inline void rule(float x, float y, float w, Color c) {
    box({x, y, w, 1}, c);
}
inline Texture2D grain{};
inline void card(R r, Color fill, Color edge) {
    box({r.x + 1, r.y + 2, r.width, r.height}, Fade(deep, .25f));
    box(r, fill);
    DrawTexturePro(grain, {r.x, r.y, r.width, r.height}, r, {}, 0, Fade(WHITE, .24f));
    DrawRectangleLinesEx(r, 1, edge);
    rule(r.x + 1, r.y + 1, r.width - 2, Fade(cream, .46f));
    rule(r.x + 1, r.y + r.height - 2, r.width - 2, Fade(deep, .25f));
}
inline void arrow(float x, float y, bool open, Color c) {
    if (open)
        DrawTriangle({x - 6, y - 3}, {x, y + 4}, {x + 6, y - 3}, c);
    else
        DrawTriangle({x - 3, y - 6}, {x - 3, y + 6}, {x + 4, y}, c);
}
void emblem(float x, float y, float size, int id, Color c);
void insignia(float x, float y, float radius, string_view id, Color color);
inline void stroke(float x, float y, float a, float b, Color c, float t = 1.5f) {
    DrawLineEx({x, y}, {a, b}, t, c);
}
inline void diamond(float x, float y, float size, Color c) {
    DrawPoly({x, y}, 4, size, 0, c);
}
inline void sun(float x, float y, float radius, Color color) {
    for (int i = 0; i < 24; i++) {
        float a = i * PI / 12, cs = cosf(a), sn = sinf(a), l = i % 2 ? radius * .79f : radius;
        stroke(x + radius * .57f * cs, y + radius * .57f * sn, x + cs * l, y + sn * l, color);
    }
    DrawCircleLinesV({x, y}, radius * .43f, color);
    diamond(x, y, radius * .28f, color);
}
inline void gauge(R r, float fraction, Color color, Color bg = sand) {
    box(r, bg);
    box({r.x, r.y, r.width * clamp(fraction, 0.f, 1.f), r.height}, color);
}
struct Flow {
    float x, y, w;
    R row(float h = 40, float gap = 8) {
        R r{x, y, w, h};
        y += h + gap;
        return r;
    }
};
struct Scroll {
    float offset = 0, max = 0, content = 0;
};
struct UI {
    Font fonts[3]{};
    float scale = 1, w = 0, h = 0, zoom = 1;
    V mouse{}, press{};
    bool active = true, clicked = false, typing = false, selectText = false, contrast = false, still = false;
    string input, tip, drag, dragLabel, armed, previousTip;
    double hoveredSince = 0;
    int cursor = 0, lastCursor = -1;
    int tab = -1, n = 0, last = 0;
    R clip{};
    map<string, Scroll> scroll;
    string area, bar;
    float start = 0, barY = 0;
    void init();
    void unload();
    void begin();
    void end();
    bool hit(R r) const {
        return active && CheckCollisionPointRec(mouse, clip) && CheckCollisionPointRec(mouse, r);
    }
    float width(const string& s, float size = 16, int font = 0) const {
        return MeasureTextEx(fonts[font], s.c_str(), size, 0).x;
    }
    void text(string s, float x, float y, float size, Color color, int font = 0, float maxW = 9999,
              float align = 0);
    void center(R r, const string& s, Color c, float size = 16, int font = 1) {
        text(s, r.x + r.width / 2, r.y + (r.height - size) / 2 - 1, size, c, font, r.width - 12, .5f);
    }
    void small(Flow& f, string s);
    void paragraph(Flow& f, const string& s, Color c = dim, float size = 16, bool measureOnly = false);
    bool action(R r, string hint = "", bool enabled = true, string payload = "", string label = "");
    bool button(R r, string s, int style = 0, string hint = "", bool enabled = true);
    bool dropdown(R r, string label, string hint = "", bool enabled = true);
    void scrollwork(float top, float bottom);
    bool field(R r, string id, string& s, string placeholder = "");
    bool step(Flow& f, string label, int& value, int lo, int hi, string unit = "", string atLimit = "");
    void scissor(R r) const;
    Flow panel(string id, R r);
    void finish(Flow f);
    void resetFocus() {
        tab = -1;
        input.clear();
        armed.clear();
    }
};
