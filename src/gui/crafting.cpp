#include "app.hpp"

string potionEffects(const Formula& v) {
    auto& alchemy = gameCatalog()["alchemy"];
    auto desc = alchemy["outcomes"][v.result]["description"].asString();
    if (v.effect == "damage") {
        auto plan = formulaJson(v);
        desc += " Endurance vs the brewing roll.";
        if (v.delivery != "grenade")
            desc += " After 10 seconds, repeat every " + plan["repeat_seconds"].asString() + " s.";
    }
    return desc + " " + alchemy["delivery"][v.delivery]["rule"].asString();
}
void App::arts(R r) {
    Options paths = {"Psalms", "Artificing", "Alchemy"};
    float cell = r.width / 3;
    for (int i = 0; i < 3; i++) {
        R slot{r.x + cell * i, r.y, cell - 6, 51};
        static const Options subtitles{"Shape a prayer from aspects, deliveries and effects",
                                       "Bind a psalm to an item or a permanent body",
                                       "Combine reagents, delivery and outcome"};
        const Color accents[] = {{102, 34, 26, 255}, {105, 63, 26, 255}, {39, 78, 63, 255}};
        card(slot, i == artsTab ? accents[i] : hit(slot) ? dim : night, i == artsTab ? gold : line);
        diamond(slot.x + 33, slot.y + 25, 23, accents[i]);
        insignia(slot.x + 33, slot.y + 25, 16, paths[i], gold);
        text(paths[i], slot.x + 66, slot.y + 3, 21, gold, 2);
        text(subtitles[i], slot.x + 66, slot.y + 28, 15, cream, 0, slot.width - 80);
        if (i == artsTab)
            rule(slot.x, slot.y + 49, slot.width, gold);
        if (action(slot, subtitles[i]) && i != artsTab) {
            artsTab = i;
            editingDesign = -1;
            scroll["arts"] = {};
            scroll["recipe"] = {};
        }
    }
    r.y += 65;
    r.height -= 65;
    if (artsTab == 1 || artsTab == 2) {
        laboratory(r);
        return;
    }
    float split = r.width * .42f;
    auto f = panel("arts", {r.x, r.y, split - 12, r.height});
    spells(f);
    finish(f);
    stroke(r.x + split, r.y, r.x + split, r.y + r.height, line, 1);
    auto book = panel("psalter", {r.x + split + 16, r.y, r.width - split - 16, r.height});
    auto heading = book.row(65);
    card(heading, night, gold);
    insignia(heading.x + 38, heading.y + 32, 23, "Psalms", gold);
    text("The psalter", heading.x + 80, heading.y + 14, 28, gold, 2);
    if (button({heading.x + heading.width - 235, heading.y + 11, 220, 43}, "+ Add psalm", 4))
        compose(PsalmUse::Design);
    savedWorks(book);
    if (p.designs.psalms.empty())
        paragraph(book, "Add a psalm to compose a new work. Ordinary psalms do not fill class slots.", ink, 18);
    finish(book);
}
void App::savedWorks(Flow& f) {
    auto record = [&](string name, string info, int i, int tab) {
        Flow measure{0, 39, f.w - 305};
        if (tab)
            paragraph(measure, info, ink, 15, true);
        auto row = f.row(max(72.f, measure.y + 4));
        card(row, cream, line);
        string key;
        if (tab == 0) {
            const auto& psalm = p.designs.psalms.at(i);
            key = psalm.signature;
            for (auto& [group, descriptor] : psalm.descriptors)
                key += ":" + group + "=" + descriptor;
        } else if (tab == 1) {
            const auto& obj = p.designs.artifices.at(i);
            key = obj.kind + ":" + obj.psalm.name + ":" + obj.vessel + ":" + obj.power + ":" + obj.control + ":" +
                  to_string(obj.charges) + ":" + to_string(obj.command) + ":" + to_string(obj.powerLimit);
        } else {
            const auto& potion = p.designs.formulas.at(i);
            key = potion.aspect + ":" + potion.delivery + ":" + potion.effect + ":" + potion.result;
        }
        insignia(f.x + 31, row.y + 35, 20, "design:" + key, oxblood);
        text(name, f.x + 69, row.y + 9, 21, oxblood, 2, f.w - ((!tab && c.characterClass == "magus") ? 460 : 305));
        if (tab) {
            Flow lines{f.x + 69, row.y + 39, f.w - 305};
            paragraph(lines, info, ink, 15);
        } else
            text(info, f.x + 69, row.y + 40, 16, ink, 0, f.w - (c.characterClass == "magus" ? 460 : 305));
        if (!tab && c.characterClass == "magus") {
            auto next = p;
            auto& rest = next.designs.nextRest;
            bool prepared = find(rest.begin(), rest.end(), i) != rest.end();
            string reason;
            if (!prepared) {
                Character trial = c;
                for (int j : rest)
                    trial.memorizedPsalms.push_back(next.designs.psalms[j]);
                trial.memorizedPsalms.push_back(next.designs.psalms[i]);
                validateOrdinaryMemorizedPsalms(trial, reason);
            }
            if (button({f.x + f.w - 380, row.y + 15, 150, 40}, prepared ? "Forget" : "+ Memorize", prepared ? 2 : 0,
                       reason.empty() ? "Change your next short rest list" : playerMessage(reason),
                       reason.empty())) {
                if (prepared)
                    erase(rest, i);
                else
                    rest.push_back(i);
                change(next);
                return true;
            }
        }
        if (button({f.x + f.w - 222, row.y + 15, 98, 40}, "Revise", 3)) {
            if (!tab)
                compose(PsalmUse::Design, -1, i);
            else {
                if (tab == 1)
                    relic = p.designs.artifices.at(i);
                else
                    brew = p.designs.formulas.at(i);
                editingDesign = i;
                artsTab = tab;
                scroll["recipe"] = {};
                scroll["quote"] = {};
            }
        }
        if (button({f.x + f.w - 113, row.y + 15, 101, 40}, "Remove")) {
            auto next = p;
            auto remove = [&](auto& v) { v.erase(v.begin() + i); };
            if (!tab) {
                remove(next.designs.psalms);
                erase(next.designs.nextRest, i);
                for (auto& pos : next.designs.nextRest)
                    if (pos > i)
                        --pos;
            } else if (tab == 1)
                remove(next.designs.artifices);
            else
                remove(next.designs.formulas);
            editingDesign = -1;
            change(next);
            return true;
        }
        return false;
    };
    auto book = p.designs;
    if (artsTab == 0) {
        if (c.characterClass == "magus") {
            small(f, "Memorized psalms   /   next short rest   ·   " + countOf(book.nextRest.size(), 5));
            paragraph(
                f,
                "An open Grimoire lets you recite without memorizing. Choose up to five to recall without it after resting. Cantrips use no slots.");
            for (int i : book.nextRest) {
                auto& s = book.psalms.at(i);
                if (record(s.name, to_string(s.uriCost) + " Uri", i, 0))
                    return;
            }
        }
        small(f, c.characterClass == "magus"     ? "Grimoire   /   other psalms"
                 : c.characterClass == "prophet" ? "Prayers   /   1 Favor"
                                                 : "Other psalms");
        for (int i = 0; i < int(book.psalms.size()); ++i) {
            if (find(book.nextRest.begin(), book.nextRest.end(), i) != book.nextRest.end())
                continue;
            auto& s = book.psalms[i];
            if (record(s.name, to_string(s.uriCost) + " Uri", i, 0))
                return;
        }
    } else if (artsTab == 1 && !book.artifices.empty()) {
        small(f, "Saved artifices");
        for (int i = 0; i < int(book.artifices.size()); i++) {
            auto& a = book.artifices[i];
            if (record(pretty(a.kind) + "   ·   " + a.psalm.name, bindingEffects(c, a), i, 1))
                break;
        }
    } else if (artsTab == 2 && !book.formulas.empty()) {
        small(f, "Saved formulas");
        for (int i = 0; i < int(book.formulas.size()); i++) {
            auto& v = book.formulas[i];
            if (record(pretty(v.result) + "   ·   " + pretty(v.delivery),
                       join({v.aspect, v.effect}) + "   ·   " + formulaJson(v)["reagents_ep"].asString() +
                           " EP per dose. " + potionEffects(v),
                       i, 2))
                break;
        }
    }
}
void App::laboratory(R r) {
    bool alchemy = artsTab == 2;
    if (c.characterClass != "magus")
        relic.command = false;
    float w = r.width * .60f;
    stroke(r.x + w + 2, r.y, r.x + w + 2, r.y + r.height, line, 1);
    auto f = panel("recipe", {r.x, r.y, w, r.height});
    int phase = 0;
    auto header = [&](string title) {
        auto row = f.row(32);
        card(row, alchemy ? Color{39, 78, 63, 255} : Color{92, 52, 24, 255}, line);
        emblem(row.x + 21, row.y + 16, 12,
               alchemy ? array{0, 7, 3, 5}.at(phase % 4) : array{4, 5, 6, 0}.at(phase % 4), gold);
        ++phase;
        text(title, row.x + 46, row.y + 5, 19, gold, 2, row.width - 54);
    };
    if (alchemy) {
        auto& data = gameCatalog()["alchemy"];
        int i = 0;
        for (string group : {"aspect", "delivery", "effect"}) {
            string& selected = i == 0 ? brew.aspect : i == 1 ? brew.delivery : brew.effect;
            auto& g = data[group];
            header(to_string(i + 1) + "    " + pretty(group));
            auto keys = g.getMemberNames();
            auto row = f.row(66, 6);
            float step = row.width / keys.size();
            for (auto& key : keys) {
                auto& info = g[key];
                R tile{row.x + step * (&key - keys.data()), row.y, step - 4, 66};
                bool on = key == selected;
                bool allowed = group != "effect" || brew.aspect.empty() ||
                               !formulaOptions({brew.aspect, brew.delivery, key, {}}).empty();
                card(tile, !allowed ? Color{189, 180, 164, 255} : on ? oxblood : hit(tile) ? honey : cream, line);
                center({tile.x, row.y + 5, tile.width, 25}, pretty(key), on ? gold : ink,
                       min(18.f, (tile.width - 15) * 18 / width(pretty(key), 18, 2)), 2);
                center({tile.x, row.y + 32, tile.width, 24},
                       info["ep"].asString() + " EP · " + info["minutes"].asString() + "m", on ? cream : ochre, 14);
                if (action(tile,
                           allowed ? info["rule"].asString()
                                   : "No " + pretty(key) + " outcome for this aspect and delivery.",
                           allowed) &&
                    selected != key) {
                    selected = key;
                    brew.result.clear();
                    if (!brew.aspect.empty() && !brew.effect.empty() && formulaOptions(brew).empty())
                        brew.effect.clear();
                }
            }
            if (!selected.empty())
                paragraph(f, g[selected]["rule"].asString(), ink, 15);
            ++i;
        }
        header("4    Final effect");
        if (brew.aspect.empty() || brew.delivery.empty() || brew.effect.empty())
            paragraph(f, "Choose an aspect, delivery and effect to see compatible outcomes.");
        else {
            auto options = formulaOptions(brew);
            if (options.size() == 1)
                brew.result = options[0];
            int n = 0;
            for (auto& id : options) {
                auto label = pretty(id);
                if (id.starts_with("advantage_"))
                    label = "Advantage: " + pretty(id.substr(10));
                if (id.starts_with("weakness_"))
                    label = "Weakness to " + pretty(id.substr(9));
                if (id.starts_with("immune_"))
                    label = "Immune: " + pretty(id.substr(7));
                float w = f.w / 2;
                if (button({f.x + n % 2 * w, f.y + n / 2 * 40, w - 5, 35}, label, brew.result == id ? 2 : 0,
                           data["outcomes"][id]["description"].asString()))
                    brew.result = id;
                ++n;
            }
            f.y += (n + 1) / 2 * 40;
        }
    } else {
        header("I    Choose the working");
        auto row = f.row(51);
        int i = 0;
        for (string id : {"endless", "perpetual", "construct"}) {
            float cw = f.w / 3;
            if (button({row.x + cw * i++, row.y, cw - 6, 51}, pretty(id), relic.kind == id ? 1 : 0) &&
                relic.kind != id) {
                auto spell = relic.psalm;
                relic = {};
                relic.kind = id;
                relic.psalm = spell;
                if (id == "endless")
                    relic.charges = 1;
            }
        }
        auto pick = [&](string& field, string id, string description) {
            auto row = f.row(54, 5);
            bool on = field == id;
            card(row, on ? oxblood : hit(row) ? honey : cream, line);
            text(pretty(id), row.x + 16, row.y + 4, 18, on ? gold : ink, 2);
            text(description, row.x + 16, row.y + 28, 15, on ? cream : dim, 0, row.width - 32);
            if (action(row, description))
                field = id;
        };
        paragraph(
            f,
            relic.kind == "endless"
                ? "Power an existing enchantment indefinitely. It fails without power and prevents further enchantment."
            : relic.kind == "perpetual"
                ? "Bind a continuous effect to fine housing. Use one Contact, Projectile or Area mechanism with timed effects only."
            : relic.kind == "construct"
                ? "Make a static conjuration or transmutation permanent. Its body must last at least two hours. Extra effects act on that body."
                : "Endless items recharge, perpetual vessels radiate a constant effect, and constructs become permanent objects.",
            ink, 17);
        header("II    Bind a psalm");
        if (button(f.row(43), relic.psalm.aspect.empty() ? "Compose a psalm" : relic.psalm.name, 3,
                   "Open the psalm editor", !relic.kind.empty()))
            compose(PsalmUse::Artifice);
        auto reuse = [&](const PsalmDefinition& spell, string group) {
            bool bound = !spell.targetItem.empty();
            if (button(f.row(33), group + "   ·   " + spell.name, spell.signature == relic.psalm.signature ? 2 : 0,
                       bound                ? "A Soulbound Sword cannot be rebound."
                       : relic.kind.empty() ? "Choose a working first."
                                            : "Copy this psalm into the artifice.",
                       !bound && !relic.kind.empty()))
                relic.psalm = spell;
        };
        for (auto& s : p.designs.psalms)
            reuse(s, "Psalm");
        for (auto& s : p.spells)
            reuse(s, c.characterClass == "scion" ? "Inborn Power" : "Cantrip");
        if (p.bound)
            reuse(*p.bound, "Soulbound Sword");
        for (auto& item : p.gear) {
            for (auto& s : item.writtenPsalms)
                reuse(s, "Scroll");
            for (auto& s : item.enchantments)
                reuse(s, pretty(item.id));
        }
        if (relic.kind == "endless") {
            header("III    Enchanted vessel");
            pick(
                relic.vessel, "small",
                "Small or smaller · up to 2 Uri without delay. At 3 / 4 / 5 Uri, recharge for 1 / 20 / 60 minutes.");
            pick(relic.vessel, "medium",
                 "Medium · up to 4 Uri without delay. At 5 / 6 / 7 Uri, recharge for 1 / 20 / 60 minutes.");
            step(f, "Charges left on the existing enchantment   ·   -1 DC each", relic.charges, 1, 15);
            header("IV    External power");
            pick(relic.power, "ley_line",
                 "Connect to a nearby ley line. The enchantment stops if the connection is lost.");
            pick(relic.power, "intersection",
                 "Work at a ley line intersection for a further -5 DC. Power is still required after crafting.");
            auto supply = f.row(35);
            float half = supply.width / 2;
            if (button({supply.x, supply.y, half - 3, 35}, "Full supply", !relic.powerLimit ? 2 : 0))
                relic.powerLimit = 0;
            if (button({supply.x + half, supply.y, half, 35}, "Limited supply", relic.powerLimit ? 2 : 0) &&
                !relic.powerLimit)
                relic.powerLimit = 1;
            if (relic.powerLimit)
                step(f, "Sustained power   ·   the lower of supply and vessel sets recharge", relic.powerLimit, 1,
                     4, " Uri");
        } else if (relic.kind == "perpetual") {
            header("III    Fine housing");
            paragraph(
                f,
                "At craft time set a single piece of Source worth at least one talent per Uri in the housing. A significantly better substrate or housing grants advantage.",
                ink);
            pick(relic.vessel, "silver", "For psalms up to 2 Uri.");
            pick(relic.vessel, "adamantine", "Jewelled setting for up to 4 Uri.");
            pick(relic.vessel, "cyclops_eye", "Rare housing for greater works. Excess quality grants advantage.");
            if (c.characterClass == "magus" &&
                button(f.row(), relic.command ? "Selah   ·   +3 difficulty" : "Add command word   ·   Magus",
                       relic.command ? 1 : 0, "Anyone may speak Selah to toggle the effect.",
                       c.characterClass == "magus"))
                relic.command = !relic.command;
        } else if (relic.kind == "construct") {
            header("III    Control");
            pick(relic.control, "attunement", "One hour to link minds. Remote control.");
            pick(relic.control, "contact", "Anyone touching the construct may activate it.");
            pick(relic.control, "intruder", "Automatic trigger: hostile creature within 5 ft.");
            pick(relic.control, "sunrise", "Automatic trigger: replay the effect at dawn.");
        }
    }
    savedWorks(f);
    finish(f);
    float x = r.x + w + 15, side = r.width - w - 15;
    auto q = panel("quote", {x, r.y, side, r.height - 57});
    auto top = q.row(94);
    card(top, night, gold);
    insignia(q.x + 52, top.y + 47, 33, alchemy ? "alembic" : "forge", gold);
    text(alchemy ? "The alembic" : "The artificer", q.x + 101, top.y + 17, 26, cream, 2, q.w - 106);
    text(alchemy ? "One dose · base cost" : "Power & materials", q.x + 102, top.y + 55, 16, gold, 1);
    bool valid = false;
    auto stat = [&](string label, string amount) {
        auto row = q.row(34, 6);
        text(label, row.x, row.y + 4, 18, dim);
        text(amount, row.x + row.width - 6, row.y, 21, oxblood, 2, row.width * .63f, 1);
        rule(row.x, row.y + 33, row.width, line);
    };
    auto supplies = [&](const Json::Value& plan) {
        int source = 0, reagents = 0;
        map<string, int> stock;
        bool tools = false, enchanted = false;
        for (auto& item : c.inventory) {
            tools |= item.id == plan["tool"].asString();
            if (item.id == "reagents")
                reagents += item.quantity;
            source += item.sourceTalents;
            stock[item.sourceAspect] += item.sourceTalents;
            if (item.id != "scroll" && item.id != "enchanted_scroll")
                for (auto& e : item.enchantments)
                    enchanted |= e.signature == relic.psalm.signature && e.charges == relic.charges;
        }
        small(q, "In your pack   /   before crafting");
        auto tally = [&](string name, int have, int need) {
            if (need > 0)
                paragraph(q,
                          name + ": " + to_string(have) + " / " + to_string(need) +
                              (have < need ? "    ·    short " + to_string(need - have) : "    ·    ready"),
                          have < need ? red : ink);
        };
        tally(alchemy ? "Alchemist’s tools" : "Artificer’s implements", tools, 1);
        if (alchemy) {
            tally("Reagent EP", reagents, plan["reagents_ep"].asInt());

        } else {
            if (relic.kind == "endless")
                tally("Matching enchantment & charges", enchanted, 1);
            for (auto& aspect : plan["source_by_aspect"].getMemberNames()) {
                int need = plan["source_by_aspect"][aspect].asInt();
                tally(pretty(aspect) + " Source", stock[aspect], need);
                source -= min(stock[aspect], need);
            }
            tally("Additional Source", source, plan["source_extra"].asInt());
        }
    };
    try {
        if (alchemy) {
            auto v = formulaJson(brew);
            stat("Reagents", v["reagents_ep"].asString() + " EP");
            stat("Brewing time",
                 to_string(v["seconds"].asInt() / 60) + (v["seconds"].asInt() % 60 ? "m 30s" : "m"));
            stat("Craft: Alchemy", "DC " + v["dc"].asString());
            paragraph(q, pretty(v["result"].asString()), oxblood, 21);
            paragraph(q, potionEffects(brew), ink);
            supplies(v);
        } else {
            paragraph(
                q,
                "At craft time, supply 3 talents of Source matching each aspect. Perpetual items and constructs also require 1 extra talent per Uri. No Source is reserved now. Artificer’s implements · 2 hours.",
                ink);
            if (!relic.psalm.aspect.empty()) {
                small(q, "Bound effects");
                paragraph(q, bindingEffects(c, relic), ink, 15);
            }
            auto v = artificeJson(c, relic);
            stat("Study check", "DC " + v["dc"].asString() + (v["advantage"].asBool() ? " · advantage" : ""));
            stat("Uri", to_string(relic.psalm.uriCost));
            stat("Total Source",
                 to_string(3 * v["source_by_aspect"].size() + v["source_extra"].asInt()) + " talents");
            if (relic.kind == "endless") {
                stat("Vessel",
                     pretty(relic.vessel) + " · " + to_string(relic.vessel == "small" ? 2 : 4) + " Uri sustained");
                stat("Power", pretty(relic.power) + (relic.powerLimit
                                                         ? " · " + to_string(relic.powerLimit) + " Uri sustained"
                                                         : " · full supply"));
                stat("Study difficulty",
                     "30 - " + to_string(relic.charges) + (relic.power == "intersection" ? " - 5" : ""));
                int seconds = v["cooldown_seconds"].asInt();
                stat("Recharge", seconds ? to_string(seconds / 60) + " min" : "Immediate");
                paragraph(
                    q,
                    "Unlimited uses while powered. A broken connection suspends the effect until restored. No other enchantments or Thaumaturgy can be added.",
                    ink, 15);
            } else if (relic.kind == "perpetual") {
                stat("Housing", pretty(relic.vessel));
                stat("Source substrate", to_string(v["source_extra"].asInt()) + " talents in one piece");
                paragraph(q,
                          v["application"] == "closest_contact"
                              ? "Continuously affects the one creature or object in closest contact."
                          : v["application"] == "continuous_beam"
                              ? "A continuous beam affects the target while aimed at it."
                              : "The field continuously affects eligible targets or the space within its radius.",
                          ink, 15);
                if (relic.command)
                    paragraph(q, "Anyone can speak Selah to suspend or resume the effect (+3 DC).");
            } else {
                stat("Control", pretty(relic.control));
                paragraph(
                    q,
                    "The body and its timed properties persist. Replay, reverse or delay additional actions on the construct itself.",
                    ink, 15);
            }
            if (v.isMember("attunement_limit"))
                stat("Attunement limit", v["attunement_limit"].asString());
            for (auto& a : v["study_by_aspect"].getMemberNames())
                paragraph(q, pretty(a) + "   ·   " + pretty(v["study_by_aspect"][a].asString()) + " study", ink);
            paragraph(q, "Failure: " + pretty(v["failure"].asString()), red);
            supplies(v);
        }
        valid = true;
    } catch (const exception& e) {
        paragraph(q, e.what(), red, 18);
    }
    if (alchemy) {
        small(q, "At craft time");
        paragraph(
            q,
            "Brew 1–5 identical doses in one roll. Multiply reagents by doses, not time. Each talent of Source can replace 1 reagent EP. Rush any step to halve its time at +5 DC per rushed step. Failure consumes time and ingredients.");
    }
    paragraph(q, "Save a plan for use in play. Materials, checks and equipment are not granted at creation.");
    finish(q);
    float y = r.y + r.height - 47;
    if (button({x, y, 86, 42}, "Clear")) {
        if (alchemy)
            brew = {};
        else
            relic = {};
        editingDesign = -1;
    }
    if (button({x + 94, y, side - 99, 42}, editingDesign < 0 ? "Save design" : "Update design", 1, "", valid)) {
        auto next = p;
        auto save = [&](auto& list, auto& value) {
            if (editingDesign >= 0 && editingDesign < int(list.size()))
                list[editingDesign] = value;
            else
                list.push_back(value);
            value = {};
        };
        if (alchemy)
            save(next.designs.formulas, brew);
        else
            save(next.designs.artifices, relic);
        change(next);
        editingDesign = -1;
        flash(alchemy ? "Formula saved below the ingredients." : "Artifice saved below the binding controls.");
        scroll["quote"] = {};
        scroll["arts"] = {};
    }
}
