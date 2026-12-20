#include "ui.hpp"
#include <random>
// Engraved seals, drawn in local coordinates. Shared by tablets and merchant stalls.
void emblem(float x, float y, float size, int id, Color c) {
    float k = size / 16;
    auto l = [&](float a, float b, float d, float e) {
        stroke(x + a * k, y + b * k, x + d * k, y + e * k, c, 2 * k);
    };
    auto circle = [&](float a, float b, float r) {
        DrawRing({x + a * k, y + b * k}, (r - 1) * k, (r + 1) * k, 0, 360, 36, c);
    };
    switch (id) {
    case 0:
        sun(x, y, size, c);
        break;
    case 1:
        l(0, -15, 3, 4);
        l(0, -15, -3, 4);
        l(-8, 4, 8, 4);
        l(0, 4, 0, 13);
        l(-3, 13, 3, 13);
        break;
    case 2:
        for (int i : {-1, 1}) {
            l(0, -12, i * 11, -8);
            l(i * 11, -8, i * 9, 5);
            l(i * 9, 5, 0, 14);
        }
        l(0, -10, 0, 11);
        l(-8, -4, 8, -4);
        break;
    case 3:
        circle(0, 0, 8);
        l(-14, 0, 14, 0);
        l(0, -14, 0, 14);
        circle(0, 0, 3);
        break;
    case 4:
        l(-10, -10, 10, 10);
        l(-6, 10, -10, -10);
        l(-6, 10, 10, 10);
        l(-12, 12, 9, -9);
        l(9, -9, 3, -9);
        l(9, -9, 9, -3);
        break;
    case 5:
        for (int i : {-1, 1}) {
            l(-11, i * 8, 11, i * 8);
            l(-11, i * 8, -11, i * 12);
            l(11, i * 8, 11, i * 12);
            l(i * 8, -8, i * 8, 8);
        }
        l(-5, -3, 4, -3);
        l(-5, 2, 2, 2);
        break;
    case 17: // Nomad: walking stick, knotted sling and bindle
        l(-10, 14, 8, -15);
        l(-8, 14, 10, -15);
        l(4, -8, 12, -6);
        l(4, -8, 2, -13);
        l(6, -7, 1, 2);
        l(6, -7, 14, 2);
        l(1, 2, 3, 7);
        l(3, 7, 11, 8);
        l(11, 8, 14, 2);
        l(6, -5, 6, 0);
        l(8, -5, 10, 0);
        break;
    case 6:
        l(-11, -6, 11, -6);
        l(-11, -6, -11, 11);
        l(11, -6, 11, 11);
        l(-11, 11, 11, 11);
        l(-6, -6, -6, -12);
        l(6, -6, 6, -12);
        l(-6, -12, 6, -12);
        l(-11, 1, 11, 1);
        l(0, 0, 0, 5);
        break;
    case 7:
        circle(0, 4, 9);
        l(-4, -4, -4, -11);
        l(4, -4, 4, -11);
        l(-6, -11, 6, -11);
        l(-8, 3, 8, 3);
        break;
    case 8:
        for (int i : {-1, 1}) {
            l(-14, 0, 0, i * 8);
            l(14, 0, 0, i * 8);
        }
        circle(0, 0, 4);
        break;
    case 9:
        for (int i : {-1, 1}) {
            l(i * 12, -5, 0, -13);
            l(i * 12, -5, 0, 14);
            l(i * 12, -5, 0, 0);
            l(0, -13, i * 5, -5);
            l(i * 5, -5, 0, 14);
        }
        break;
    case 10:
        circle(0, -7, 6);
        l(0, -1, 0, 14);
        l(-10, 1, 10, 1);
        break;
    case 12: // Pinions
        for (int i : {-1, 1}) {
            l(0, 1, i * 15, -10);
            for (int j = 0; j < 3; j++)
                l(i * (15 - 3 * j), -10 + 6 * j, i * (11 - 3 * j), 1 + 5 * j);
            l(0, 1, i * 4, 11);
        }
        break;
    case 13: // Fangs
        l(-13, -9, 13, -9);
        for (int i : {-1, 1}) {
            l(i * 12, -9, i * 8, 12);
            l(i * 8, 12, i * 4, -9);
            l(0, -2, i * 4, -9);
        }
        break;
    case 14: // Flame
        l(3, -15, -4, -3);
        l(-4, -3, -8, -7);
        l(-8, -7, -11, 4);
        l(-11, 4, 0, 14);
        l(0, 14, 10, 5);
        l(10, 5, 3, -15);
        l(0, 14, 1, 2);
        break;
    case 15: // Water
        for (int j : {-7, 0, 7})
            for (int i = -14; i < 14; i++)
                l(i, j + 3 * sin(i * .3), i + 1, j + 3 * sin((i + 1) * .3));
        break;
    case 16: // Stone mask
        for (int i : {-1, 1}) {
            l(0, -13, i * 12, -8);
            l(i * 12, -8, i * 9, 9);
            l(i * 9, 9, 0, 14);
            l(i * 8, -4, i * 3, -2);
            l(i * 5, 6, 0, 6);
        }
        break;
    case 11:
        for (int i : {-1, 1}) {
            l(0, 11, i * 12, -9);
            l(i * 12, -9, i * 10, 4);
            l(i * 10, 4, 0, 11);
            l(0, 2, i * 5, -11);
            l(0, 11, 0, 15);
        }
        break;
    }
}
void UI::scrollwork(float top, float bottom) {
    R r{12, top, w - 24, bottom - top};
    box(r, paper);
    DrawTexturePro(grain, {0, 0, r.width, r.height}, r, {}, 0, Fade(WHITE, .47f));
    for (int i = 0; i < 27; i++) {
        Color shade = Fade(ochre, .46f * powf(1 - i / 27.f, 2));
        for (float x : {r.x + i, r.x + r.width - 1 - i})
            box({x, top, 1, r.height}, shade);
        for (float y : {top + i, bottom - 1 - i})
            rule(r.x, y, r.width, shade);
    }
    // Vine borders and rolled parchment, with wooden spindles and brass caps.
    for (int side : {-1, 1}) {
        float x = side == -1 ? 23 : w - 23;
        for (int k = 0; k < 3; k++)
            box({x + (k - 1) * 7, top, k == 1 ? 1.5f : 1, r.height}, Fade(ochre, .6f));
        for (float y = top + 19; y < bottom - 13; y += 25) {
            diamond(x, y, 5, ochre);
            diamond(x, y, 2, gold);
            for (float sign : {-1.f, 1.f})
                stroke(x, y + 10, x + 6 * sign, y + 4, ochre, 1.8);
        }
    }
    for (float y : {top, bottom}) {
        for (int i = -13; i <= 13; i++) {
            float u = clamp(1.f - fabsf(i + 4) / 16.f, 0.f, 1.f);
            rule(4, y + i, w - 8, ColorLerp(deep, ochre, u));
            rule(35, y + i, w - 70, ColorLerp(ochre, cream, u));
        }
        for (int side : {-1, 1}) {
            float x = side == -1 ? 23 : w - 23;
            for (int n : {-12, -4, 4, 12}) {
                box({x + n - 3, y - 15, 6, 30}, night);
                box({x + n - 2, y - 14, 4, 28}, gold);
                box({x + n - 2, y + 5, 4, 8}, ochre);
            }
            for (int i = 0; i < 5; i++)
                box({x - side * (18 + i * 3), y - 12, 1, 24}, line);
        }
        for (int i = 0; i < 7; i++)
            diamond(w / 2 + (i - 3) * 16, y, i == 3 ? 8 : 3, ochre);
    }
}
void wingedSun(float x, float y, float length) {
    for (int side : {-1, 1}) {
        for (int i = 0; i < 12; i++) {
            float u = i / 12.f, a = x + side * (length * (.16f + u * .82f)), b = y - length * (.03f + .09f * u);
            stroke(a, b, a - side * length * .09f, b + length * (.22f - .12f * u), gold, length * .049f);
            stroke(a, b, a - side * length * .09f, b + length * (.15f - .1f * u), ochre, length * .022f);
        }
        stroke(x, y, x + side * length, y - length * .14f, gold, 2);
    }
    DrawCircleV({x, y}, length * .18, ochre);
    DrawCircleV({x, y}, length * .14, gold);
    diamond(x, y, length * .08, night);
}
void UI::init() {
    std::mt19937 rng(723);
    Image img = GenImageColor(512, 512, WHITE);
    for (int y = 0; y < 512; y++) {
        int fiber = rng() % 24;
        for (int x = 0; x < 512; x++) {
            int v = clamp(int(177 + fiber + rng() % 56) +
                              int(9 * sin(x * .049 + y * .012) + 8 * sin(y * .0614) + 7 * sin(x * .196)),
                          100, 255);
            ImageDrawPixel(&img, x, y, Color{72, 33, 7, (unsigned char)(255 - v)});
        }
    }
    grain = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureWrap(grain, TEXTURE_WRAP_REPEAT);
    int i = 0;
    vector<int> points;
    for (int ch = 32; ch <= 126; ch++)
        points.push_back(ch);
    for (int ch = 160; ch < 256; ch++)
        points.push_back(ch);
    for (int ch : {0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2026})
        points.push_back(ch);
    for (auto name : {"LiberationSans-Regular", "LiberationSans-Bold", "LiberationSerif-Bold"}) {
        auto path = ruleDataDirectory() + "/fonts/" + name + ".ttf";
        fonts[i] = LoadFontEx(path.c_str(), 80, points.data(), points.size());
        SetTextureFilter(fonts[i++].texture, TEXTURE_FILTER_BILINEAR);
    }
}
void UI::unload() {
    UnloadTexture(grain);
    for (auto font : fonts)
        UnloadFont(font);
}
void UI::begin() {
    // One point per pixel at Full HD. Keep pointer, clipping and drawing in
    // the same coordinate system even while resizing or changing UI zoom.
    float pixelsX = max(1, GetScreenWidth()), pixelsY = max(1, GetScreenHeight());
    scale = zoom * min(pixelsX / 1920.f, pixelsY / 1080.f);
    w = pixelsX / scale;
    h = pixelsY / scale;
    auto pointer = GetMousePosition();
    mouse = {pointer.x / scale, pointer.y / scale};
    clip = {0, 0, w, h};
    if (IsMouseButtonPressed(0)) {
        press = mouse;
        resetFocus();
    }
    clicked = false;
    tip.clear();
    n = 0;
    typing = false;
    if (IsKeyPressed(KEY_TAB) && last) {
        input.clear();
        tab = (tab + (IsKeyDown(KEY_LEFT_SHIFT) ? last - 1 : 1)) % last;
    }
    cursor = MOUSE_CURSOR_DEFAULT;
    BeginDrawing();
    ClearBackground(deep);
    BeginMode2D({{0, 0}, {0, 0}, 0, scale});
}
void UI::end() {
    if (cursor != lastCursor)
        SetMouseCursor(lastCursor = cursor);
    last = n;
    if (tab >= n)
        tab = -1;
    if (!drag.empty())
        tip = dragLabel;
    if (tip != previousTip) {
        previousTip = tip;
        hoveredSince = GetTime();
    }
    if (!tip.empty() && (!drag.empty() || GetTime() - hoveredSince > .35)) {
        float tw = min(380.f, width(tip, 15) + 30);
        Flow f{clamp(mouse.x + 12, 12.f, w - tw - 10), clamp(mouse.y + 22, 10.f, h - 155), tw};
        float y = f.y;
        // Measure the same wrapped lines before painting the floating explanation.
        istringstream in(tip);
        string word, row;
        int lines = 1;
        while (in >> word) {
            if (width(row + " " + word, 15) > tw - 24) {
                ++lines;
                row.clear();
            }
            row += word + " ";
        }
        float height = lines * 21 + 22;
        f.y = y = clamp(y, 4.f, max(4.f, h - height - 5));
        card({f.x, y, tw, height}, deep, gold);
        f.x += 12;
        f.w -= 24;
        f.y += 9;
        paragraph(f, tip, cream, 15);
    }
    if (IsMouseButtonReleased(0)) {
        drag.clear();
        armed.clear();
    }
    EndMode2D();
    EndDrawing();
}
static void popChar(string& s) {
    if (s.empty())
        return;
    size_t i = s.size() - 1;
    while (i > 0 && (s[i] & 0xc0) == 0x80)
        --i;
    s.resize(i);
}
void UI::text(string s, float x, float y, float size, Color color, int font, float maxW, float align) {
    if (maxW <= 0)
        return;
    if (width(s, size, font) > maxW) {
        while (!s.empty() && width(s + "...", size, font) > maxW)
            popChar(s);
        s += "...";
    }
    if (contrast && ColorIsEqual(color, dim))
        color = ink;
    DrawTextEx(fonts[font], s.c_str(), {roundf(x - align * width(s, size, font)), roundf(y)}, size, 0, color);
}
void UI::small(Flow& f, string s) {
    for (auto& c : s)
        c = toupper((unsigned char)c);
    f.y += 7;
    text(s, f.x, f.y, 13, ochre, 1, f.w);
    f.y += 24;
}
void UI::paragraph(Flow& f, const string& s, Color c, float size, bool measureOnly) {
    istringstream in(s);
    string word, row;
    auto draw = [&]() {
        if (!measureOnly)
            text(row, f.x, f.y, size, c, 0, f.w);
        f.y += size + 6;
        row.clear();
    };
    while (in >> word) {
        if (!row.empty() && width(row + " " + word, size) > f.w)
            draw();
        if (!row.empty())
            row += ' ';
        row += word;
    }
    if (!row.empty())
        draw();
    f.y += 6;
}
bool UI::action(R r, string hint, bool enabled, string payload, string label) {
    if (!active || !CheckCollisionRecs(r, clip))
        return false;
    bool hover = hit(r);
    if (hover) {
        if (!hint.empty())
            tip = hint;
        if (enabled)
            cursor = MOUSE_CURSOR_POINTING_HAND;
    }
    if (!enabled)
        return false;
    bool focus = n++ == tab;
    if (focus)
        DrawRectangleLinesEx({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 2, ochre);
    if (!payload.empty()) {
        if (hover && IsMouseButtonPressed(0)) {
            armed = payload;
            dragLabel = label;
        }
        if (armed == payload && IsMouseButtonDown(0) && hypotf(mouse.x - press.x, mouse.y - press.y) > 6)
            drag = armed;
    }
    if (!clicked && ((hover && IsMouseButtonReleased(0) && CheckCollisionPointRec(press, r) && drag.empty()) ||
                     (focus && IsKeyPressed(KEY_ENTER)))) {
        clicked = true;
        return true;
    }
    return false;
}
bool UI::button(R r, string s, int style, string hint, bool enabled) {
    bool hot = hit(r) && enabled;
    Color bg = style == 1 ? oxblood : style == 2 ? honey : style == 3 ? night : style == 4 ? gold : cream;
    Color fg = style == 1 || style == 3 ? cream : style == 2 ? oxblood : ink;
    if (!enabled) {
        bg = sand;
        fg = dim;
    }
    if (hot)
        bg = ColorBrightness(bg, style == 1 || style == 3 ? .15f : -.06f);
    card(r, bg, hot ? ochre : style == 1 || style == 2 ? oxblood : style == 3 ? Fade(gold, .3f) : line);
    if (r.width > 80 && (style == 1 || style == 3 || style == 4)) {
        for (float x : {r.x + 6, r.x + r.width - 6})
            diamond(x, r.y + r.height / 2, 2.5f, style == 4 ? ochre : gold);
    }
    center(r, s, fg, 16, 2);
    return action(r, hint.empty() && width(s, 15, 1) > r.width - 12 ? s : hint, enabled);
}
bool UI::dropdown(R r, string label, string hint, bool enabled) {
    bool choose = button(r, "", enabled ? 3 : 0, hint.empty() ? label : hint, enabled);
    text(label.empty() ? "Choose..." : label, r.x + 18, r.y + r.height / 2 - 10, 17, enabled ? cream : dim, 2,
         r.width - 54);
    arrow(r.x + r.width - 21, r.y + r.height / 2, true, enabled ? gold : dim);
    return choose;
}
bool UI::field(R r, string id, string& s, string placeholder) {
    bool on = active && input == id;
    card(r, cream, on ? oxblood : line);

    if (action(r)) {
        input = id;
        selectText = false;
        tab = -1;
        on = true;
    }
    if (hit(r))
        cursor = MOUSE_CURSOR_IBEAM;
    string old = s;
    if (on) {
        typing = true;
        if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_A))
            selectText = true;
        if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_V)) {
            if (auto value = GetClipboardText()) {
                if (selectText)
                    s.clear();
                selectText = false;
                s += value;
            }
        }
        for (int c = GetCharPressed(); c; c = GetCharPressed())
            if (c >= 32) {
                if (selectText)
                    s.clear();
                selectText = false;
                int len;
                auto bytes = CodepointToUTF8(c, &len);
                s.append(bytes, len);
            }
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
            if (selectText)
                s.clear();
            else
                popChar(s);
            selectText = false;
        }
        if (IsKeyPressed(KEY_ENTER))
            input.clear();
    }
    string show = s;
    if (on) {
        if (selectText)
            box({r.x + 7, r.y + 5, min(r.width - 16, width(s, 18) + 10), r.height - 10}, honey);
        else if (fmod(GetTime(), 1) < .55)
            show += "|";
        while (!show.empty() && width(show, 18) > r.width - 22) {
            show.erase(0, 1);
            while (!show.empty() && (show[0] & 0xc0) == 0x80)
                show.erase(0, 1);
        }
    }
    text(show.empty() ? placeholder : show, r.x + 11, r.y + r.height / 2 - 10, 18, show.empty() ? dim : ink, 0,
         r.width - 20);
    return old != s;
}
bool UI::step(Flow& f, string label, int& value, int lo, int hi, string unit, string atLimit) {
    auto r = f.row(34, 6);
    float x = r.x + r.width - 137;
    text(label, r.x, r.y + 8, 16, ink, 0, r.width - 141);
    int old = value;
    if (button({x, r.y, 32, 34}, "-", 0, "Decrease " + label, value > lo))
        --value;
    center({x + 32, r.y, 73, 34}, to_string(value) + unit, oxblood);
    if (button({x + 105, r.y, 32, 34}, "+", 0, value >= hi && !atLimit.empty() ? atLimit : "Increase " + label,
               value < hi))
        ++value;
    return value != old;
}
void UI::scissor(R r) const {
    int x = floorf(r.x * scale), y = floorf(r.y * scale);
    BeginScissorMode(x, y, ceilf((r.x + r.width) * scale) - x, ceilf((r.y + r.height) * scale) - y);
}
Flow UI::panel(string id, R r) {
    area = id;
    auto& a = scroll[id];
    a.max = max(0.f, a.content - r.height);
    clip = r;
    if (hit(r)) {
        a.offset -= GetMouseWheelMove() * 49;
        if (input.empty()) {
            if (IsKeyPressed(KEY_HOME))
                a.offset = 0;
            if (IsKeyPressed(KEY_END))
                a.offset = a.max;
            if (IsKeyPressed(KEY_PAGE_DOWN))
                a.offset += r.height * .8f;
            if (IsKeyPressed(KEY_PAGE_UP))
                a.offset -= r.height * .8f;
        }
    }
    if (a.max > 0) {
        float bh = max(26.f, r.height * r.height / (r.height + a.max)), track = r.height - bh;
        if (hit({r.x + r.width - 10, r.y, 10, r.height}) && IsMouseButtonPressed(0)) {
            bar = id;
            barY = bh / 2;
        }
        if (bar == id && IsMouseButtonDown(0))
            a.offset = (mouse.y - r.y - barY) * a.max / track;
        if (!IsMouseButtonDown(0))
            bar.clear();
        a.offset = clamp(a.offset, 0.f, a.max);
        box({r.x + r.width - 5, r.y, 4, r.height}, sand);
        box({r.x + r.width - 6, r.y + a.offset / a.max * track, 6, bh}, ochre);
    } else
        a.offset = 0;
    scissor(r);
    start = r.y - a.offset;
    return {r.x + 3, start + 3, r.width - 16};
}
void UI::finish(Flow f) {
    EndScissorMode();
    // A click may end a mutable list early. Measure after the next complete layout.
    if (!clicked)
        scroll[area].content = f.y - start + 8;
    clip = {0, 0, w, h};
}
