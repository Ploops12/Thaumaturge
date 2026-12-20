#include "app.hpp"
namespace {
string skillText(const string& id) {
    auto dot = id.find('.');
    auto base = id.substr(0, dot);
    auto desc = gameCatalog()["skill_descriptions"][base].asString();
    if (desc.empty())
        return {};
    return desc + (dot == string::npos ? "" : "  " + pretty(id.substr(dot + 1)) + ".");
}
string signedPoints(int n) {
    return (n > 0 ? "+" : "") + to_string(n);
}
string modifiers(const Character& c, const Skill& skill, const vector<SkillGrant>& grants) {
    Options lines;
    for (auto& grant : grants)
        if (grant.skill == skill.id && grant.specialization == skill.specialization)
            lines.push_back(pretty(grant.source) + " " + signedPoints(grant.points));
    int penalty = totalSkillValue(c, skill) - skill.ranks - skill.bonus;
    if (penalty)
        lines.push_back(pretty(c.race) + " knowledge penalty " + signedPoints(penalty));
    return lines.empty() ? "" : join(lines, ", ");
}
vector<pair<string, Skill>> skillList(const Character& c, int attribute, const string& search = "") {
    vector<pair<string, Skill>> list;
    for (auto& def : skillDefinitions())
        if (int(def.attribute) == attribute)
            for (auto& key : skillKeys()) {
                auto dot = key.find('.');
                if (key.substr(0, dot) != def.id || !matches(pretty(key), search))
                    continue;
                Skill s{def.id, def.attribute, 0, 0, dot == string::npos ? "" : key.substr(dot + 1)};
                for (auto& owned : c.skills)
                    if (owned.id == s.id && owned.specialization == s.specialization)
                        s = owned;
                list.emplace_back(key, s);
            }
    sort(list.begin(), list.end(), [](auto& a, auto& b) { return pretty(a.first) < pretty(b.first); });
    return list;
}
} // namespace
string App::describeOption(const string& id) {
    auto& db = gameCatalog();
    if (db["commandment_descriptions"].isMember(id))
        return db["commandment_descriptions"][id].asString() + "  ·  +1 Favor";
    auto& q = db["profiles"][id];
    if (q["kind"] == "guardian")
        return db["guardian_descriptions"][id].asString() + " " + pretty(q["action_type"].asString()) + " · " +
               pretty(q["resolution"].asString());
    if (q["kind"] == "mount")
        return q["capacity_ep"].asString() + " EP capacity. Costs " + q["price"].asString() +
               " resources when carrying cargo.";
    if (q.isObject())
        return pretty(q["ability"].asString()) + "   ·   Power " + q["power"].asString() + "   ·   " +
               pretty(q["size"].asString()) + "   ·   STR " + q["attributes"][5].asString() + "   SPD " +
               q["attributes"][3].asString() + "   ·   Group of " + q["quantity"].asString();
    for (auto& l : languageDefinitions())
        if (l.name == id)
            return l.rule;
    for (auto& t : potionDefinitions())
        if (t.id == id)
            return t.delivery + ": " + t.effect;
    for (auto& v : sourceDefinitions())
        if (v.id == id && title == "Source material")
            return pretty(v.aspect) + " Source. " + to_string(v.talentsPerEp) + " talents per EP.";
    if (title == "Effect family")
        for (auto& e : thaumaturgyEffects())
            if (e.id == id)
                return e.costSummary;
    auto& presets = db["presets"];
    if (presets["specialized"].isMember(id)) {
        auto& v = presets["specialized"][id];
        string key = p.picks.contains("racial_skill") ? p.picks.at("racial_skill") : v["skill"].asString();
        return pretty(key) + (v["action"] == "advantage" ? ": gain advantage once per rest."
                                                         : ": cancel disadvantage once per encounter.");
    }
    for (auto& group : presets.getMemberNames()) {
        auto& v = presets[group][id];
        if (v.isMember("trigger"))
            return pretty(v["trigger"].asString()) + "  —  " + pretty(v["action"].asString()) + ".";
    }
    static const map<string, string> notes = {
        {"contact", "Deliver by touch. Use Fighting if a hit roll is needed."},
        {"projectile", "Carry the effect to the point of impact. Aim governs the shot."},
        {"area_of_effect", "Apply across a connected radius around the previous impact or caster."},
        {"sigil", "Project a warning mark onto a surface in sight, then release the effect."},
        {"rune", "Bind the effect to a one-use inscription and its trigger."},
        {"touch", "Consume the rune when its marked surface is touched."},
        {"approach", "Trigger when a creature comes within 5 feet."},
        {"break_seal", "Trigger when the seal is broken."},
        {"standard", "Ordinary make at the listed cost."},
        {"adamantine", "Dwarven metalwork. The quote includes the material surcharge."},
        {"living_metal", "Atlantean equipment integrated with the body and its core."},
        {"catalog", "Group wares by type in market order."},
        {"price", "Least expensive wares first."},
        {"weight", "Lightest items first."},
        {"name", "Sort by item name, A to Z."},
        {"person", "Carry directly. Loose pocket goods share 3 EP."},
        {"worn", "Wear this armor; its worn weight counts toward load."},
        {"focus", "Reflexes, Fighting, Aim and Perception."},
        {"endurance", "Stamina and resistance to damage and fatigue."},
        {"intelligence", "Knowledge, crafting and Thaumaturgy."},
        {"speed", "Evasion, movement and stealth."},
        {"will", "Mental resistance and spiritual force."},
        {"strength", "Carrying capacity, climbing and physical force."},
        {"fire", "Heat, flame and ignition."},
        {"earth", "Stone, metal and solid matter."},
        {"air", "Wind, pressure and movement of gases."},
        {"water", "Liquid, ice and currents."},
        {"light", "Radiance and illumination."},
        {"dispelling", "Counter other Thaumetic effects."},
        {"great_divide", "The boundary between mortal and celestial realms."},
        {"necromancy", "Death and the dead."},
        {"darkness", "Shadow and concealment."},
        {"limbo", "The realm between life and death."},
        {"time", "Alter the passage of time."},
        {"space", "Bridge distances and displace objects."},
        {"gravity", "Manipulate weight and attraction."},
        {"telepathy", "Sense thoughts and influence minds."},
        {"telekinesis", "Move objects through mental force."},
        {"pandemonium", "Reach dreams and the collective psyche."},
        {"life", "Living growth and restoration."},
        {"disease", "Illness and decay."},
        {"flesh", "Reshape living tissue."}};
    if (notes.contains(id))
        return (schoolOf(id).empty() ? "" : pretty(schoolOf(id)) + "  ·  ") + notes.at(id);
    if (!skillText(id).empty())
        return skillText(id);
    for (auto& s : thaumaturgySchools())
        if (s.id == id)
            return id == "invocation" ? "Study other aspects through Invocation. Spend extra Source to invoke them."
                                      : "Study " + join(s.aspects, ", ") + ".";
    for (auto& e : equipmentDefinitions())
        if (e.id == id)
            return e.rule.empty() ? pretty(e.category) + " · " + to_string(e.encumbrance) + " EP." : e.rule;
    if (title == "Favorite prey")
        return "Gain +2 Fighting, Aim and damage against " + pretty(id) + ".";
    if (title == "Beast habitat")
        return "Limit Wildling companions to beasts native to " + pretty(id) + ".";
    return "Gain Wildling advantages in " + pretty(id) + " and choose a native beast.";
}
void App::skills(R r) {
    const int remain = 22 - b.spent;
    auto x = r.x, y = r.y, w = r.width;
    card({x, y, w, 67}, night, gold);
    insignia(x + 37, y + 33, 22, "points", gold);
    text(to_string(remain), x + 74, y + 8, 39, gold, 2);
    text("points remaining", x + 140, y + 19, 23, cream, 2);
    for (int i = 0; i < 22; i++)
        diamond(x + 337 + i * min(29.f, (w - 675) / 22), y + 34, 5, i < b.spent ? gold : dim);
    if (button({x + w - 306, y + 12, 164, 42}, "Distribute " + to_string(max(0, remain)), 4,
               "Spend unused points on study and adventuring skills.", remain > 0)) {
        auto next = p;
        distributeRanks(next);
        change(next);
    }
    if (button({x + w - 132, y + 12, 118, 42}, "Reset", 3, "Keep only required study ranks.")) {
        auto next = p;
        next.ranks.clear();
        change(next);
    }
    y += 77;
    static const array<int, 5> groups{0, 2, 3, 4, 5};
    float left = w * .265f;
    auto t = panel("traits", {x, y, left, r.height - 77});
    traits(t);
    finish(t);
    x += left + 14;
    w -= left + 14;
    if (field({x, y, w, 40}, "skill", search, "Find a skill across all attributes"))
        scroll["skills"] = {};
    auto f = panel("skills", {x, y + 49, w, r.height - 126});
    auto reserved = requiredCantripRanks(c);
    auto grants = startingSkillGrants(c);
    int columns = clamp(int(f.w / 290), 1, 4);
    float cw = f.w / columns;
    for (int g : groups) {
        auto keys = skillList(c, g, search);
        if (keys.empty())
            continue;
        auto header = f.row(36, 5);
        auto& closed = folded["skills:" + stats[g]];
        card(header, hit(header) ? oxblood : night, ochre);
        insignia(header.x + 20, header.y + 18, 12, stats[g], gold);
        text(stats[g] + "   " + to_string(c.attributes[g]), header.x + 40, header.y + 7, 19, gold, 2);
        arrow(header.x + header.width - 19, header.y + 18, !closed || !search.empty(), gold);
        if (action(header, "Show or hide " + stats[g] + " skills") && search.empty())
            closed = !closed;
        if (closed && search.empty())
            continue;
        int n = 0;
        for (auto& [id, s] : keys) {
            auto& base = s.id;
            auto& spec = s.specialization;
            auto& def = *find_if(skillDefinitions().begin(), skillDefinitions().end(),
                                 [&](auto& d) { return d.id == base; });
            int cap = rankCap(c, def), floor = base == "thaumetic_study" ? reserved[spec] : 0,
                total = totalSkillValue(c, s), bonus = total - s.ranks;
            R tile{f.x + n % columns * cw, f.y + n / columns * 35, cw - 4, 32};
            n++;
            if (!CheckCollisionRecs(clip, tile))
                continue;
            card(tile, s.ranks ? honey : cream, line);
            float a = tile.x, bY = tile.y, right = a + tile.width;
            string name = pretty(id);
            auto label = name;
            if (!spec.empty() && width(name, 14, 2) > tile.width - 164) {
                string prefix = base == "thaumetic_study"  ? "Study"
                                : base == "performance"    ? "Perf."
                                : base == "creature_study" ? "Creature"
                                                           : pretty(base);
                label = prefix + " · " + pretty(spec);
            }
            text(label, a + 6, bY + 8, clamp((tile.width - 164) * 14 / width(label, 14, 2), 12.f, 14.f), oxblood, 2,
                 tile.width - 164);
            if (hit(tile)) {
                string sources = modifiers(c, s, grants);
                tip = name + " · " + skillText(id) + (sources.empty() ? "" : " Modifiers: " + sources + ".");
            }
            float v = bY + 4;
            a = right - 154;
            auto rank = [&](int delta) {
                auto next = p;
                next.ranks[id] = s.ranks + delta;
                change(next);
            };
            if (button({a, v, 23, 24}, "-", 3, floor ? "Reserved for cantrips: " + to_string(floor) : "Remove rank",
                       s.ranks > floor))
                rank(-1);
            center({a + 23, v, 44, 24}, to_string(s.ranks) + "/" + to_string(cap), s.ranks > cap ? red : ink, 14,
                   2);
            if (button({a + 67, v, 23, 24}, "+", 3, "Buy a rank", s.ranks < cap && remain > 0))
                rank(1);
            text((bonus < 0 ? "-" : "+") + to_string(abs(bonus)) + " =", a + 93, v + 5, 14,
                 bonus < 0 ? red : oxblood, 1, 36);
            diamond(right - 14, v + 12, 13, night);
            center({right - 33, v, 38, 24}, to_string(total), gold, 14, 2);
        }
        f.y += (n + columns - 1) / columns * 35;
    }
    if (f.y < y + 70)
        paragraph(f, "No skills found.");
    finish(f);
}
void App::sheet(R r) {
    Flow f{r.x, r.y, r.width};
    auto banner = f.row(100, 14);
    card(banner, night, gold);
    diamond(f.x + 58, banner.y + 50, 44, ochre);
    diamond(f.x + 58, banner.y + 50, 40, deep);
    insignia(f.x + 58, banner.y + 50, 26, "Review", gold);
    auto next = p;
    if (field({f.x + 120, banner.y + 14, f.w * .42f, 41}, "name", next.name, "Inscribe your name..."))
        change(next);
    text(join({p.race, p.identity, p.profession, "Level 1"}), f.x + 120, banner.y + 62, 20, cream, 2, f.w * .5f);
    int k = 0;
    for (string title : {"Favor", "Pain tolerance", "Uri threshold"}) {
        float x = f.x + f.w * (.64f + .14f * k);
        text(title, x, banner.y + 19, 16, gold, 2, 132, .5);
        text(k == 0        ? to_string(c.favor)
             : k == 1      ? to_string(c.painTolerance)
             : c.canUseUri ? to_string(fatigueInterval(c))
                           : "Blocked",
             x, banner.y + 43, 29, cream, 2, 110, .5);
        k++;
    }
    auto row = f.row(78, 12);
    for (int i = 0; i < 6; i++) {
        float w = f.w / 6, x = f.x + i * w;
        R stat{x, row.y, w - 6, 78};
        card(stat, hit(stat) ? cream : honey, line);
        if (action(stat, "Attributes · " + describeOption(Options{"focus", "endurance", "intelligence", "speed",
                                                                  "will", "strength"}[i])))
            go(S::Race);
        text(stats[i], x + w / 2, row.y + 7, 19, oxblood, 2, w - 10, .5);
        text(to_string(c.attributes[i]), x + w / 2, row.y + 28, 29, ink, 2, 80, .5);
        for (int j = 0; j < c.attributes[i]; j++)
            diamond(x + w / 2 + (j - (c.attributes[i] - 1) * .5f) * 9, row.y + 66, 3, ochre);
    }
    auto column = [&](int index, string id) {
        float step = (r.width + 8) / 4;
        return panel("sheet:" + id, {r.x + index * step, f.y, step - 8, r.y + r.height - f.y});
    };
    auto heading = [&](Flow& col, S dest, string title = "") {
        auto r = col.row(37, 4);
        card(r, hit(r) ? oxblood : night, line);
        if (dest == S::Equipment)
            emblem(r.x + 23, r.y + 18, 13, 6, gold);
        else
            insignia(r.x + 23, r.y + 18, 13, title.empty() ? pages[int(dest)] : title, gold);
        text(title.empty() ? pages[int(dest)] : title, r.x + 46, r.y + 6, 20, gold, 2, r.width - 70);
        arrow(r.x + r.width - 17, r.y + 18, false, gold);
        if (action(r, "Edit " + pages[int(dest)]))
            go(dest);
    };
    map<string, int> occurrences;
    auto entry = [&](Flow& col, string name, string detail, string summary = "") {
        string id = "sheet:" + name + ":" + to_string(occurrences[name]++);
        bool& open = folded[id];
        bool clipped = width(detail, 14) > col.w - 26 || width(name, 16, 2) > col.w - 24;
        if (!clipped || summary.empty())
            summary = detail;
        bool expanded = clipped && open;
        Flow measure{0, 4, col.w - 32};
        if (expanded) {
            paragraph(measure, name, oxblood, 16, true);
            paragraph(measure, detail, ink, 15, true);
        }
        auto r = col.row(expanded ? measure.y + 3 : 47, 3);
        box(r, clipped && hit(r) ? honey : Fade(cream, .48f));
        diamond(r.x + 8, r.y + 13, 4, ochre);
        if (clipped)
            arrow(r.x + r.width - 14, r.y + 14, expanded, ochre);
        if (expanded) {
            Flow desc{r.x + 18, r.y + 4, col.w - 32};
            paragraph(desc, name, oxblood, 16);
            paragraph(desc, detail, ink, 15);
        } else {
            text(name, r.x + 18, r.y + 3, 16, oxblood, 2, r.width - (clipped ? 44 : 24));
            text(summary, r.x + 18, r.y + 24, 14, ink, 0, r.width - 26);
        }
        rule(r.x, r.y + r.height - 1, r.width, Fade(ochre, .4f));
        if (clipped && action(r, (open ? "Collapse · " : "Expand · ") + name))
            open = !open;
    };
    auto left = column(0, "race");
    heading(left, S::Race, "Race");
    for (auto& d : c.racialFeatures) {
        if (d.id == "heartfire") {
            const auto& aspect = c.racialChoices.at("heartfire_aspect");
            entry(left, d.name + " · " + pretty(aspect),
                  gameCatalog()["heartfire_descriptions"][aspect].asString() + " " + d.rule);
        } else
            entry(left, d.name, d.rule);
    }
    for (auto& d : b.choices)
        if (d.section == S::Race && d.key != "heart" && !d.key.starts_with("lang:"))
            paragraph(left, d.label + ": " + pretty(p.picks.at(d.key)), ink, 15);
    small(left, c.literate ? "Languages · Literate" : "Languages · Illiterate");
    for (auto& lang : c.languages)
        entry(left, lang, describeOption(lang));
    for (auto& lang : c.understoodLanguages)
        entry(left, lang, describeOption(lang), "Understood only");
    for (auto& pet : c.companions)
        entry(left, pet.name + " · " + pretty(pet.profile), describeOption(pet.profile));
    heading(left, S::Skills, "Traits");
    for (auto& t : c.traits)
        for (auto& def : traitDefinitions())
            if (def.id == t.id) {
                string detail = def.summary;
                if (t.details.contains("variant")) {
                    auto variant = t.details.at("variant");
                    auto& v = gameCatalog()["presets"][t.id][variant];
                    detail += " " + pretty(variant) + " · " +
                              pretty(v["trigger"].asString() + " → " + v["action"].asString());
                }
                entry(left, def.name, detail);
            }
    finish(left);
    auto mid = column(1, "class");
    heading(mid, S::Class);
    auto& guide = gameCatalog()["guide"];
    auto ability = [&](string name) { entry(mid, pretty(name), guide[name].asString()); };
    ability(c.coreAbility);
    for (auto& t : c.tenets)
        ability(t);
    for (auto& a : c.abilities)
        if (a != c.coreAbility)
            ability(a);
    for (auto& d : b.choices)
        if (d.section == S::Class && d.key.starts_with("command"))
            entry(mid, pretty(p.picks.at(d.key)), describeOption(p.picks.at(d.key)));
        else if (d.section == S::Class && d.key != "power" && !d.key.starts_with("tenet"))
            paragraph(mid, d.label + ": " + pretty(p.picks.at(d.key)), ink, 15);
    finish(mid);
    auto gear = column(2, "equipment");
    heading(gear, S::Psalms);
    auto psalm = [&](const PsalmDefinition& s, string type) {
        auto label = type + "   ·   " + to_string(s.uriCost) + " Uri";
        auto data = psalmJson(c, s);
        string detail = label + " · " + pretty(s.aspect);
        for (auto& stage : data["mechanisms"]) {
            detail += ". " + pretty(stage["id"].asString());
            if (stage.isMember("range_ft"))
                detail += " " + stage["range_ft"].asString() + " ft";
            if (stage.isMember("radius_ft"))
                detail += " " + stage["radius_ft"].asString() + " ft radius";
            for (auto& effect : data["effects"])
                if (effect["delivery"] == stage["id"])
                    detail += " → " + pretty(effect["id"].asString()) + " (" + effect["uri"].asString() + " Uri)";
        }
        entry(gear, s.name, detail, label + " · " + pretty(s.effect));
    };
    for (auto& s : p.spells)
        psalm(s, c.characterClass == "scion" ? "Inborn Power" : "Cantrip");
    if (p.bound)
        psalm(*p.bound, "Soulbound Sword");
    for (int i = 0; i < int(p.designs.psalms.size()); i++)
        psalm(p.designs.psalms[i],
              find(p.designs.nextRest.begin(), p.designs.nextRest.end(), i) != p.designs.nextRest.end()
                  ? "Memorize at rest"
                  : "Psalm");
    for (auto& a : p.designs.artifices)
        entry(gear, pretty(a.kind) + " · " + a.psalm.name, bindingEffects(c, a));
    for (auto& v : p.designs.formulas) {
        auto plan = formulaJson(v);
        entry(gear, pretty(v.result), potionEffects(v) + " " + plan["reagents_ep"].asString() + " EP per dose.",
              join({v.aspect, v.delivery, v.effect}));
    }
    if (p.spells.empty() && !p.bound && p.designs.psalms.empty() && p.designs.artifices.empty() &&
        p.designs.formulas.empty())
        paragraph(gear, "No psalms or recipes.");
    heading(gear, S::Equipment);
    paragraph(gear,
              to_string(c.resources) + " resources   ·   " + ep(b.equipment.load) + " / " +
                  to_string(b.equipment.limit) + " EP",
              oxblood);
    for (auto& a : c.inventory) {
        auto& d = equipmentById(a.id);
        entry(gear, to_string(a.quantity) + " × " + d.name, pretty(a.storage) + " · " + equipmentDetail(d),
              equipmentSummary(c, d));
        for (auto& s : a.writtenPsalms)
            psalm(s, "Written");
        for (auto& s : a.enchantments)
            psalm(s, pretty(a.id));
    }
    finish(gear);
    auto right = column(3, "skills");
    heading(right, S::Skills, "Skills");
    auto grants = startingSkillGrants(c);
    int scale = 1;
    for (auto& s : c.skills)
        scale = max(scale, totalSkillValue(c, s));
    for (int i = 0; i < 6; ++i) {
        auto rows = skillList(c, i);
        if (rows.empty())
            continue;
        auto band = right.row(24, 2);
        box(band, sand);
        text(stats[i], band.x + 7, band.y + 3, 15, oxblood, 2);
        text("Total", band.x + band.width - 6, band.y + 3, 14, ink, 1, 48, 1);
        for (auto& [key, s] : rows) {
            int total = totalSkillValue(c, s);
            auto row = right.row(23, 1);
            float bar = row.width * .32f, end = row.x + row.width, zero = end - bar - 30;
            box(row, hit(row) ? honey : Fade(cream, .45f));
            text(pretty(key), row.x + 6, row.y + 3, 14, ink, 0, zero - row.x - 10);
            box({zero, row.y + 8, bar, 7}, Fade(ochre, .19f));
            float axis = zero + (c.knowledgeSkillPenalty ? bar * 3 / (scale + 3) : 0);
            float step = (zero + bar - axis) / scale;
            if (total > 0)
                box({axis, row.y + 8, step * total, 7}, ochre);
            if (total < 0)
                box({axis + step * total, row.y + 8, -step * total, 7}, red);
            stroke(axis, row.y + 6, axis, row.y + 17, ink, 1);
            text(to_string(total), end - 4, row.y + 2, 15, total < 0 ? red : ink, 2, 25, 1);
            if (hit(row)) {
                auto sources = modifiers(c, s, grants);
                tip = pretty(key) + " · " + to_string(s.ranks) + " ranks" +
                      (sources.empty() ? "" : " · " + sources) + " = " + to_string(total) + ". " + skillText(key);
            }
        }
    }
    for (auto& i : b.issues)
        paragraph(right, playerMessage(i.reason), i.warning ? ochre : red);
    finish(right);
}
