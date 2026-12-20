#include "app.hpp"
namespace {
// Procedural skyline for the cover of the character folio.
void skyline(R r) {
    box(r, night);
    float x = r.x + r.width * .76f, y = r.y + r.height * .48f;
    for (int i = 0; i < 56; i++) {
        float a = PI * i / 28;
        stroke(x + cosf(a) * 49, y + sinf(a) * 49, x + cosf(a) * (i % 2 ? 56 : 69), y + sinf(a) * (i % 2 ? 56 : 69),
               Fade(gold, .62f), 1);
    }
    DrawCircleV({x, y}, 43, gold);
    for (int i = 0; i < 50; i++) {
        float sx = r.x + 5 + fmodf(i * 79.f, r.width - 10), sy = r.y + 8 + fmodf(i * 47.f, r.height * .65f);
        if (hypotf(sx - x, sy - y) > 73)
            diamond(sx, sy, i % 3 ? 1 : 2, Fade(gold, .5f));
    }
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < int(r.width); i++) {
            float h = r.height * (.21f - .05f * j) + sinf(i * .016f + j * 6) * 10 + sinf(.036f * i + j) * 4 +
                      cosf(.006f * i + j) * 9;
            h = max(h, 1.f);
            box({r.x + i, r.y + r.height - h, 1.1f, h}, j == 0   ? Color{111, 94, 67, 255}
                                                        : j == 1 ? Color{50, 72, 68, 255}
                                                                 : deep);
        }
    float base = r.y + r.height - 22;
    // Terraced sanctuary above the desert, flanked by palms and seven lights.
    for (int i = 0; i < 9; i++) {
        float half = 105 - i * 8;
        box({x - half, base - i * 8, half * 2, 9}, deep);
        rule(x - half, base - i * 8, 2 * half, ochre);
    }
    box({x - 30, base - 94, 60, 34}, deep);
    box({x - 35, base - 96, 70, 6}, deep);
    box({x - 6, base - 82, 12, 18}, gold);
    for (int i = -3; i <= 3; i++) {
        stroke(x, base - 93, x + i * 7, base - 107 + abs(i) * 2, gold, 2);
        diamond(x + i * 7, base - 111 + abs(i) * 2, 3, gold);
    }
    for (int j : {-1, 1}) {
        float trunk = x + j * 122;
        stroke(trunk, base + 12, trunk - j * 11, base - 55, deep, 7);
        for (int k = -3; k <= 3; k++) {
            float a = trunk - j * 11, b = base - 55;
            stroke(a, b, a + k * 9, b - 20 + abs(k) * 6, deep, 6);
            stroke(a + k * 9, b - 20 + abs(k) * 6, a + k * 14, b - 29 + abs(k) * 14, deep, 4);
        }
    }
    wingedSun(r.x + r.width * .27f, r.y + r.height * .69f, min(88.f, r.width * .13f));
    rule(r.x, r.y + r.height - 2, r.width, gold);
}
} // namespace
string traitNote(const string& key, const string& id) {
    auto& v = gameCatalog()["presets"][key][id];
    auto trigger = pretty(v["trigger"].asString());
    if (key == "vow")
        return "Break the vow: " + trigger + ". Suffer a major wound.";
    if (key == "phobia")
        return trigger + " · If aware, make a Bravado check (10) or become terrified.";
    return trigger + "  —  " + pretty(v["action"].asString()) + ".";
}
void App::editor(R r) {
    if (page == S::Race || page == S::Class) {
        bool race = page == S::Race;
        float left = r.width * (race ? .175f : .137f);
        int count = race ? raceDefinitions().size() : classDetails().size();
        float stride = min(race ? 60.f : 100.f, (r.height - 12) / count);
        auto list = panel("catalog", {r.x, r.y, left, r.height});
        auto option = [&](string id, string label, string detail, bool chosen, bool enabled) {
            auto row = list.row(stride - 4, 4);
            card(row, chosen ? oxblood : hit(row) ? dim : night, chosen ? gold : line);
            float cx = row.x + 30, cy = row.y + row.height / 2;
            DrawPoly({cx, cy}, 8, race ? 19 : 25, 22.5f, deep);
            DrawPolyLinesEx({cx, cy}, 8, race ? 18 : 24, 22.5f, 1.5f, chosen ? gold : line);
            insignia(cx, cy, race ? 12 : 17, id, enabled ? gold : line);
            text(label, row.x + 64, cy - 13, 22, enabled ? cream : line, 2, row.width - 78);
            if (chosen)
                diamond(row.x + row.width - 11, cy, 5, gold);
            if (action(row, enabled ? (race ? "" : detail) : "This combination is prohibited by the race rules.",
                       enabled) &&
                !chosen) {
                auto next = p;
                Options effects;
                if (race) {
                    next.race = id;
                    if (!next.profession.empty() && !isClassAllowed(id, next.profession)) {
                        next.profession.clear();
                        effects.push_back("Clear incompatible class");
                    }
                    auto& races = raceDefinitions();
                    auto& def = *find_if(races.begin(), races.end(), [&](auto& x) { return x.id == id; });
                    for (int i = 0; i < 6; i++)
                        if (def.attributes[i] + next.adjustments[i] < 1 ||
                            def.attributes[i] + next.adjustments[i] > 15) {
                            next.adjustments = {};
                            effects.push_back("Reset attribute transfers");
                            break;
                        }
                    erase_if(next.traits, [&](auto& t) {
                        bool remove =
                            (t.id == "literate" && def.literate) || (t.id == "illiterate" && !def.literate);
                        if (remove)
                            effects.push_back("Remove " + pretty(t.id));
                        return remove;
                    });
                } else
                    next.profession = id;
                if (next.profession != p.profession && (!next.spells.empty() || next.bound)) {
                    next.spells.clear();
                    next.bound.reset();
                    effects.push_back("Clear previous class psalms");
                }
                erase_if(next.gear, [&](auto& item) {
                    auto& d = equipmentById(item.id);
                    bool remove = (!d.raceRestriction.empty() && d.raceRestriction != next.race) ||
                                  (!d.classRestriction.empty() && d.classRestriction != next.profession) ||
                                  (item.material == "adamantine" && next.race != "dwarf") ||
                                  (item.material == "living_metal" && next.race != "atlantean");
                    if (remove)
                        effects.push_back("Refund " + d.name);
                    return remove;
                });
                auto apply = [this, next] {
                    change(next);
                    scroll["details"] = {};
                    scroll["tree"] = {};
                    material.clear();
                    flavor.clear();
                    shopId.clear();
                };
                if (effects.empty())
                    apply();
                else
                    confirm(join(effects, ". ") + ". You can undo this change.", apply);
            }
        };
        if (race)
            for (auto& d : raceDefinitions())
                option(d.id, d.name, d.features.empty() ? "" : d.features.front().name, d.id == p.race, true);
        else
            for (auto& d : classDetails())
                option(d.id, pretty(d.id), d.coreAbility, d.id == p.profession, isClassAllowed(p.race, d.id));
        finish(list);
        string id = race ? p.race : p.profession;
        bool tree = !race && !id.empty();
        R details{r.x + left + 16, r.y, r.width - left - 16, r.height};
        if (tree)
            details.width = r.width * .284f;
        auto f = panel("details", details);
        if (id.empty()) {
            auto cover = f.row(clamp(r.height * .49f, 280.f, 520.f), 22);
            skyline(cover);
            text("T H E   A G E   O F   M I R A C L E S", f.x + 26, cover.y + cover.height * .26f, 14, gold, 1,
                 f.w * .54f);
            text(race ? "Choose your origin" : "Choose your path", f.x + 23, cover.y + cover.height * .37f,
                 min(54.f, f.w / 17), cream, 2, f.w * .59f);
            paragraph(
                f,
                race
                    ? "Select a people from the tablets to reveal their gifts, limitations and starting attributes."
                    : "Select a class to study its gifts. Three tenets shape your path and unlock the first branch of your ability tree.",
                ink, 19);
            float cx = f.x + f.w / 2;
            for (int i = -2; i <= 2; i++) {
                float x = cx + i * 87;
                diamond(x, f.y + 60, 36, ochre);
                diamond(x, f.y + 60, 33, night);
                insignia(x, f.y + 60, 17, "frontispiece:" + to_string(i), gold);
            }
            f.y += 110;
        } else {
            insignia(f.x + 22, f.y + 22, 21, id, oxblood);
            text(pretty(id), f.x + 58, f.y, 34, oxblood, 2);
            const auto genders = genderOptions(p.race);
            Flow intro{f.x + 60, f.y + 42, f.w - 80};
            paragraph(intro, gameCatalog()["introductions"][id].asString(), dim, 19);
            f.y = intro.y + 12;
            if (race) {
                float sidebar = f.w * .395f;
                float edge = f.x + f.w - sidebar;
                float startY = f.y;
                Flow profile{edge, startY, sidebar};
                auto heading = [&](string title) {
                    auto row = profile.row(40, 10);
                    card(row, night, line);
                    center(row, title, gold, 20, 2);
                };
                heading("Gender");
                auto lineBox = profile.row(42, 18);
                float cell = (sidebar + 6) / genders.size();
                for (auto& v : genders) {
                    if (button({lineBox.x, lineBox.y, cell - 6, 42}, pretty(v), v == p.identity ? 1 : 0)) {
                        auto next = p;
                        next.identity = v;
                        change(next);
                    }
                    lineBox.x += cell;
                }
                heading("Languages");
                small(profile, c.literate ? "Literate" : "Illiterate");
                choices(profile, "languages");
                if (!c.languages.empty())
                    paragraph(profile, "Spoken: " + join(c.languages, ", "), ink);
                if (!c.understoodLanguages.empty())
                    paragraph(profile, "Understood: " + join(c.understoodLanguages, ", "), ink);
                const Options meanings = {
                    "Land a blow, aim a bow or notice an ambush. Focus limits Fighting, Aim, Perception and fine handwork.",
                    "Withstand wounds, disease and fatigue. Endurance protects you directly rather than raising a skill cap.",
                    "Recite psalms, diagnose wounds and make equipment. Intelligence caps Thaumetic Study, Healing and Craft.",
                    "Evade sweeping attacks, slip past a sentry or stay in the saddle. Speed caps Acrobatics, Stealth, Riding and Swimming.",
                    "Resist hostile magic and strengthen damaging psalms. Will caps Bravado, Charisma, Deception and Animal Handling.",
                    "Carry more equipment and hit harder with Strength-based weapons. Strength caps Climbing and Grappling."};

                int balance = 0, removed = 0;
                for (int n : p.adjustments) {
                    balance -= n;
                    removed += max(0, -n);
                }
                auto hdr = profile.row(40, 5);
                card(hdr, night, line);
                text("Attributes   ·   " + to_string(balance) + " to place", edge + 12, hdr.y + 7, 20, gold, 2);
                if (button({edge + sidebar - 110, hdr.y + 4, 104, 32}, "Restore", 0, "Restore racial attributes")) {
                    auto next = p;
                    next.adjustments = {};
                    change(next);
                }
                paragraph(profile, "Move up to two points. Use minus to free a point and plus to spend it.", ink,
                          15);
                const Options shortInfo = {"Attacks, aim and perception", "Wounds, fatigue and disease",
                                           "Psalms, healing and craft",   "Evasion, riding and stealth",
                                           "Resolve and magical power",   "Melee damage and carrying capacity"};
                for (int i = 0; i < 6; i++) {
                    auto row = profile.row(52, 3);
                    card(row, cream, line);
                    insignia(edge + 24, row.y + 26, 15, stats[i], oxblood);
                    text(stats[i], edge + 50, row.y + 4, 19, ink, 2);
                    int value = c.attributes[i], base = value - p.adjustments[i];
                    for (int j = 0; j < value; j++)
                        diamond(edge + 169 + j * 9, row.y + 16, 3, j < base ? oxblood : ochre);
                    text(shortInfo[i], edge + 50, row.y + 29, 15, dim, 0, sidebar - 204);
                    if (hit(row))
                        tip = meanings[i] + " Racial value: " + to_string(base) + ".";
                    Flow control{edge + sidebar - 146, row.y + 10, 137};
                    if (step(control, "", value, removed < 2 || p.adjustments[i] > 0 ? 1 : value,
                             balance > 0 ? 15 : value)) {
                        auto next = p;
                        next.adjustments[i] += value - c.attributes[i];
                        change(next);
                    }
                }
                f.w -= sidebar + 26;
                small(f, "Heritage");
                paragraph(f, gameCatalog()["heritage"][id].asString(), ink, 18);
                small(f, "Racial gifts & limitations");
                auto features = c.racialFeatures;
                for (auto& d : features) {
                    rule(f.x, f.y, f.w, line);
                    float cx = f.x + 27, cy = f.y + 34;
                    diamond(cx, cy, 26, ochre);
                    diamond(cx, cy, 23, night);
                    insignia(cx, cy, 13, d.id, gold);
                    Flow inner{f.x + 66, f.y + 7, f.w - 72};
                    text(d.name, inner.x, inner.y, 22, oxblood, 2);
                    inner.y += 28;
                    paragraph(
                        inner,
                        d.id == "specialized"
                            ? "You were built for a task. Select the skill your body was designed to perform (+2 bonus ranks), then choose one of its dedicated functions."
                            : d.rule,
                        ink, 17);
                    choices(inner, d.id);
                    f.y = max(cy + 38, inner.y + 9);
                }
                // Stamp the unused parchment without adding scrollable content.
                float spare = start + r.height - f.y - 24;
                if (spare > 152) {
                    float radius = min(116.f, spare * .36f);
                    V center{f.x + f.w / 2, f.y + spare * .5f};
                    Color stamp = Fade(ochre, .28f);
                    for (float size : {radius, radius + 7})
                        DrawPolyLinesEx(center, 8, size, 22.5f, 1.7f, stamp);
                    insignia(center.x, center.y, radius * .65f, id, stamp);
                    for (int side : {-1, 1}) {
                        float edgeX = center.x + side * (radius + 26);
                        diamond(edgeX, center.y, 6, stamp);
                        stroke(edgeX, center.y, center.x + side * f.w * .34f, center.y, stamp, 1.5f);
                    }
                }
                f.y = max(f.y, profile.y);
                stroke(edge - 13, startY, edge - 13, f.y, line, 1);
            } else {
                if (!c.canUseUri)
                    paragraph(f, "Your ancestry blocks ordinary Uri use. Prayers use Favor instead.", red);
                if (id == "prophet") {
                    paragraph(
                        f,
                        "Commandments are how your Prophet earns Favor in play. Choose 3–5 different duties. Each time you complete a listed deed, gain 1 Favor. More duties give you more ways to earn Favor, not more starting points. Spend 1 Favor to pray without memorizing a psalm, spending Uri or rolling Intelligence.",
                        oxblood);
                    int n = p.commandments;
                    if (step(f, "Commandments", n, 3, 5)) {
                        auto next = p;
                        next.commandments = n;
                        change(next);
                    }
                }
                choices(f);
                auto& guide = gameCatalog()["guide"];
                for (auto& job : classDetails())
                    if (job.id == id) {
                        auto gift = [&](string name, bool core) {
                            auto row = f.row(39, 5);
                            card(row, core ? oxblood : night, line);
                            insignia(row.x + 23, row.y + 19, 14, name, gold);
                            text((core ? "Core   ·   " : "") + name, row.x + 48, row.y + 6, 20, cream, 2,
                                 row.width - 54);
                            paragraph(f, guide[name].asString(), ink, 17);
                        };
                        gift(job.coreAbility, true);
                        for (auto& a : job.startingAbilities)
                            gift(a, false);
                    }
            }
        }
        finish(f);
        if (tree) {
            float x = details.x + details.width + 16;
            stroke(x - 10, r.y, x - 10, r.y + r.height, ochre, 1);
            R header{x, r.y, r.x + r.width - x, 46};
            card(header, night, line);
            text("Ability tree", x + 17, r.y + 8, 23, cream, 2);
            text("Tenets   " + countOf(c.tenets.size(), 3) + "      /      Tier I   " +
                     countOf(c.classAbilitySelections.size(), 1),
                 x + header.width - 16, r.y + 10, 19, gold, 2, header.width - 174, 1);
            auto path = panel("tree", {x, r.y + 54, header.width, r.height - 54});
            abilities(path);
            finish(path);
        }
        return;
    }
}
void App::branch(CreationPlan next) {
    evaluate(next);
    if (next.spells.size() < p.spells.size() || (p.bound && !next.bound))
        confirm("This removes psalms that no longer fit your choices. Continue?", [this, next] { change(next); });
    else
        change(next);
}
void App::choices(Flow& f, string feature) {
    auto data = b.choices;
    for (auto& d : data)
        if (d.section == page && !d.key.starts_with("tenet") && d.key != "power") {
            if (page == S::Race) {
                static const map<string, string> links = {
                    {"wood_elf_animal_bond", "animal_bond"}, {"orc_guardian_spirit", "guardian_spirit"},
                    {"sarophu_cordyceps", "cordyceps"},      {"heart", "heartfire"},
                    {"specialized", "specialized"},          {"racial_skill", "specialized"},
                    {"racial_study", "thaumetic_mastery"}};
                if ((d.key.starts_with("lang:") ? "languages" : links.at(d.key)) != feature)
                    continue;
                if (d.key == "specialized")
                    continue;
            }
            auto v = p.picks.at(d.key);
            if (d.key == "heart") {
                auto row = f.row(39);
                float stride = (row.width + 6) / d.options.size();
                string preview = v;
                for (const auto& id : d.options) {
                    R tile{row.x, row.y, stride - 6, row.height};
                    if (hit(tile))
                        preview = id;
                    if (button(tile, pretty(id), id == v ? 1 : 0)) {
                        auto next = p;
                        next.picks[d.key] = id;
                        branch(next);
                        return;
                    }
                    row.x += stride;
                }
                paragraph(f,
                          preview.empty() ? "Choose the element inherited from your dragon parent."
                                          : pretty(preview) + ": " +
                                                gameCatalog()["heartfire_descriptions"][preview].asString(),
                          oxblood, 16);
                continue;
            }
            auto pick = [&](const Choice& choice, string value) {
                if (page == S::Class)
                    small(f, choice.label);
                auto row = f.row(39);
                float label = page == S::Class ? 0.f : min(260.f, f.w * .41f);
                text(choice.label, row.x, row.y + 9, 17, oxblood, 2, label - 7);
                if (dropdown({row.x + label, row.y, f.w - label, 39}, pretty(value), choice.label,
                             !choice.options.empty()))
                    picker(choice.label, choice.options, value, [this, choice](string id) {
                        auto next = p;
                        next.picks[choice.key] = id;
                        branch(next);
                    });
            };
            pick(d, v);
            if (d.key == "racial_skill")
                for (auto& q : data)
                    if (q.key == "specialized") {
                        pick(q, p.picks.at(q.key));
                        if (!p.picks.at(q.key).empty())
                            paragraph(f, describeOption(p.picks.at(q.key)), oxblood);
                    }
            if (v.empty())
                continue;
            if (d.key.starts_with("command") || d.key == "prodigy" || d.key == "prey")
                paragraph(f, describeOption(v));
            auto& profile = gameCatalog()["profiles"][v];
            if (profile.isObject()) {
                paragraph(f,
                          profile["kind"] == "guardian"
                              ? gameCatalog()["guardian_descriptions"][v].asString() + "  /  " +
                                    profile["range_ft"].asString() + " ft  /  Power 4"
                              : pretty(profile["ability"].asString()) + "  /  Power " + profile["power"].asString(),
                          oxblood);
                Options values;
                for (int i = 0; i < 6; i++)
                    values.push_back(stats[i] + " " + profile["attributes"][i].asString());
                paragraph(f, join(values, "    "));
                if (d.key == "ranger_wildling" || d.key == "wood_elf_animal_bond") {
                    auto next = p;
                    small(f, "Companion name");
                    if (field(f.row(), "pet", page == S::Race ? next.petName : next.beastName))
                        change(next);
                }
            }
        }
}
void App::abilities(Flow& f) {
    auto& guide = gameCatalog()["guide"];
    paragraph(
        f,
        "Choose three branches and one ability from a chosen branch. Click again to release a choice. X is 1 at first rank. Higher tiers open at levels 5 and 10.",
        ink);
    for (auto& job : classDetails())
        if (job.id == p.profession) {
            for (auto& t : job.tenets) {
                bool on = contains(c.tenets, t);
                const auto& children = job.tierOneAbilities.at(t);
                float y = f.y, root = f.x + 20, tw = f.w * .18f, x = root + tw + 28, cw = f.w * .265f;
                float second = x + cw + 30, fw = (f.x + f.w - second - 26) / 2;
                auto height = [&](string id, float space) {
                    Flow measure{0, 34, space - 20};
                    paragraph(measure, guide[id].asString(), ink, 15, true);
                    return max(76.f, measure.y + 6);
                };
                auto& path = job.progression.at(t);
                auto laterHeight = [&](const string& name) {
                    Flow size{0, 48, fw - 18};
                    paragraph(size, guide[name].asString(), cream, 14, true);
                    return size.y + 4;
                };
                float hh = max({height(children[0], cw), height(children[1], cw), height(t, tw) / 2,
                                laterHeight(path[0][0]), laterHeight(path[0][1]), laterHeight(path[1][0]) / 2});
                auto node = [&](R r, string name, bool chosen, bool enabled, string reason) {
                    card(r,
                         chosen              ? oxblood
                         : hit(r) && enabled ? honey
                         : enabled           ? cream
                                             : sand,
                         chosen ? gold : line);
                    insignia(r.x + 17, r.y + 17, 11, name == "untamed" ? "tenet:untamed" : name,
                             chosen ? gold : ochre);
                    text(pretty(name), r.x + 34, r.y + 8,
                         min(18.f, (r.width - 40) * 18 / width(pretty(name), 18, 2)), chosen ? gold : oxblood, 2,
                         r.width - 18);
                    Flow desc{r.x + 10, r.y + 34, r.width - 20};
                    paragraph(desc, guide[name].asString(), chosen ? cream : ink, 15);
                    return action(r, enabled ? "" : reason, enabled);
                };
                float mid = y + hh + 6, high = y + hh / 2, low = mid + hh / 2 + 6;
                Color vine = on ? oxblood : ochre;
                // Two forks and a shared junction: either prior ability unlocks either next ability.
                auto branchLine = [&](float a, float b, float yy) { stroke(a, yy, b, yy, vine, 2); };
                float fork = x - 14, join = second - 15, crown = second + fw + 13;
                stroke(f.x + 6, y - 12, f.x + 6, y + hh * 2 + 24, ochre, 2);
                branchLine(f.x + 6, root, mid);
                diamond(f.x + 6, mid, 7, vine);
                branchLine(root + tw, fork, mid);
                branchLine(crown, crown + 13, mid);
                for (float j : {fork, join, crown}) {
                    stroke(j, high, j, low, vine, 2);
                    diamond(j, mid, 6, vine);
                }
                for (float yy : {high, low}) {
                    branchLine(fork, x, yy);
                    branchLine(x + cw, second, yy);
                    branchLine(second + fw, crown, yy);
                }
                float th = height(t, tw);
                if (node({root, mid - th / 2, tw, th}, t, on, on || c.tenets.size() < 3,
                         "Release a chosen tenet first.")) {
                    auto next = p;
                    auto v = c.tenets;
                    if (on)
                        erase(v, t);
                    else
                        v.push_back(t);
                    for (int i = 0; i < 3; i++)
                        next.picks["tenet" + to_string(i)] = i < int(v.size()) ? v[i] : "";
                    branch(next);
                }
                for (int i = 0; i < 2; i++) {
                    auto& a = children[i];
                    bool selected = p.picks.at("power") == a;
                    if (node({x, y + i * (hh + 12), cw, hh}, a, selected, on, "Choose " + pretty(t) + " first.")) {
                        auto next = p;
                        next.picks["power"] = selected ? "" : a;
                        branch(next);
                    }
                }
                for (int i = 0; i < 3; i++) {
                    auto id = job.progression.at(t)[i / 2][i % 2];
                    float cy = i == 2 ? mid : i == 1 ? low : high;
                    float h = laterHeight(id);
                    R future{i == 2 ? crown + 13 : second, cy - h / 2, fw, h};
                    card(future, hit(future) ? dim : night, ochre);
                    insignia(future.x + 15, future.y + 13, 9, id, gold);
                    text(i == 2 ? "III   /   Level 10" : "II   /   Level 5", future.x + 30, future.y + 5, 13, gold,
                         1, fw - 35);
                    text(id, future.x + 9, future.y + 23, min(17.f, (fw - 18) * 17 / width(id, 17, 2)), gold, 2,
                         fw - 16);
                    Flow detail{future.x + 9, future.y + 48, fw - 18};
                    paragraph(detail, guide[id].asString(), cream, 14);
                    if (hit(future))
                        tip = string(i == 2 ? "Level 10" : "Level 5") + " and a prior-tier ability in " +
                              pretty(t) + " required.";
                }
                float track = y + hh * 2 + 12;
                f.y = track + 24;
                rule(root, track + 11, f.w - 20, Fade(ochre, .45f));
            }
        }
}
void App::traits(Flow& f) {
    small(f, "Selected traits   /   " + to_string(p.traits.size()) + " of 3 to 5");
    for (int i = 0; i < int(p.traits.size()); i++) {
        auto t = p.traits[i];
        auto r = f.row(30, 3);
        string v = t.details["variant"];
        if (button({r.x, r.y, r.width - 54, 30}, pretty(t.id) + (v.empty() ? "" : "   /   " + pretty(v) + "   >"),
                   2, v.empty() ? "" : traitNote(t.id, v)) &&
            !v.empty())
            picker(pretty(t.id), presetOptions(t.id), v, [this, i](string value) {
                auto next = p;
                next.traits[i].details["variant"] = value;
                change(next);
            });
        if (button({r.x + r.width - 48, r.y, 48, 30}, "X", 0, "Remove trait")) {
            auto next = p;
            next.traits.erase(next.traits.begin() + i);
            change(next);
            return;
        }
    }
    small(f, "Available traits");
    for (auto& t : traitDefinitions()) {
        if (!t.repeatable && any_of(p.traits.begin(), p.traits.end(), [&](auto& x) { return x.id == t.id; }))
            continue;
        auto next = p;
        next.traits.push_back({t.id, {}});
        if (t.requiresVariant)
            next.traits.back().details["variant"] = presetOptions(t.id)[0];
        Character check = c;
        check.traits = next.traits;
        string reason;
        if (t.id == "literate")
            check.literate = true;
        if (t.id == "illiterate")
            check.literate = false;
        validateTraitChoices(check, reason);
        auto r = f.row(43, 3);
        card(r, !reason.empty() ? sand : hit(r) ? honey : cream, line);
        text(t.name + (t.requiresVariant ? "   >" : ""), r.x + 9, r.y + 2, 16, reason.empty() ? ink : dim, 1,
             r.width - 38);
        text(reason.empty() ? t.summary : reason, r.x + 9, r.y + 23, 14, reason.empty() ? dim : red, 0,
             r.width - 20);
        if (reason.empty())
            text("+", r.x + r.width - 24, r.y + 2, 18, oxblood, 1);
        if (action(r, reason.empty() ? t.summary : reason, reason.empty())) {
            if (t.requiresVariant) {
                auto ids = presetOptions(t.id);
                picker(pretty(t.id), ids, "", [this, next](string val) mutable {
                    next.traits.back().details["variant"] = val;
                    change(next);
                });
            } else
                change(next);
            return;
        }
    }
}
