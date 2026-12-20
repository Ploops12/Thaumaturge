#include "app.hpp"
namespace {
using U = PsalmUse;
const Options mechanismIds = {"contact", "projectile", "area_of_effect", "rune", "sigil"};
const vector<Mechanism> mechanisms = {Contact{}, Projectile{}, Area{}, Rune{}, Sigil{}};
const Options triggers = {"touch", "approach", "break_seal"};
string effectId(const PsalmEffect& e) {
    return visit([](auto& v) { return v.variant; }, e);
}
string outcome(const Json::Value& v) {
    Options parts;
    for (auto& k : v.getMemberNames())
        if (k != "id" && k != "kind" && k != "uri" && k != "requires" && k != "increments" &&
            k != "optional_steps" && k != "uri_per_step" && !v[k].isArray() && !v[k].isObject() && !v[k].isNull()) {
            if (v[k].isBool()) {
                if (v[k].asBool())
                    parts.push_back(k);
            } else
                parts.push_back(k + ": " + v[k].asString());
        }
    return join(parts, " / ");
}
string summonInfo(const string& id) {
    const auto& creature = gameCatalog()["profiles"][id];
    const auto& stats = creature["attributes"];
    int peak = 0;
    for (auto& a : stats)
        peak = max(peak, a.asInt());
    return pretty(creature["size"].asString()) + "  ·  " + pretty(creature["ability"].asString()) + "  ·  Will " +
           stats[4].asString() + "  ·  Highest " + to_string(peak) + " → " + to_string((peak + 1) / 2) + " Uri";
}
string descriptor(const PsalmDefinition& s, string key) {
    auto i = s.descriptors.find(key);
    return i == s.descriptors.end() ? "none" : i->second;
}
string limits(const Character& c, bool bound = false) {
    if (bound)
        return "Soulbound Sword: choose a weapon and conjure or bless it. Use only " + pretty(c.thaumaturgyAspect) +
               ", with no Invocation.";
    if (c.characterClass == "scion")
        return "Inborn Power: " + pretty(c.thaumaturgyAspect) +
               " only. Distinct psalms only. No Invocation. Limit 3 Uri; each matching talent or minor fatigue adds 3.";
    if (c.characterClass == "berserker")
        return "Searing Anger: one cantrip up to 4 Uri while Berserking. No Invocation, summons or study requirement.";
    if (c.characterClass == "ranger")
        return "Nature Bond: one Nature cantrip up to 2 Uri. No summons. Required study ranks are reserved automatically.";
    if (c.characterClass == "magus")
        return "Streamlined Calculations: three distinct cantrips, 2 Uri each at most. No summons. Each school reserves study ranks after bonuses.";
    if (c.characterClass == "prophet")
        return "Anointed: spend 1 Favor to pray. No Uri, Intelligence check, memorization or Source empowerment. Use your best Thaumetic Study +3.";
    return pretty(c.characterClass) + " grants no starting psalms on this path.";
}
} // namespace
string bindingEffects(const Character& c, const Artifice& a) {
    auto spell = psalmJson(c, a.psalm);
    string result =
        a.kind == "perpetual" ? (a.command ? "Continuous until toggled by Selah. " : "Continuous while powered. ")
        : a.kind == "construct"
            ? "Permanent body. " + pretty(a.control) + " control. "
            : (a.vessel.empty() ? "Choose an enchanted vessel" : pretty(a.vessel) + " vessel") +
                  (a.power.empty()
                       ? string(". ")
                       : " · " + pretty(a.power) +
                             (a.powerLimit ? " (" + to_string(a.powerLimit) + " Uri sustained)" : "") + ". ");
    for (auto& stage : spell["mechanisms"]) {
        result += pretty(stage["id"].asString());
        for (auto key : {"range_ft", "radius_ft"})
            if (stage.isMember(key))
                result += " " + stage[key].asString() + (string(key) == "range_ft" ? " ft range" : " ft radius");
        if (stage["precision"].asBool())
            result += " (precise)";
        if (stage.isMember("trigger"))
            result += " on " + pretty(stage["trigger"].asString());
        result += ": ";
        Options effects;
        for (auto e : spell["effects"])
            if (e["delivery"] == stage["id"]) {
                string name = pretty(e["id"].asString());
                for (auto key : {"stage", "sequence", "delivery", "uri_per_step", "optional_steps"})
                    e.removeMember(key);
                if (a.kind == "perpetual" || (a.kind == "construct" && (e["kind"] == "transmutation" ||
                                                                        e["kind"] == "conjuration_illusion")))
                    e.removeMember("minutes");
                if (e["kind"] == "damage")
                    name += " · " + e["instances"].asString() + " × " + pretty(e["damage_type"].asString()) +
                            " damage (" + pretty(e["roll"].asString()) + " roll)";
                else if (e["kind"] == "cure")
                    name += " · remove " + e["instances"].asString() + " × " + pretty(e["remove"].asString());
                else
                    name += " · " + outcome(e);
                effects.push_back(name);
            }
        result += effects.empty() ? "carry to next stage. " : join(effects, " then ") + ". ";
    }
    return result;
}
void App::spells(Flow& f) {
    auto row = f.row(65);
    card(row, night, gold);
    insignia(row.x + 38, row.y + 32, 23, "altar", gold);
    text("Recitation & class gifts", row.x + 80, row.y + 14, 28, gold, 2);
    paragraph(f, limits(c), ink, 18);
    if (!c.canUseUri)
        paragraph(f, pretty(p.race) + " cannot use Uri for ordinary recitation or enchantment.", red);
    if (!c.literate && p.profession != "berserker")
        paragraph(f,
                  canMemorizePsalmInSchool(c, "nature")
                      ? "Without literacy, only Nature can be memorized."
                      : "Cannot memorize psalms. Return to Traits & Skills to gain literacy.",
                  red);
    if (b.spellCount) {
        bool cantrip = c.characterClass != "scion";
        string group = !cantrip                          ? "Inborn Power"
                       : c.characterClass == "ranger"    ? "Nature Bond cantrip"
                       : c.characterClass == "berserker" ? "Searing Anger cantrip"
                                                         : "Cantrips";
        small(f, group + "   /   " + countOf(p.spells.size(), b.spellCount));
        paragraph(f, "Changing only the theme does not create a different psalm.");
        if (int(p.spells.size()) < b.spellCount) {
            auto r = f.row(42);
            if (button({r.x, r.y, r.width * .59f, 42}, cantrip ? "+ Add cantrip" : "+ Add Inborn Power", 1))
                compose(U::Class);
            if (button({r.x + r.width * .61f, r.y, r.width * .39f, 42}, "Suggest remaining", 0,
                       "Fill open slots with editable examples.")) {
                auto next = p;
                suggestPsalms(next);
                if (next.spells.size() == p.spells.size())
                    flash("Check literacy, study requirements and unspent skill points.");
                else
                    change(next);
                return;
            }
        }
        for (int i = 0; i < int(p.spells.size()); i++) {
            auto& v = p.spells[i];
            auto r = f.row(84);
            card(r, cream, line);
            text(v.name, r.x + 13, r.y + 10, 19, ink, 2, r.width - 100);
            text(to_string(v.uriCost) + " Uri", r.x + r.width - 13, r.y + 11, 17, oxblood, 1, 76, 1);
            if (button({r.x + 12, r.y + 41, 94, 33}, "Edit", 2, v.name))
                compose(U::Class, -1, i);
            if (button({r.x + 115, r.y + 41, 119, 33}, "Duplicate", 0,
                       "Duplicate and change at least one component.", int(p.spells.size()) < b.spellCount))
                compose(U::Class, -1, i, true);
            if (button({r.x + r.width - 107, r.y + 41, 95, 33}, "Remove")) {
                auto next = p;
                next.spells.erase(next.spells.begin() + i);
                change(next);
                return;
            }
        }
        if (selectedClassAbilityPoints(c, "Soulbound Sword")) {
            small(f, "Soulbound Sword");
            if (button(f.row(), p.bound ? p.bound->name : "+  Bind a weapon", 1))
                compose(U::Bound);
        }
    }
    auto written = f.row(42);
    card(written, night, line);
    emblem(written.x + 24, written.y + 21, 15, 5, gold);
    text("Written scrolls", written.x + 54, written.y + 8, 20, gold, 2);
    paragraph(
        f,
        "Writing requires an invested rank in each aspect's school. Select a plain scroll in Equipment to inscribe it. Enchantment is available later in play.");
    for (auto& item : p.gear) {
        for (auto& s : item.writtenPsalms)
            paragraph(f, "Scroll: " + s.name);
        for (auto& e : item.enchantments)
            paragraph(f, pretty(item.id) + ": " + e.name + "  /  " + to_string(e.charges) + " charges");
    }
}
void App::compose(U use, int item, int index, bool copy) {
    PsalmDraft d;
    d.use = use;
    d.item = item;
    d.index = copy ? -1 : index;
    auto& s = d.spell;
    if (use == U::Class || use == U::Bound) {
        if (index >= 0)
            s = p.spells.at(index);
        if (use == U::Bound) {

            if (p.bound)
                s = *p.bound;
        }
    } else if (use == U::Artifice)
        s = relic.psalm;
    else if (use == U::Design) {
        if (index >= 0)
            s = p.designs.psalms.at(index);
    } else if (use != U::Practice) {
        if (index >= 0) {
            auto& x = p.gear.at(item);
            if (use == U::Written)
                s = x.writtenPsalms.at(index);
            else {
                s = x.enchantments.at(index);
                d.charges = x.enchantments.at(index).charges;
            }
        }
    }
    until = 0;
    draft = d;
    effectStage.reset();
    edits.clear();
    redos.clear();
    tray = s.aspect.empty() ? "Aspects" : s.mechanisms.empty() ? "Delivery" : "Effects";
    family.clear();

    spellSearch.clear();
    scroll["tray"] = {};
    scroll["composition"] = {};
    scroll["preview"] = {};
    resetFocus();
}
void App::diagram(R r, const PsalmPreview& v) {
    auto& s = v.spell;
    box(r, deep);
    float grid = 24;
    for (float x = r.x + grid; x < r.x + r.width; x += grid)
        stroke(x, r.y, x, r.y + r.height, Fade(cream, .075), 1);
    for (float y = r.y + grid; y < r.y + r.height; y += grid)
        rule(r.x, y, r.width, Fade(cream, .075));
    auto point = [&](V q) { return V{r.x + q.x * r.width, r.y + q.y * r.height}; };
    V a = point(origin), b = point(target);
    if (hit(r)) {
        cursor = MOUSE_CURSOR_CROSSHAIR;
        if (IsMouseButtonPressed(0))
            moving = hypotf(mouse.x - a.x, mouse.y - a.y) < 22 ? 1 : 2;
    }
    if (!IsMouseButtonDown(0))
        moving = 0;
    if (moving && active)
        (moving == 1 ? origin : target) =
            V{clamp((mouse.x - r.x) / r.width, .08f, .92f), clamp((mouse.y - r.y) / r.height, .18f, .68f)};
    auto col = descriptor(s, "appearance"), motion = descriptor(s, "motion"), form = descriptor(s, "form");
    static const map<string, Color> pigments = {
        {"crimson", {255, 106, 86, 255}},     {"pale", cream},
        {"iridescent", {123, 241, 212, 255}}, {"azure", {114, 190, 255, 255}},
        {"amethyst", {212, 147, 255, 255}},   {"verdant", {147, 233, 109, 255}},
        {"copper", {255, 161, 99, 255}}};
    Color light = pigments.contains(col) ? pigments.at(col) : gold;
    string trail = descriptor(s, "trail");
    float clock = GetTime() * .32f;
    int count = int(s.mechanisms.size());
    int stage = count ? (still ? count - 1 : int(clock) % count) : 0;
    float phase = still ? .8f : clock - floorf(clock);
    int radius = 0, range = 0;
    bool sigil = false, rune = false, delivered = false;
    V centerPoint = a;
    scissor(r);
    string caption = "Drag the caster or target", heading = "Choose a delivery";
    bool release = true;
    float px = r.width * .64f / 40;
    if (count) {
        const auto& m = s.mechanisms[stage];
        heading = to_string(stage + 1) + " / " + to_string(count) + "   " + pretty(mechanismIds[m.index()]);
        if (auto q = get_if<Area>(&m)) {
            radius = 15 * (1 + q->extraRadius);
            if (stage)
                centerPoint = b;
            heading += "   " + to_string(radius) + " ft";
            px = min(px, r.height * .32f / radius);
        }
        if (auto q = get_if<Projectile>(&m)) {
            range = 40 * (1 + q->extraRange);
            px = r.width * .64f / range;
            heading += "   " + to_string(range) + " ft";
            delivered = true;
        }
        rune = holds_alternative<Rune>(m);
        sigil = holds_alternative<Sigil>(m);
        if (rune || sigil) {
            delivered = true;
            bool instant =
                sigil && any_of(s.effects.begin(), s.effects.end(), [](auto& e) { return effectId(e) == "blink"; });
            release = instant || phase > .58f;
            if (rune) {
                auto trigger = get<Rune>(m).trigger;
                heading += "   " + pretty(triggers[int(trigger)]);
                caption = release ? "Triggered  ·  inscription consumed"
                                  : "Armed  ·  waiting for " + pretty(triggers[int(trigger)]);
                if (trigger == Trigger::Approach && !release)
                    DrawCircleLinesV(b, 5 * px, Fade(light, .7f));
                if (!release) {
                    stroke(b.x - 32, b.y + 22, b.x + 32, b.y + 22, ochre, 3);
                    DrawPolyLinesEx(b, 4, 23, 0, 2, light);
                    insignia(b.x, b.y, 15, "rune", light);
                    if (trigger == Trigger::BreakSeal) {
                        float gap = max(0.f, phase - .44f) * 78;
                        stroke(b.x - 43, b.y - 16, b.x - gap, b.y - 16, red, 5);
                        stroke(b.x + gap, b.y - 16, b.x + 43, b.y - 16, red, 5);
                    } else {
                        float stop = trigger == Trigger::Approach ? 5 * px : 0.f;
                        DrawCircleV({b.x - stop - 80 + phase * 138, b.y}, 5, cream);
                    }
                }
            } else {
                caption = instant   ? "Blink  ·  immediate"
                          : release ? "Surface mark releases its effect"
                                    : "Visible warning  ·  one round";
                for (int i = 0; i < 16; i++)
                    stroke(a.x + (b.x - a.x) * i / 16, a.y + (b.y - a.y) * i / 16,
                           a.x + (b.x - a.x) * (i + .5) / 16, a.y + (b.y - a.y) * (i + .5) / 16, Fade(cream, .55f));
                DrawPolyLinesEx(b, 6, 23, 30, 2, light);
                DrawPolyLinesEx(b, 3, 19, 90, 2, light);
                DrawPolyLinesEx(b, 3, 19, 270, 2, light);
                if (!release)
                    DrawRing(b, 26, 29, -90, -90 + phase * 620, 48, gold);
            }
        }
    }
    bool outside = range && hypotf(b.x - a.x, b.y - a.y) > range * px + 1;
    if (range) {
        DrawCircleLinesV(a, range * px, Fade(light, .4));
        stroke(a.x, a.y, b.x, b.y, outside ? red : light);
        float t = min(1.f, phase * 1.65f);
        release = t >= 1 && !outside;
        V orb{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
        if (form == "lance")
            stroke(orb.x, orb.y, orb.x - (b.x - a.x) * .12f, orb.y - (b.y - a.y) * .12f, light, 5);
        else
            DrawCircleV(orb, 6, light);
    }
    if (radius) {
        float extent = px * radius;
        DrawCircleV(centerPoint, extent, Fade(light, .14));
        DrawCircleLinesV(centerPoint, extent, light);
        if (!still)
            DrawCircleLinesV(centerPoint, extent * phase, Fade(light, .6));
    }
    V end = delivered ? b : centerPoint;
    for (int i = 0; release && count && i < 15; i++) {
        float t = i / 15.f, angle = 2 * PI * (t + (motion == "spiraling" ? phase : 0)),
              rad = 17 + (form == "blossom" ? cosf(5 * angle) * 6 : 0) +
                    (motion == "pulsing" ? 6 * sinf(phase * 2 * PI) : 0);
        V q{end.x + cosf(angle) * rad, end.y + sinf(angle) * rad};
        if (form == "serpent")
            q = {end.x - 14 + 28 * t, end.y - 26 + t * 52 + 8 * sinf(t * 14 + phase * 6)};
        if (form == "wave")
            q = {end.x - 30 + 60 * t, end.y + 9 * sinf(10 * t + phase * 6)};
        if (form == "star")
            q = {end.x + cosf(angle) * (i % 2 ? 14 : 30), end.y + sinf(angle) * (i % 2 ? 14 : 30)};
        if (form == "spiral")
            q = {end.x + cosf(angle * 2) * t * 32, end.y + sinf(angle * 2) * t * 32};
        if (form == "wings")
            q = {end.x - 38 + 76 * t, end.y - abs(t - .5f) * 45 + 7 * sinf(t * 6 * PI)};
        if (form == "lance")
            q = {end.x + t * 44 - 22, end.y + ((i % 2) ? 1 : -1) * t * 6};
        if (form == "halo")
            DrawCircleLinesV(end, 24, Fade(light, .1f));
        if (motion == "rising")
            q.y += 15 - phase * 32;
        if (motion == "orbiting") {
            q.x += 15 * cosf(phase * 2 * PI);
            q.y += 15 * sinf(phase * 2 * PI);
        }
        if (motion == "cascading")
            q.y += phase * 25 - 12;
        if (motion == "branching" && i % 3 == 0)
            stroke(end.x, end.y, q.x, q.y, light);
        diamond(q.x, q.y, 2, light);
        if (trail != "none") {
            V tail{q.x + cosf(angle) * phase * 30, q.y + sinf(angle) * phase * 30};
            auto tint = Fade(light, 1 - phase * .7f);
            if (trail == "stars")
                sun(tail.x, tail.y, 4, tint);
            else if (trail == "runes")
                insignia(tail.x, tail.y, 5, "trail:" + to_string(i), tint);
            else if (trail == "droplets")
                DrawCircleV(tail, 2.7, tint);
            else if (trail == "petals")
                DrawPoly(tail, 4, 4, angle * 57, tint);
            else if (trail == "ashes")
                diamond(tail.x, tail.y - 16 * phase, 2, Fade(cream, .5f));
            else
                stroke(q.x, q.y, tail.x, tail.y, tint);
        }
    }
    vector<const PsalmEffect*> activeEffects;
    if (release && count)
        for (auto& effect : s.effects)
            if (!carrierOf(effect) || size_t(*carrierOf(effect)) == s.mechanisms[stage].index())
                activeEffects.push_back(&effect);
    if (!activeEffects.empty()) {
        float progress = (rune || sigil || range) ? clamp((phase - .58f) / .42f, 0.f, 1.f) : phase;
        auto& e = *activeEffects[min(activeEffects.size() - 1, size_t(progress * activeEffects.size()))];
        heading += "  ·  " + pretty(effectId(e));
        if (e.index() == size_t(EffectKind::Summon))
            insignia(end.x, end.y, 21, effectId(e), light);
        if (e.index() == size_t(EffectKind::Cure)) {
            stroke(end.x - 10, end.y, end.x + 10, end.y, honey, 4);
            stroke(end.x, end.y - 10, end.x, end.y + 10, honey, 4);
        }
        if (e.index() == size_t(EffectKind::Damage))
            sun(end.x, end.y, 26, light);
        if (e.index() == size_t(EffectKind::Control))
            DrawPolyLinesEx(end, 8, 31, 0, 2, light);
        if (e.index() == size_t(EffectKind::Displacement))
            stroke(end.x, end.y, end.x + 36, end.y, light, 3);
    }
    DrawCircleV(a, 7, cream);
    if (!rune && !sigil)
        diamond(b.x, b.y, 7, light);
    text("YOU", a.x, a.y + 29, 12, cream, 1, 60, .5);
    text(rune ? "INSCRIPTION" : sigil ? "SURFACE" : "TARGET", b.x, b.y + 29, 12, cream, 1, 100, .5);
    text(heading, r.x + 10, r.y + 9, 14, cream, 1, r.width - 16);
    text(outside ? "Beyond projectile range" : caption, r.x + 10, r.y + r.height - 24, 14, light, 1, r.width - 20);
    EndScissorMode();
}
void App::workshop(R r) {
    auto d = *draft;
    auto& s = d.spell;
    bool cls = d.use == U::Class || d.use == U::Bound;
    bool scion = cls && p.profession == "scion";
    if (effectStage && none_of(s.mechanisms.begin(), s.mechanisms.end(),
                               [&](auto& m) { return m.index() == size_t(*effectStage); }))
        effectStage.reset();
    auto view = previewPsalm(p, b, d);
    if (d.use == U::Artifice) {
        if (relic.kind == "endless")
            view.ceiling = 7;
        if (view.error.empty())
            view.error = artificePsalmRestriction(relic.kind, view.breakdown);
    }
    view.error = playerMessage(view.error);

    bool edited = false;
    auto record = [this](PsalmDraft next) {
        auto& steps = next.spell.mechanisms;
        next.spell.delivery = steps.size() > 1 ? Delivery::Series : Delivery::Single;
        if (draft->spell.mechanisms.size() == 1)
            for (auto& effect : next.spell.effects)
                if (!carrierOf(effect))
                    bindEffect(effect, Carrier(draft->spell.mechanisms.front().index()));
        if (next.spell.mechanisms.size() != draft->spell.mechanisms.size() ||
            next.spell.aspect != draft->spell.aspect ||
            next.spell.additionalAspects != draft->spell.additionalAspects ||
            next.spell.targetItem != draft->spell.targetItem) {
            auto valid = effectOptions(c, next.spell,
                                       (next.use == U::Class || next.use == U::Bound) && p.profession != "scion");
            if (erase_if(next.spell.effects, [&](auto& e) {
                    return !contains(valid, effectId(e)) ||
                           (carrierOf(e) && none_of(steps.begin(), steps.end(),
                                                    [&](auto& m) { return m.index() == size_t(*carrierOf(e)); }));
                }))
                flash("Removed effects incompatible with this choice.");
        }
        edits.push_back(*draft);
        redos.clear();
        draft = move(next);
    };
    auto stages = Options{"Aspects", "Delivery", "Effects", "Theme"};
    float segment = r.width / 4;
    for (int i = 0; i < 4; i++) {
        R slot{r.x + i * segment, r.y, segment - 6, 51};
        bool done = i == 0   ? !s.aspect.empty()
                    : i == 1 ? !s.mechanisms.empty()
                    : i == 2 ? !s.effects.empty()
                             : !s.descriptors.empty();
        if (button(slot, to_string(i + 1) + "   " + stages[i], tray == stages[i] ? 1 : 3)) {
            tray = stages[i];
            effectStage.reset();
            scroll["tray"] = {};
            spellSearch.clear();
        }
        insignia(slot.x + 26, slot.y + 25, 14, stages[i], done ? gold : sand);
        if (done)
            diamond(slot.x + slot.width - 20, slot.y + 25, 5, gold);
    }
    r.y += 63;
    r.height -= 63;
    float left = r.width * .28f, right = r.width * .29f, mid = r.width - left - right - 36;
    float x = r.x + left + 18, z = x + mid + 18, foot = r.y + r.height - 54;
    for (float divider : {x - 9, z - 9})
        stroke(divider, r.y, divider, foot - 6, line, 1);
    R composition{x, r.y + 43, mid, foot - r.y - 54};
    string mode = view.cantrip           ? "CANTRIP"
                  : d.use == U::Bound    ? "SOULBOUND SWORD"
                  : cls                  ? "INBORN POWER"
                  : d.use == U::Design   ? (c.characterClass == "prophet" ? "PRAYER" : "PSALM")
                  : d.use == U::Artifice ? "ARTIFICE"
                  : d.use == U::Written  ? "WRITTEN SCROLL"
                                         : "ENCHANTMENT";
    text(mode, w - 235, 19, 16, gold, 2, 215);
    auto aspectLock = [&](const string& id) -> string {
        if (scion && id != c.thaumaturgyAspect)
            return "Inborn Power allows only " + pretty(c.thaumaturgyAspect) + ".";
        if (cls && p.profession == "ranger" && schoolOf(id) != "nature")
            return "Nature Bond permits Nature aspects only.";
        if (cls && p.profession != "berserker" && !canMemorizePsalmInSchool(c, schoolOf(id)))
            return "Requires literacy to memorize this school.";
        return {};
    };
    auto priceOf = [](const string& id) {
        auto& defs = thaumaturgyMechanisms();
        return find_if(defs.begin(), defs.end(), [&](auto& t) { return t.id == id; })->baseUriCost;
    };
    int committed = int(s.additionalAspects.size());
    for (auto& m : s.mechanisms) {
        committed += priceOf(mechanismIds[m.index()]);
        if (auto q = get_if<Projectile>(&m))
            committed += q->extraRange + q->precision;
        if (auto q = get_if<Area>(&m))
            committed += q->extraRadius;
    }
    if (!view.breakdown.empty())
        committed = view.spell.uriCost;
    string budget = "Exceeds the " + to_string(view.ceiling) + " Uri limit.";
    float y = r.y;
    if (tray == "Effects") {
        if (effectStage) {
            if (button({r.x, y, left, 33}, "Via " + pretty(mechanismIds[size_t(*effectStage)]) + "  /  All stages",
                       2, "Show effects for all stages"))
                effectStage.reset();
            y += 39;
        }
        if (button({r.x, y, left, 36},
                   !spellSearch.empty() ? "Clear search"
                   : family.empty()     ? "Effect families   /   usable counts"
                                        : pretty(family) + "    /    Change",
                   3, "Counts show variants within the current Uri limit.",
                   !family.empty() || !spellSearch.empty())) {
            family.clear();
            spellSearch.clear();
            scroll["tray"] = {};
        }
        y += 44;
        if (field({r.x, y, left, 36}, "spellsearch", spellSearch, "Search all effects"))
            scroll["tray"] = {};
        y += 43;
    }
    // The composition is outside the tray scissor. Test the destination before entering the tray.
    const bool dropping = IsMouseButtonReleased(0) && hit(composition);
    auto f = panel("tray", {r.x, y, left, foot - y - 9});
    auto component = [&](string id, string detail, bool enabled = true, bool selected = false, string reason = "") {
        auto row = f.row(66, 6);
        card(row,
             selected   ? honey
             : !enabled ? Color{191, 186, 174, 255}
             : hit(row) ? honey
                        : cream,
             selected ? oxblood : line);
        diamond(row.x + 25, row.y + 32, 21, night);
        insignia(row.x + 25, row.y + 32, 13, id == "metaphysical" ? "effect:metaphysical" : id, gold);
        text(pretty(id), row.x + 54, row.y + 7, 18, enabled ? ink : dim, 2, row.width - 58);
        text(detail, row.x + 54, row.y + 34, 15, enabled ? oxblood : dim, 0, row.width - 58);
        return action(row,
                      !reason.empty()     ? reason
                      : selected          ? "Already selected. Remove it in the center panel."
                      : tray == "Aspects" ? describeOption(id)
                                          : detail,
                      enabled, "part:" + id, pretty(id)) ||
               (enabled && dropping && drag == "part:" + id);
    };
    if (tray == "Aspects") {
        paragraph(f, scion ? "Inborn Power: select " + pretty(c.thaumaturgyAspect) + "."
                           : "Choose a primary aspect, then add delivery and effects.");
        for (auto& id : thaumaturgyAspects()) {
            bool on = id == s.aspect || contains(s.additionalAspects, id);
            auto reason = aspectLock(id);
            if (reason.empty() && !on && !s.aspect.empty() && committed >= view.ceiling)
                reason = budget;
            if (component(id,
                          pretty(schoolOf(id)) + (on                 ? "  /  Selected"
                                                  : s.aspect.empty() ? "  /  Primary"
                                                                     : "  /  +1 Uri"),
                          !on && reason.empty(), on, reason)) {
                if (s.aspect.empty()) {
                    s.aspect = id;
                    tray = "Delivery";
                    scroll["tray"] = {};
                    edited = true;
                    break;
                } else
                    s.additionalAspects.push_back(id);
                edited = true;
            }
        }
    } else if (tray == "Delivery") {
        paragraph(f, "Each stage leads to the next. Bind effects to the stage where they occur.");
        for (int i = 0; i < 5; i++) {
            bool on =
                any_of(s.mechanisms.begin(), s.mechanisms.end(), [&](auto& m) { return int(m.index()) == i; });
            int cost = priceOf(mechanismIds[i]);
            string reason;
            if (!on && committed + cost > view.ceiling)
                reason = budget;
            if (d.use == U::Artifice && relic.kind == "perpetual" && (i >= 3 || (!on && !s.mechanisms.empty())))
                reason = "Perpetual items use one Contact, Projectile or Area.";
            if (component(mechanismIds[i],
                          to_string(cost) + " Uri  /  " +
                              Options{"Touch · Fighting", "40 ft · Aim", "15 ft radius · Speed", "One-use trigger",
                                      "Visible surface"}[i],
                          !on && reason.empty(), on, reason)) {
                if (i == 3) {
                    picker("Rune trigger", triggers, "", [this, record](string id) {
                        auto next = *draft;
                        next.spell.mechanisms.push_back(
                            Rune{Trigger(find(triggers.begin(), triggers.end(), id) - triggers.begin())});
                        record(next);
                        if (next.spell.mechanisms.size() == 1) {
                            tray = "Effects";
                            scroll["tray"] = {};
                        }
                    });
                    continue;
                }
                s.mechanisms.push_back(mechanisms[i]);
                edited = true;
                if (s.mechanisms.size() == 1) {
                    tray = "Effects";
                    scroll["tray"] = {};
                    break;
                }
            }
        }
    } else if (tray == "Effects") {
        auto& variants = gameCatalog()["variants"];
        auto allowed = effectOptions(c, s, view.cantrip);
        auto costs = availableEffectCosts(c, s, view.cantrip, INT_MAX, effectStage);
        map<string, string> blocked;
        if (d.use == U::Artifice && relic.kind != "endless") {
            auto trial = s;
            for (auto& [id, cost] : costs) {
                auto carriers = availableDeliveries(c, s, id, false);
                if (carriers.empty())
                    continue;
                auto carrier = effectStage.value_or(Carrier(
                    find(mechanismIds.begin(), mechanismIds.end(), carriers.front()) - mechanismIds.begin()));
                trial.effects.push_back(makeEffect(id, carrier));
                auto why = artificePsalmRestriction(relic.kind, psalmJson(c, trial), true);
                if (!why.empty())
                    blocked[id] = why;
                trial.effects.pop_back();
            }
            for (auto& [id, why] : blocked)
                costs.erase(id);
        }
        if (family.empty() && spellSearch.empty()) {
            for (auto& def : thaumaturgyEffects()) {
                int count = 0;
                for (auto& [id, cost] : costs)
                    if (variants[id]["kind"] == def.id && cost <= view.ceiling)
                        count++;
                auto row = f.row(71, 6);
                card(row, count ? (hit(row) ? honey : cream) : Color{191, 186, 174, 255}, line);
                insignia(row.x + 25, row.y + 32, 16, def.id, oxblood);
                text(def.name, row.x + 52, row.y + 7, 18, ink, 2, row.width - 101);
                text(to_string(count), row.x + row.width - 14, row.y + 6, 19, oxblood, 2, 45, 1);
                text(def.costSummary, row.x + 52, row.y + 37, 15, dim, 0, row.width - 66);
                if (action(row,
                           count                  ? def.costSummary
                           : s.aspect.empty()     ? "Choose an aspect first."
                           : s.mechanisms.empty() ? "Choose delivery first."
                           : view.cantrip && def.id == "summon"
                               ? "Cantrips cannot summon."
                               : "No usable variants. Open to inspect aspect, delivery and cost restrictions.")) {
                    family = def.id;
                    scroll["tray"] = {};
                    break;
                }
            }
        } else {
            if (family == "summon")
                paragraph(
                    f,
                    "Locate the being or hold a standing bond. Win an opposed Will check to call it. It remains independent and may leave at will. Cost: half its highest attribute, rounded up.",
                    ink, 15);
            int found = 0;
            auto variantsByCost = variants.getMemberNames();
            stable_sort(variantsByCost.begin(), variantsByCost.end(), [&](auto& a, auto& b) {
                auto price = [&](auto& key) { return costs.contains(key) ? costs.at(key) : INT_MAX; };
                return price(a) < price(b);
            });
            for (auto& id : variantsByCost) {
                auto& v = variants[id];
                if (spellSearch.empty() ? v["kind"] != family
                                        : !matches(pretty(id + " " + v["kind"].asString()), spellSearch))
                    continue;
                ++found;
                bool ok = costs.contains(id);
                string why;
                if (ok)
                    why = to_string(costs[id]) + " Uri total" +
                          (costs[id] > view.ceiling ? "  /  Above limit" : "  /  " + pretty(v["kind"].asString()));
                else if (blocked.contains(id))
                    why = blocked.at(id);
                else if (s.aspect.empty())
                    why = "Choose a primary aspect first";
                else if (s.mechanisms.empty())
                    why = "Select delivery first";
                else if (view.cantrip && v["kind"] == "summon")
                    why = "Not available as a cantrip";
                else if (v.isMember("requires") && !contains(allowed, id))
                    why = "Requires " + pretty(v["requires"].asString()) + " and a compatible aspect";
                else if (effectStage && v.isMember("requires") &&
                         v["requires"] != mechanismIds[size_t(*effectStage)])
                    why = "Requires " + pretty(v["requires"].asString()) + " delivery.";
                else if (any_of(s.effects.begin(), s.effects.end(), [&](auto& e) {
                             return effectId(e) == id && (!effectStage || carrierOf(e) == effectStage);
                         }))
                    why = "Already added to this delivery. Increase the existing effect instead.";
                else if (contains(allowed, id))
                    why = effectStage ? "Cannot add to " + pretty(mechanismIds[size_t(*effectStage)]) +
                                            ". Check delivery or duplicate effects."
                                      : "Incompatible with current delivery or effects";
                else {
                    Options aspects;
                    for (auto& a : v["aspects"])
                        aspects.push_back(a.asString());
                    why = scion && !s.targetItem.empty() ? "Choose a matching weapon or blessing"
                                                         : "Requires: " + join(aspects, ", ");
                }
                if (component(id, why, ok && costs.at(id) <= view.ceiling, false,
                              ok && costs.at(id) > view.ceiling ? budget : why)) {
                    auto methods = availableDeliveries(c, s, id, view.cantrip);
                    if (effectStage)
                        erase_if(methods, [&](auto& id) { return id != mechanismIds[size_t(*effectStage)]; });
                    if (methods.empty())
                        continue;
                    if (methods.size() == 1) {
                        s.effects.push_back(
                            makeEffect(id, Carrier(find(mechanismIds.begin(), mechanismIds.end(), methods.front()) -
                                                   mechanismIds.begin())));
                        edited = true;
                    } else {
                        Options all;
                        for (auto& m : s.mechanisms)
                            all.push_back(mechanismIds[m.index()]);
                        picker("Deliver " + pretty(id) + " through", all, "", [this, id, record](string method) {
                            auto n = *draft;
                            n.spell.effects.push_back(
                                makeEffect(id, Carrier(find(mechanismIds.begin(), mechanismIds.end(), method) -
                                                       mechanismIds.begin())));
                            record(n);
                        });
                        for (auto& stage : all)
                            if (!contains(methods, stage))
                                disabledChoices[stage] = "This stage is incompatible with " + pretty(id) +
                                                         " or already carries this kind of effect.";
                    }
                }
                if (v["kind"] == "summon")
                    paragraph(f, summonInfo(id), ok ? ink : dim, 15);
                else if (ok && costs.at(id) <= view.ceiling && hit({f.x, f.y - 68, f.w, 62}))
                    tip = outcome(v);
            }
            if (!found)
                paragraph(f, "No matching effects.");
            paragraph(f,
                      "Click a component or drag it into the composition. Dimmed choices show their requirements.");
        }
    } else {
        paragraph(f, "Style only. These choices change the name and presentation, never cost, accuracy or damage.");
        if (!s.descriptors.empty() && button(f.row(32), "Clear style")) {
            s.descriptors.clear();
            edited = true;
        }
        auto& themes = gameCatalog()["descriptors"];
        for (string group : {"appearance", "form", "motion", "trail", "sound"}) {
            small(f, group + "   /   " + pretty(descriptor(s, group)));
            int i = 0;
            for (auto& item : themes[group]) {
                auto id = item.asString();
                bool selected = descriptor(s, group) == id;
                float half = f.w / 2;
                if (button({f.x + (i % 2) * half, f.y, half - 4, 33}, pretty(id), selected ? 1 : 0,
                           "Select again to remove")) {
                    if (selected)
                        s.descriptors.erase(group);
                    else
                        s.descriptors[group] = id;
                    edited = true;
                }
                if (++i % 2 == 0)
                    f.y += 37;
            }
            if (i % 2)
                f.y += 37;
        }
    }
    finish(f);
    string limit =
        view.ceiling == INT_MAX ? "" : "   " + to_string(committed) + " / " + to_string(view.ceiling) + " Uri";
    card({x, r.y, mid - 91, 35}, cls ? oxblood : night, gold);
    center({x, r.y, mid - 91, 35}, mode + limit, gold, 17, 2);
    if (button({x + mid - 85, r.y, 80, 35}, "Clear")) {
        s = {};
        tray = "Aspects";
        family.clear();
        spellSearch.clear();
        scroll["tray"] = {};
        edited = true;
    }
    if (drag.starts_with("part:"))
        box(composition, honey);
    f = panel("composition", composition);
    if (d.use == U::Bound) {
        small(f, "Bound weapon");
        if (dropdown(f.row(), pretty(s.targetItem)))
            picker("Weapon", presetOptions("soulbound"), s.targetItem, [this, record](string id) {
                auto n = *draft;
                n.spell.targetItem = id;
                record(n);
            });
    }
    small(f, s.aspect.empty() ? "Primary aspect" : "Primary aspect   /   " + schoolOf(s.aspect));
    auto primaryRow = f.row(35, 4);
    if (dropdown(primaryRow, pretty(s.aspect))) {
        auto ids = thaumaturgyAspects();
        picker("Primary aspect", ids, s.aspect, [this, record](string id) {
            auto n = *draft;
            auto& v = n.spell;
            erase(v.invocationAspects, v.aspect);
            erase(v.additionalAspects, id);
            v.aspect = id;
            record(n);
        });
        for (auto& id : ids)
            if (auto why = aspectLock(id); !why.empty())
                disabledChoices[id] = why;
    }
    Options aspects = s.additionalAspects;
    if (!s.aspect.empty())
        aspects.insert(aspects.begin(), s.aspect);
    bool directOnly = scion || (cls && p.profession == "berserker");
    for (auto& id : aspects) {
        bool primary = id == s.aspect, invoke = contains(s.invocationAspects, id);
        if (!primary) {
            auto row = f.row(30, 4);
            text("+ " + pretty(id), row.x + 5, row.y + 5, 16, ink, 2, row.width - 44);
            if (button({row.x + row.width - 34, row.y, 34, 30}, "X")) {
                erase(s.additionalAspects, id);
                erase(s.invocationAspects, id);
                edited = true;
                continue;
            }
        }
        auto row = f.row(31, 4);
        float half = row.width / 2;
        if (button({row.x, row.y, half - 2, 31}, pretty(schoolOf(id)), !invoke ? 2 : 0,
                   "Direct: use the aspect’s own Thaumetic Study skill.") &&
            invoke) {
            erase(s.invocationAspects, id);
            edited = true;
        }
        if (button({row.x + half + 2, row.y, half - 2, 31}, "Invocation", invoke ? 2 : 0,
                   directOnly
                       ? mode + " forbids Invocation."
                       : "Use Invocation study instead. Pay 1 extra talent of Source when casting this aspect.",
                   !directOnly) &&
            !invoke) {
            s.invocationAspects.push_back(id);
            edited = true;
        }
    }
    if (!aspects.empty() && !directOnly)
        paragraph(
            f,
            "Choose the Study skill now; it sets eligibility and required ranks. Invocation replaces the native school and costs 1 matching Source talent per invoked aspect when cast.",
            dim, 14);
    small(f, "Delivery & effects");
    if (s.mechanisms.empty() && button(f.row(), "+  Add mechanism")) {
        tray = "Delivery";
        scroll["tray"] = {};
    }
    if (s.mechanisms.size() > 1)
        paragraph(
            f,
            "Drag a delivery to reorder its entire stage. Drag an effect to a compatible stage or another effect to change its order.");
    auto inlineScale = [&](R row, float& edge, int& extra, string amount, string unit, int price, Color color) {
        edge -= 123;
        float y = row.y + (row.height - 25) / 2;
        auto hint = unit + " · +" + to_string(price) + " Uri per step";
        if (button({edge, y, 25, 25}, "-", 0, "Reduce " + unit, extra > 0)) {
            --extra;
            edited = true;
        }
        R label{edge + 25, y, 70, 25};
        center(label, amount, color, 14, 1);
        if (hit(label))
            tip = hint;
        bool room = view.ceiling - committed >= price;
        if (button({edge + 95, y, 25, 25}, "+", 0, room ? hint : budget, room && extra < 10000)) {
            ++extra;
            edited = true;
        }
    };
    // Resolve drops after drawing so no references into the spell are invalidated mid-frame.
    int stageFrom = -1, effectFrom = -1, stageTo = -1, effectTo = -1;
    for (int i = 0; i < int(s.mechanisms.size()); ++i)
        if (drag == "stage:" + to_string(i))
            stageFrom = i;
    for (int i = 0; i < int(s.effects.size()); ++i)
        if (drag == "effect:" + to_string(i))
            effectFrom = i;
    auto grip = [&](R r, Color tint, string payload, string label) {
        for (int j = -1; j <= 1; j++)
            stroke(r.x + 6, r.y + r.height / 2 + j * 4, r.x + 16, r.y + r.height / 2 + j * 4, tint, 2);
        action(r, "Drag to reorder or change delivery", true, payload, label);
    };
    if ((effectFrom >= 0 || stageFrom >= 0) && hit(composition)) {
        float direction = mouse.y < composition.y + 26                        ? -1
                          : mouse.y > composition.y + composition.height - 26 ? 1
                                                                              : 0;
        scroll["composition"].offset += direction * GetFrameTime() * 380;
    }
    for (int stage = 0; stage < int(s.mechanisms.size()); ++stage) {
        int i = stage;
        auto& m = s.mechanisms[stage];
        auto row = f.row(35);
        card(row, night, ochre);
        float edge = row.x + row.width - 32;
        if (button({edge, row.y + 4, 27, 27}, "X", 0, "Remove this delivery and its effects")) {
            s.mechanisms.erase(s.mechanisms.begin() + i);
            edited = true;
            break;
        }
        if (auto q = get_if<Projectile>(&m)) {
            bool narrow = row.width < 395;
            float pw = narrow ? 57 : 96;
            edge -= pw + 4;
            if (button(
                    {edge, row.y + 4, pw, 27},
                    narrow ? (q->precision ? "Spot" : "Aim") : (q->precision ? "Precise" : "Precision"),
                    q->precision ? 4 : 0,
                    committed >= view.ceiling && !q->precision
                        ? budget
                        : "Aim rolls to hit. Precision targets a specific spot for +1 Uri, without changing accuracy or range.",
                    q->precision || committed < view.ceiling)) {
                q->precision = !q->precision;
                edited = true;
            }
            inlineScale(row, edge, q->extraRange, to_string(40 * (1 + q->extraRange)) + " ft", "range by 40 ft", 1,
                        gold);
        }
        if (auto q = get_if<Area>(&m))
            inlineScale(row, edge, q->extraRadius, to_string(15 * (1 + q->extraRadius)) + " ft", "radius by 15 ft",
                        1, gold);
        string name = to_string(i + 1) + ". " +
                      (holds_alternative<Area>(m) ? "Area radius" : pretty(mechanismIds[m.index()]));
        if (s.mechanisms.size() > 1)
            grip({row.x, row.y, edge - row.x, row.height}, gold, "stage:" + to_string(stage), name);
        text(name, row.x + 24, row.y + 8, 17, gold, 2, edge - row.x - 27);
        float start = f.y;
        f.x += 14;
        f.w -= 14;
        if (holds_alternative<Sigil>(m))
            paragraph(
                f,
                "Place on a visible surface. The mark warns targets for one round. Blink or spending 1 Source talent makes it immediate.",
                dim, 15);
        if (holds_alternative<Rune>(m))
            paragraph(
                f,
                "Inscribe a surface and store Uri there. When triggered it releases its effects once at the inscription, then vanishes.",
                dim, 15);
        if (auto q = get_if<Rune>(&m))
            if (dropdown(f.row(32), "Trigger: " + pretty(triggers[int(q->trigger)])))
                picker("Rune trigger", triggers, triggers[int(q->trigger)], [this, i, record](string id) {
                    auto n = *draft;
                    get<Rune>(n.spell.mechanisms[i]).trigger =
                        Trigger(find(triggers.begin(), triggers.end(), id) - triggers.begin());
                    record(n);
                });
        rule(f.x, f.y, f.w, line);
        f.y += 6;
        for (int i = 0; i < int(s.effects.size()); ++i) {
            auto& e = s.effects[i];
            if (carrierOf(e).value_or(Carrier(s.mechanisms.front().index())) != Carrier(m.index()))
                continue;
            string id = effectId(e);
            auto& v = gameCatalog()["variants"][id];
            auto row = f.row(36);
            box(row, sand);
            float edge = row.x + row.width - 30;
            if (button({edge, row.y + 5, 26, 26}, "X", 0, "Remove effect")) {
                s.effects.erase(s.effects.begin() + i);
                edited = true;
                break;
            }
            visit(
                [&](auto& q) {
                    if constexpr (requires { q.increments; }) {
                        if (id == "blink" || v["permanent"].asBool())
                            return;
                        string kind = v["kind"].asString();
                        bool instances = kind == "damage" || kind == "cure";
                        int step = kind == "displacement"                       ? 15
                                   : kind == "curse"                            ? 5
                                   : kind == "cloak" || kind == "transmutation" ? 30
                                                                                : 1;
                        string unit = instances                ? " hits"
                                      : kind == "displacement" ? " ft"
                                      : kind == "evocation"    ? " acts"
                                      : step > 1               ? " min"
                                                               : " h";
                        if (kind == "cure")
                            unit = " cures";
                        auto single = unit;
                        if (single.ends_with("s"))
                            single.pop_back();
                        inlineScale(row, edge, q.increments,
                                    to_string(step * (q.increments + 1)) + (q.increments ? unit : single),
                                    to_string(step) + single, instances ? 2 : 1, ink);
                    }
                },
                e);
            if (auto q = get_if<Divination>(&e); q && id == "detect_living")
                inlineScale(row, edge, q->areaIncrements, to_string(10 * (1 + q->areaIncrements)) + " min",
                            "duration by 10 min", 1, ink);
            R titleBox{row.x, row.y, edge - row.x - 4, row.height};
            if (s.effects.size() > 1 || s.mechanisms.size() > 1)
                grip(titleBox, ink, "effect:" + to_string(i), pretty(id));
            text(pretty(id), row.x + 24, row.y + 8, 16, ink, 1, titleBox.width - 24);
            if (hit(titleBox))
                tip = pretty(id) + " · " + outcome(v);
            if (effectFrom >= 0 && hit(row))
                effectTo = i;
            auto scaleEffect = [&](string label, int& value, int price = 1) {
                int limit =
                    view.ceiling == INT_MAX ? 10000 : clamp(value + (view.ceiling - committed) / price, 0, 10000);
                edited |= step(f, label, value, 0, limit, "",
                               "Each increase costs " + to_string(price) + " Uri. " + budget);
            };
            if (auto q = get_if<Divination>(&e); q && id != "detect_living") {
                scaleEffect("Past hours +", q->pastHours);
                scaleEffect("Future 30 min +", q->futureHalfHours);
                scaleEffect("Miles +", q->miles);
            }
            if (v["kind"] == "summon") {
                paragraph(f, summonInfo(id), ink, 15);
                paragraph(
                    f, "Opposed Will after locating or bonding. The being acts freely and can return home at will.",
                    dim, 15);
            } else
                paragraph(f, outcome(v), dim, 14);
        }
        if (button(f.row(31, 6), "+ Effect on " + pretty(mechanismIds[m.index()]),
                   effectStage == Carrier(m.index()) ? 2 : 0)) {
            effectStage = Carrier(m.index());
            tray = "Effects";
            family.clear();
            spellSearch.clear();
            scroll["tray"] = {};
        }
        R targetBox{row.x, row.y, row.width, f.y - row.y};
        if ((stageFrom >= 0 || effectFrom >= 0) && hit(targetBox)) {
            stageTo = stage;
            DrawRectangleLinesEx(effectTo >= 0 ? R{f.x, mouse.y - 2, f.w, 4} : targetBox, 3, oxblood);
        }
        f.x -= 14;
        f.w += 14;
        stroke(f.x + 5, start - 8, f.x + 5, f.y - 20, ochre, 2);
        diamond(f.x + 5, f.y - 20, 5, ochre);
        f.y += 6;
    }
    if (!s.mechanisms.empty() && button(f.row(33), "+ Add delivery stage", 3)) {
        tray = "Delivery";
        scroll["tray"] = {};
    }
    if (d.use == U::Enchant || d.use == U::BuyScroll) {
        bool single = d.item < 0 || p.gear[d.item].id == "scroll" || p.gear[d.item].id == "enchanted_scroll";
        if (!single && c.attributes[2] > 1)
            edited |= step(f, "Charges", d.charges, 1, c.attributes[2]);
        paragraph(f, to_string(d.charges) + " Uri storage. +50 resources per enchantment.");
    }
    finish(f);
    if (stageTo >= 0 && IsMouseButtonReleased(0)) {
        auto relocate = [](auto& list, int from, int to) {
            auto entry = list[from];
            list.erase(list.begin() + from);
            list.insert(list.begin() + to, move(entry));
        };
        if (stageFrom >= 0 && stageFrom != stageTo) {
            relocate(s.mechanisms, stageFrom, stageTo);
            edited = true;
        } else if (effectFrom >= 0 && effectFrom != effectTo) {
            auto& effect = s.effects[effectFrom];
            auto carrier = Carrier(s.mechanisms[stageTo].index());
            bool same = carrierOf(effect).value_or(Carrier(s.mechanisms.front().index())) == carrier;
            if (!same && !contains(availableDeliveries(c, s, effectId(effect), view.cantrip, effectFrom),
                                   mechanismIds[size_t(carrier)]))
                flash("This delivery cannot carry " + pretty(effectId(effect)) + " with the current effects.");
            else {
                if (!same)
                    bindEffect(effect, carrier);
                int dest = effectTo < 0 ? int(s.effects.size()) - 1 : effectTo;
                if (dest != effectFrom)
                    relocate(s.effects, effectFrom, dest);
                edited = !same || dest != effectFrom;
            }
        }
    }
    if (edited)
        record(d);
    R graph{z, r.y, right, clamp(r.height * .33f, 165.f, 280.f)};
    diagram(graph, view);
    f = panel("preview", {z, r.y + graph.height + 8, right, foot - r.y - graph.height - 16});
    bool prayer = c.characterClass == "prophet" && d.use == U::Design;
    if (prayer)
        paragraph(f, limits(c), oxblood);
    else if (d.use == U::Design)
        paragraph(
            f,
            "Design only. Writing requires literacy and invested study. Memorization normally follows a short rest.",
            oxblood);
    if (d.use == U::Artifice)
        paragraph(f, "Binding for " + pretty(relic.kind) + ". Return to the bench to check materials.", oxblood);
    if (cls)
        paragraph(f, limits(c, d.use == U::Bound), oxblood, 16);
    auto& j = view.breakdown;
    if (!j.empty()) {
        text(to_string(view.spell.uriCost) + " Uri" +
                 (view.ceiling == INT_MAX ? "" : "  /  " + to_string(view.ceiling) + " maximum"),
             f.x, f.y, 23, oxblood, 2, f.w);
        f.y += 32;
        Options parts;
        for (const auto& effect : s.effects)
            parts.push_back(effectId(effect));
        paragraph(f, pretty(s.aspect) + "  /  " + join(parts, " + "), ink, 17);
        paragraph(f, view.spell.name, oxblood, 18);
    }
    if (!view.error.empty())
        paragraph(f, view.error, s.effects.empty() ? dim : red);
    if (!j.empty()) {
        small(f, "Release order");
        int n = 0;
        for (auto& stage : j["mechanisms"]) {
            Options effects;
            for (auto& effect : j["effects"])
                if (effect["delivery"] == stage["id"])
                    effects.push_back(effect["id"].asString());
            ++n;
            paragraph(f,
                      to_string(n) + ". " + pretty(stage["id"].asString()) + "  ·  " +
                          (effects.empty()
                               ? (n == int(j["mechanisms"].size()) ? "no bound effects" : "carry to next stage")
                               : join(effects, " then ")),
                      ink, 15);
        }
        small(f, "Cost breakdown");
        auto cost = [&](string name, int value) {
            text(pretty(name), f.x, f.y, 16, ink, 0, f.w - 62);
            text("+" + to_string(value), f.x + f.w, f.y, 16, oxblood, 1, 60, 1);
            f.y += 24;
        };
        cost("Additional aspects", j["aspect_uri"].asInt());
        for (auto k : {"effects", "mechanisms"})
            for (auto& row : j[k])
                cost(row["id"].asString(), row["uri"].asInt());
        auto pay = psalmPayment(c, view.spell, 0);
        if (view.cantrip)
            paragraph(f, "Cantrip: no Uri spent or Intelligence check.");
        else if (prayer) {
            int best = 0;
            for (auto& skill : c.skills)
                if (skill.id == "thaumetic_study")
                    best = max(best, totalSkillValue(c, skill));
            paragraph(f, "Prayer study limit: " + to_string(best + 3) + " Uri.",
                      view.spell.uriCost > best + 3 ? red : ink);
        } else if (scion)
            paragraph(
                f,
                "Inborn Power: no check, Uri expenditure or study ranks. Maintain one timed effect with concentration.");
        else
            paragraph(f,
                      "Standard recitation: Intelligence + d20 vs " + to_string(10 + pay.uriAfterReductions) + ".");
        if (!scion && !prayer) {
            small(f, view.cantrip ? "Study requirements" : "Study channels");
            Options channels;
            for (auto& a : aspects) {
                auto school = contains(s.invocationAspects, a) ? string("invocation") : schoolOf(a);
                if (contains(channels, school))
                    continue;
                channels.push_back(school);
                int total = 0, ranks = 0;
                for (auto& skill : c.skills)
                    if (skill.id == "thaumetic_study" && skill.specialization == school) {
                        total = totalSkillValue(c, skill);
                        ranks = skill.ranks;
                    }
                string summary =
                    pretty(school) + ": " + to_string(total) + " total, " + to_string(ranks) + " invested";
                if (view.cantrip && p.profession != "berserker") {
                    auto trial = c;
                    if (p.profession == "ranger")
                        trial.rangerCantrips = {view.spell};
                    else
                        trial.cantrips = {view.spell};
                    auto n = requiredCantripRanks(trial)[school];
                    summary += ". Minimum ranks: " + to_string(n);
                }
                if (!view.cantrip || p.profession != "berserker")
                    paragraph(f, summary, dim, 15);
            }
        }
        if (!prayer && !view.cantrip) {
            small(f, "Source   /   at cast time");
            paragraph(
                f,
                "Source is measured in talents. At casting, spend a talent matching a psalm aspect to pay for one optional increase, never the base cost. Empowerment skips the Intelligence check and guarantees recitation Will checks. Nothing is reserved.");
            if (pay.invocationTalents)
                paragraph(f,
                          "Invocation also requires " + to_string(pay.invocationTalents) +
                              " matching talent(s). This payment alone does not waive the Intelligence check.",
                          oxblood);
            if (scion)
                paragraph(f, "Beyond 3 Uri: " + to_string(pay.scionExtensionUnits) +
                                 " additional matching talents or instances of minor fatigue.");
        } else if (view.cantrip && pay.invocationTalents)
            paragraph(f, "Invocation requires " + to_string(pay.invocationTalents) + " Source talent(s).");
        for (auto& row : j["effects"])
            paragraph(f, outcome(row));
    }
    finish(f);
    rule(r.x, foot - 5, r.width, line);
    text("Psalm name", r.x + 155, foot + 13, 19, cream, 2);
    auto title = s.customName;
    if (field({r.x + 286, foot + 5, z - r.x - 304, 41}, "psalm_title", title,
              view.error.empty() ? "Auto: " + view.spell.name : "Optional · leave blank for automatic naming")) {
        auto next = *draft;
        next.spell.customName = title;
        next.spell.name.clear();
        record(next);
    }
    if (button({r.x, foot + 5, 117, 41}, "Cancel")) {
        if (edits.empty())
            draft.reset();
        else
            confirm("Discard edits to this psalm?", [this] { draft.reset(); });
    }
    if (button({z, foot + 5, right, 41},
               d.use == U::Design      ? (d.index < 0 ? "Save psalm" : "Update psalm")
               : d.use == U::Artifice  ? "Return to bench"
               : d.use == U::BuyScroll ? "Buy enchanted scroll"
                                       : "Confirm psalm",
               1, view.error, view.error.empty())) {
        CreationPlan next;
        auto final = previewPsalm(p, b, *draft, &next);
        if (final.error.empty()) {
            if (d.use == U::Artifice) {
                relic.psalm = final.spell;
                draft.reset();
                return;
            }
            change(next);
            if (d.use == U::Design) {
                artsTab = 0;
                flash("Psalm saved to Thaumaturgy.");
                scroll["arts"] = {};
            }
            if (d.use == U::BuyScroll)
                owned = int(p.gear.size()) - 1;
            draft.reset();
            if (d.use != U::Design)
                flash("Psalm committed.");
        } else
            flash(final.error);
    }
}
