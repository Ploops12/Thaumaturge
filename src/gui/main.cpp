#include "app.hpp"
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

void App::go(S s) {
    if (s > b.frontier()) {
        flash("Complete " + pages[int(b.frontier())] + " first.");
        return;
    }
    page = s;
    until = 0;
    search.clear();
    resetFocus();
    scroll.clear();
    owned = -1;
}
void App::change(CreationPlan next) {
    session.commit(move(next));
    dirty = true;
    if (owned >= int(p.gear.size()))
        owned = -1;
}
void App::history(bool redo) {
    if (draft) {
        auto& from = redo ? redos : edits;
        auto& to = redo ? edits : redos;
        if (!from.empty()) {
            to.push_back(*draft);
            draft = from.back();
            from.pop_back();
        }
    } else {
        editingDesign = -1;
        if (redo)
            session.redo();
        else
            session.undo();
        dirty = true;
        owned = -1;
        shopId.clear();
        material.clear();
        flavor.clear();
        if (page > b.frontier())
            go(b.frontier());
    }
    resetFocus();
}
void App::picker(string t, Options list, string current, function<void(string)> onPick) {
    title = t;
    disabledChoices.clear();
    options = move(list);
    selected = current;
    pickAction = move(onPick);

    modal = "picker";
    scroll["options"] = {};
    resetFocus();
}
void App::confirm(string prompt, function<void()> onYes) {
    modal = "confirm";
    title = prompt;
    accept = move(onYes);
    resetFocus();
}
void App::exportDialog() {
    if (!b.ready() || page != S::Review) {
        go(b.frontier());
        if (!b.ready())
            flash("Complete " + pages[int(page)] + " before exporting.");
        return;
    }
    string name = p.name;
    for (auto& ch : name)
        if (!isalnum((unsigned char)ch) && ch != '-' && ch != '_')
            ch = '_';
    exportError.clear();
    file = (fs::current_path() / (name + ".json")).string();
    modal = "export";
    resetFocus();
}
void App::writeFile() {
    try {
        string err;
        if (!validateCharacterCreation(c, b.spent, err))
            throw runtime_error(err);
        auto data = serialize(c);
        fromJsonValidated(toJson(c));
        ofstream out;
        out.exceptions(ios::failbit | ios::badbit);
        out.open(file);
        out << data << '\n';
        out.close();
        dirty = false;
        flash("Exported " + file);
    } catch (const exception& e) {
        exportError = "Export failed. Check the path and permissions. " + string(e.what());
        modal = "export";
    }
}
void App::dialog() {
    active = true;
    box({0, 0, w, h}, Fade(deep, .67f));
    bool list = modal == "picker";
    float mw = list ? 820 : modal == "settings" ? 490 : 660, mh = modal == "settings" ? 285 : 174;
    vector<pair<string, float>> rows;
    if (list) {
        mh = 72;
        for (auto& id : options) {
            auto desc = describeOption(id);
            Flow check{0, 25, mw - 36 - 16 - 50};
            paragraph(check, desc, ink, 17, true);
            float height = max(51.f, check.y + 7);
            rows.emplace_back(desc, height);
            mh += height + 4;
        }
        mh = min(mh, h - 180);
    } else if (modal == "confirm") {
        Flow measure{0, 0, mw - 36};
        paragraph(measure, title, ink, 17, true);
        mh = max(143.f, measure.y + 118);
    }
    R panelBox{(w - mw) / 2, (h - mh) / 2, mw, mh};
    card(panelBox, paper, gold);
    Flow f{panelBox.x + 18, panelBox.y + 13, mw - 36};
    text(list                  ? title
         : modal == "confirm"  ? "Confirm change"
         : modal == "settings" ? "Display settings"
                               : "Export character",
         f.x, f.y, 22, ink, 2, f.w - 44);
    auto close = [&] {
        modal.clear();
        resetFocus();
    };
    if (button({f.x + f.w - 40, f.y - 4, 40, 32}, "X") || IsKeyPressed(KEY_ESCAPE)) {
        close();
        return;
    }
    f.y += 37;
    if (list) {
        auto g = panel("options", {f.x, f.y, f.w, panelBox.y + mh - f.y - 10});
        string result;
        for (auto& v : options) {
            auto& q = gameCatalog()["profiles"][v];
            string label = pretty(v);
            if (q["kind"] == "guardian" && title != "Ally")
                label += "   ·   " + q["range_ft"].asString() + " ft     STR " + q["attributes"][5].asString() +
                         "    SPD " + q["attributes"][3].asString();
            auto& [desc, height] = rows[&v - options.data()];
            auto row = g.row(height, 4);
            bool locked = disabledChoices.contains(v);
            card(row, locked ? GRAY : v == selected ? oxblood : hit(row) ? honey : cream, line);
            float cy = row.y + height / 2;
            diamond(row.x + 19, cy, 15, night);
            insignia(row.x + 19, cy, 10, v, gold);
            text(label, row.x + 42, row.y + 4, 17, v == selected ? gold : oxblood, 2, row.width - 50);
            Flow copy{row.x + 42, row.y + 25, row.width - 50};
            paragraph(copy, desc, v == selected ? cream : ink, 17);
            if (action(row, locked ? disabledChoices.at(v) : desc, !locked))
                result = v;
        }
        finish(g);
        if (!result.empty()) {
            close();
            auto cb = pickAction;
            cb(result);
        }
    } else if (modal == "settings") {
        if (button(f.row(35, 5), contrast ? "High contrast: On" : "High contrast: Off", contrast ? 2 : 0))
            contrast = !contrast;
        if (button(f.row(35, 5), still ? "Reduced motion: On" : "Reduced motion: Off", still ? 2 : 0))
            still = !still;
        bool full = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
        if (button(f.row(35, 5), full ? "Switch to windowed   ·   F11" : "Fill display   ·   F11", 3))
            ToggleBorderlessWindowed();
        small(f, "Interface size");
        for (int i = 0; i < 3; i++) {
            float z = .9f + i * .1f;
            if (button({f.x + i * f.w / 3, f.y, f.w / 3 - 4, 34}, Options{"Compact", "Standard", "Large"}[i],
                       fabs(zoom - z) < .01 ? 1 : 0))
                zoom = z;
        }
    } else {
        bool save = modal == "export";
        if (save) {
            if (field(f.row(37, 3), "path", file, "Destination · character.json"))
                exportError.clear();
            if (!exportError.empty()) {
                text(exportError, f.x, f.y, 15, red, 1, f.w);
                if (hit(f.row(22)))
                    tip = exportError;
            }
        } else
            paragraph(f, title, ink, 17);
        f.y = panelBox.y + mh - 49;
        if (button({f.x, f.y, 104, 35}, "Cancel"))
            close();
        if (button({f.x + f.w - 154, f.y, 154, 35}, save ? "Export JSON" : "Confirm", 1, "",
                   !save || !file.empty())) {
            close();
            if (save) {
                if (!file.ends_with(".json"))
                    file += ".json";
                error_code ec;
                if (fs::exists(file, ec))
                    confirm("Replace the existing file " + file + "?", [this] { writeFile(); });
                else
                    writeFile();
            } else {
                auto cb = accept;
                cb();
            }
        }
    }
}
void App::frame() {
    if (IsKeyPressed(KEY_F11))
        ToggleBorderlessWindowed();
    begin();
    if (page > b.frontier())
        go(b.frontier());
    bool open = WindowShouldClose();
    if (open && !dirty && !draft)
        quit = true;
    if (open && !quit)
        confirm("Exit without exporting your current changes?", [this] { quit = true; });
    bool locked = !modal.empty();
    active = !locked;
    bool workshopOpen = draft.has_value();
    if (active) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (!input.empty())
                resetFocus();
            else if (draft)
                confirm("Discard changes to this composition?", [this] { draft.reset(); });
        }
        if (!draft && input.empty() && IsKeyDown(KEY_LEFT_ALT)) {
            if (IsKeyPressed(KEY_RIGHT) && page != S::Review)
                go(S(int(page) + 1));
            if (IsKeyPressed(KEY_LEFT) && page != S::Race)
                go(S(int(page) - 1));
        }
        if (IsKeyDown(KEY_LEFT_CONTROL)) {
            if (IsKeyPressed(KEY_Z))
                history(false);
            if (IsKeyPressed(KEY_Y))
                history(true);
            if (!draft && IsKeyPressed(KEY_S))
                exportDialog();
        }
    }
    float top = workshopOpen ? 70 : 116, bottom = h - 64;
    scrollwork(top, bottom);
    for (int side : {-1, 1})
        wingedSun(w / 2 + side * 202, 26, 49);
    text(workshopOpen ? "Psalm Editor" : "T H A U M A T U R G E", w / 2, 11, workshopOpen ? 29 : 24, gold, 2, 290,
         .5);
    if (button({24, 10, 80, 34}, "Undo", 3, "Ctrl + Z", draft ? !edits.empty() : session.canUndo()))
        history(false);
    if (button({110, 10, 80, 34}, "Redo", 3, "Ctrl + Y", draft ? !redos.empty() : session.canRedo()))
        history(true);
    if (!workshopOpen) {
        if (button({w - 242, 10, 80, 34}, "Reset", 3))
            confirm("Start over? Unexported changes will be lost.", [this] {
                session = CreationSession{};
                brew = {};
                relic = {};
                editingDesign = -1;
                artsTab = 0;
                dirty = false;
                shopId.clear();
                material.clear();
                flavor.clear();
                folded.clear();
                quantities.clear();
                category = "all";
                go(S::Race);
            });
        if (button({w - 156, 10, 83, 34}, "Display", 3)) {
            modal = "settings";
            resetFocus();
        }
        if (button({w - 67, 10, 43, 34}, "X", 3, "Exit character creator")) {
            if (dirty)
                confirm("Exit without exporting your current changes?", [this] { quit = true; });
            else
                quit = true;
        }
        float cell = (w - 88) / pages.size();
        for (int i = 0; i < int(pages.size()); i++) {
            bool on = page == S(i), unlocked = S(i) <= b.frontier();
            R tabBox{45 + i * cell, 54, cell - 3, 46};
            if (on || hit(tabBox))
                card(tabBox, on ? oxblood : night, gold);
            if (on)
                diamond(tabBox.x + tabBox.width / 2, 101, 5, gold);
            if (i)
                diamond(tabBox.x - 2, 77, 3, line);
            Color tint = on ? gold : unlocked ? cream : Color{173, 145, 116, 255};
            float cx = tabBox.x + (tabBox.width - width(pages[i], 22, 2) - 40) / 2 + 14;
            if (S(i) == S::Equipment)
                emblem(cx, 77, 15, 6, tint);
            else
                insignia(cx, 77, 15, S(i) == S::Race ? "Race" : S(i) == S::Skills ? "Skills" : pages[i], tint);
            text(pages[i], cx + 26, 63, 22, tint, 2);
            if (action(tabBox, unlocked ? "" : "Complete " + pages[int(b.frontier())] + " first.", unlocked) && !on)
                go(S(i));
        }
    }
    float inset = max(46.f, (w - 2070) / 2);
    R body{inset, top + 18, w - 2 * inset, bottom - top - 34};
    if (workshopOpen) {
        if (draft)
            workshop({body.x, body.y, body.width, h - body.y - 8});
    } else {
        if (page == S::Equipment)
            shop(body);
        else if (page == S::Psalms)
            arts(body);
        else if (page == S::Skills)
            skills(body);
        else if (page == S::Review)
            sheet(body);
        else
            editor(body);
        if (button({46, h - 50, 162, 40}, "<   Back", 3, "Alt + Left", page != S::Race))
            go(S(int(page) - 1));
        bool finalPage = page == S::Review;
        bool can = finalPage ? b.ready() : page < b.frontier();
        string note;
        for (auto& i : b.issues)
            if (i.section == page) {
                note = playerMessage(i.reason);
                if (!i.warning)
                    break;
            }
        if (page == S::Skills && b.spent != 22 && note.empty())
            note = countOf(b.spent, 22) + (b.spent > 22 ? " points spent. Remove excess ranks."
                                                        : " points spent. Spend the remaining ranks.");
        if (note.empty()) {
            if (page == S::Skills)
                note = countOf(b.spent, 22) + " points spent";
            else if (page == S::Class)
                note = "Three tenets and one tier I ability chosen";
            else if (finalPage)
                note = "Ready to export";
            else
                note = "Chapter " + to_string(int(page) + 1) + " of " + to_string(pages.size());
        }
        R footer{222, h - 50, w - 498, 40};
        center(footer, note, can ? cream : gold, 19, 2);
        if (hit(footer))
            tip = note;
        if (button({w - 262, h - 50, 216, 40}, finalPage ? "Export JSON" : pages[int(page) + 1] + "   >", 4,
                   can ? "" : note, can)) {
            if (finalPage)
                exportDialog();
            else
                go(S(int(page) + 1));
        }
    }
    if (locked && !modal.empty())
        dialog();
    if (GetTime() < until && modal.empty()) {
        R toast{max(10.f, w / 2 - 340), h - 116, min(680.f, w - 20), 44};
        card(toast, night, gold);
        center(toast, message, cream, 15);
    }
    end();
}

int main(int, char** argv) try {
    auto dir = fs::absolute(argv[0]).parent_path();
    if (fs::exists("/proc/self/exe"))
        dir = fs::canonical("/proc/self/exe").parent_path();
    auto data = dir / "data";
    if (!fs::exists(data / "game.json"))
        data = dir.parent_path() / THAUMATURGE_GUI_DATA;
    setRuleDataDirectory(data.string());
    gameCatalog();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1920, 1080, "Thaumaturge | Character Creator");
    if (!IsWindowReady())
        return 1;
    SetWindowMinSize(1280, 720);
    // Leave the desktop accessible when F11 restores the decorated window.
    if (GetMonitorWidth(GetCurrentMonitor()) <= 1920 || GetMonitorHeight(GetCurrentMonitor()) <= 1080) {
        SetWindowSize(1600, 900);
        auto position = GetMonitorPosition(GetCurrentMonitor());
        SetWindowPosition(position.x + 40, position.y + 40);
    }
    ToggleBorderlessWindowed();
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    App app;
    app.init();
    while (!app.quit)
        app.frame();
    app.unload();
    CloseWindow();
    return 0;
} catch (const exception& e) {
    cerr << e.what() << '\n';
    return 1;
}
