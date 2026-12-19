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
string traitNote(const string& key, const string& id) {
    auto& v = gameCatalog()["presets"][key][id];
    return pretty(v["trigger"].asString()) + "  >  " + pretty(v["action"].asString());
}
} // namespace
void App::editor(R r) {
    if (page == S::Race || page == S::Class) {
        bool race = page == S::Race;
        float left = clamp(r.width * .39f, 220.f, 330.f);
        auto list = panel("catalog", {r.x, r.y, left, r.height});
        auto option = [&](string id, string label, string detail, bool chosen, bool enabled) {
            auto row = list.row(58, 6);
            card(row, chosen ? oxblood : hit(row) ? dim : night, chosen ? gold : line);
            float cx = row.x + 30, cy = row.y + 29;
            DrawPoly({cx, cy}, 8, 22, 22.5f, deep);
            DrawPolyLinesEx({cx, cy}, 8, 21, 22.5f, 1.5f, chosen ? gold : line);
            insignia(cx, cy, 14, id, enabled ? gold : line);
            text(label, row.x + 64, row.y + 16, 22, enabled ? cream : line, 2, row.width - 78);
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
        auto f = panel("details", {r.x + left + 12, r.y, r.width - left - 12, r.height});
        string id = race ? p.race : p.profession;
        if (id.empty()) {
            auto cover = f.row(clamp(r.height * .49f, 216.f, 340.f), 22);
            skyline(cover);
            text("T H E   A G E   O F   M I R A C L E S", f.x + 26, cover.y + cover.height * .26f, 14, gold, 1,
                 f.w * .54f);
            text(race ? "Choose your origin" : "Choose your path", f.x + 23, cover.y + cover.height * .37f,
                 min(42.f, f.w / 17), cream, 2, f.w * .59f);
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
            const float inset = width(pretty(id), 34, 2) + 90;
            float space = f.w - inset - (race ? 100 + 132 * genders.size() : 0);
            bool below = space < 368;
            Flow intro{f.x + (below ? 0 : inset), f.y + (below ? 46 : 1), below ? f.w : space};
            paragraph(intro, gameCatalog()["introductions"][id].asString(), dim, 15);
            const float afterIntro = max(f.y + (race ? 56 : 49), intro.y);
            if (race) {
                float x = f.x + f.w - 132 * genders.size();
                text("Gender", x - 12, f.y + 11, 17, ink, 2, 76, 1);
                for (auto& v : genders) {
                    if (button({x, f.y + 3, 126, 37}, pretty(v), v == p.identity ? 1 : 0)) {
                        auto next = p;
                        next.identity = v;
                        change(next);
                    }
                    x += 132;
                }
                f.y = afterIntro;
                float cell = f.w / 6;
                auto row = f.row(65, 18);
                for (int i = 0; i < 6; i++) {
                    float x = row.x + i * cell;
                    card({x, row.y, cell - 4, 65}, night, line);
                    text(stats[i], x + cell / 2 - 2, row.y + 6, 16, gold, 2, cell - 6, .5);
                    text(to_string(c.attributes[i]), x + cell / 2 - 2, row.y + 25, 26, cream, 2, cell, .5);
                }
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
                rule(f.x, f.y, f.w, line);
                small(f, "Mother tongues   ·   " + string(c.literate ? "Literate" : "Illiterate"));
                if (!c.languages.empty())
                    paragraph(f, "Spoken: " + join(c.languages, ", "), ink);
                if (!c.understoodLanguages.empty())
                    paragraph(f, "Understood: " + join(c.understoodLanguages, ", "), ink);
                choices(f, "languages");
            } else {
                f.y = afterIntro;
                auto& guide = gameCatalog()["guide"];
                for (auto& job : classDetails())
                    if (job.id == id) {
                        auto gift = [&](string name, bool core) {
                            float x = f.x + 32, y = f.y + 22;
                            diamond(x, y, 27, core ? oxblood : night);
                            insignia(x, y, 16, name, gold);
                            Flow detail{f.x + 74, f.y, f.w - 86};
                            text((core ? "Core   ·   " : "") + name, detail.x, detail.y, core ? 24 : 20, oxblood,
                                 2);
                            detail.y += core ? 29 : 24;
                            paragraph(detail, guide[name].asString(), ink, 16);
                            f.y = max(y + 36, detail.y + 8);
                            rule(f.x + 74, f.y - 5, f.w - 86, line);
                        };
                        gift(job.coreAbility, true);
                        for (auto& a : job.startingAbilities)
                            gift(a, false);
                    }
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
                abilities(f);
            }
        }
        finish(f);
        return;
    }
    Flow f{r.x, r.y, r.width};
    if (page == S::Attributes) {
        int left = 0, removed = 0;
        for (int n : p.adjustments) {
            left -= n;
            removed += max(0, -n);
        }
        text("Points to place: " + to_string(left), f.x, f.y, 25, oxblood, 2);
        if (button({f.x + f.w - 218, f.y, 218, 34}, "Restore racial values", 3)) {
            auto next = p;
            next.adjustments = {};
            change(next);
        }
        f.y += 44;
        paragraph(
            f,
            "Use minus to free up to two points, then plus to spend them. Each attribute normally caps the ranks of its linked skills.",
            ink, 17);
        const Options meanings = {
            "Land a blow, aim a bow or notice an ambush. Focus limits Fighting, Aim, Perception and fine handwork.",
            "Withstand wounds, disease and fatigue. Endurance protects you directly rather than raising a skill cap.",
            "Recite psalms, diagnose wounds and make equipment. Intelligence caps Thaumetic Study, Healing and Craft.",
            "Evade sweeping attacks, slip past a sentry or stay in the saddle. Speed caps Acrobatics, Stealth, Riding and Swimming.",
            "Resist hostile magic and strengthen damaging psalms. Will caps Bravado, Charisma, Deception and Animal Handling.",
            "Carry more equipment and hit harder with Strength-based weapons. Strength caps Climbing and Grappling."};
        float height = (r.y + r.height - f.y - 20) / 3;
        float cell = (f.w - 14) / 2;
        for (int i = 0; i < 6; i++) {
            R row{f.x + (i % 2) * (cell + 14), f.y + (i / 2) * (height + 10), cell, height};
            card(row, cream, line);
            float y = row.y + max(0.f, (height - 145) * .45f);
            diamond(row.x + 37, y + 35, 26, night);
            insignia(row.x + 37, y + 35, 15, stats[i], gold);
            text(stats[i], row.x + 77, y + 10, 22, oxblood, 2);
            int value = c.attributes[i];
            int base = value - p.adjustments[i];
            for (int j = 0; j < 15; j++)
                diamond(row.x + 82 + 13 * j, y + 48, 5, j < value ? (j < base ? oxblood : ochre) : sand);
            Flow explanation{row.x + 20, y + 68, cell - 40};
            paragraph(explanation, meanings[i], ink, height < 146 ? 15 : 17);
            Flow right{row.x + cell - 155, y + 17, 137};
            if (step(right, "", value, removed < 2 || p.adjustments[i] > 0 ? 1 : value, left > 0 ? 15 : value)) {
                auto next = p;
                next.adjustments[i] += value - c.attributes[i];
                change(next);
                break;
            }
        }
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
                auto row = f.row(39);
                float label = min(260.f, f.w * .41f);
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
            if (d.key.starts_with("command"))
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
    small(f, "Tenets   " + countOf(c.tenets.size(), 3) + "      /      Tier I   " +
                 countOf(c.classAbilitySelections.size(), 1));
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
            picker(t.id, presetOptions(t.id), v, [this, i](string value) {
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
                picker(t.name, ids, "", [this, next](string val) mutable {
                    next.traits.back().details["variant"] = val;
                    change(next);
                });
            } else
                change(next);
            return;
        }
    }
}
