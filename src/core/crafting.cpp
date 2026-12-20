#include <climits>
#include "thaumaturge/session.hpp"
#include <algorithm>
#include <stdexcept>
namespace thaumaturge {
using namespace std;
using J = Json::Value;
namespace {
void check(bool ok, const string& why) {
    if (!ok)
        throw invalid_argument(why);
}
J checkedSpell(const Character& c, const PsalmDefinition& p) {
    string e;
    if (!validatePsalm(c, p, false, e))
        throw invalid_argument(e);
    check(p.targetItem.empty(), "A bound weapon is not a workshop recipe.");
    return psalmJson(c, p);
}
} // namespace
// Rules pp. 150–152. Use seconds for the half-minute in a rushed draught.
vector<string> formulaOptions(const Formula& f) {
    vector<string> ids;
    auto& data = gameCatalog()["alchemy"];
    for (auto& v : data["aspect"][f.aspect]["results"][f.effect]) {
        const auto& methods = data["outcomes"][v.asString()]["deliveries"];
        if (f.delivery.empty() || any_of(methods.begin(), methods.end(), [&](auto& m) { return m == f.delivery; }))
            ids.push_back(v.asString());
    }
    return ids;
}
J formulaJson(const Formula& f) {
    J out;
    int ep = 0, seconds = 0;
    const auto& catalog = gameCatalog()["alchemy"];
    int i = 0;
    for (auto& key : {f.aspect, f.delivery, f.effect}) {
        string group = array<string, 3>{"aspect", "delivery", "effect"}[i];
        const auto& component = catalog[group][key];
        check(!key.empty() && component.isObject(), "Choose a potion " + group + ".");
        out[group] = key;
        ep += component["ep"].asInt();
        seconds += component["minutes"].asInt() * 60;
        ++i;
    }
    auto results = formulaOptions(f);
    check(find(results.begin(), results.end(), f.result) != results.end(),
          "Choose a final effect compatible with this aspect and delivery.");
    out["result"] = f.result;
    out["application"] = catalog["delivery"][f.delivery]["rule"];
    out["tool"] = "alchemists_tools";
    auto& use = out["use"];
    if (f.delivery == "draught") {
        use["onset_seconds"] = 600;
        use["until"] = "short_rest_or_day_end";
        use["reapply_seconds"] = 5;
        use["overlap_poison_minor_fatigue"] = 3;
        use["overlap_resistant_minor_fatigue"] = 1;
    } else if (f.delivery == "inhalant") {
        use["direct_seconds"] = 60;
        use["cloud_seconds"] = 60;
        use["cloud_diameter_ft"] = 45;
        use["linger_seconds"] = 10;
        use["overlap"] = "distracted_until_all_expire";
    } else if (f.delivery == "oil") {
        use["max_object_size"] = "medium";
        use["radius_ft"] = 3;
        use["seconds"] = 3600;
        use["overlap"] = "cancel_both";
        use["ends_if_consumed"] = true;
    } else {
        use["trigger"] = "throw_or_crush";
        use["seconds"] = 10;
    }
    out["seconds"] = seconds;
    out["reagents_ep"] = ep;
    out["check"] = "craft.alchemy";
    out["dc"] = 15;
    out["checks"] = 1;
    out["failure"] = "lose_materials_and_time";
    if (f.effect == "damage") {
        out["endurance_dc"] = "craft_roll_total";
        // Fixed game cadence for the otherwise discretionary repeat interval.
        out["repeat_seconds"] = f.delivery == "draught" ? 600 : f.delivery == "oil" ? 60 : 10;
        out["repeat_only_after_seconds"] = 10;
    }
    return out;
}
// Craft-time inputs never become part of the recipe.
J brewQuote(const Formula& f, const BrewOrder& order) {
    auto out = formulaJson(f);
    check(order.batch >= 1 && order.batch <= 5, "A batch contains one to five identical potions.");
    int ep = out["reagents_ep"].asInt() * order.batch;
    check(order.substitute >= 0 && order.substitute <= ep, "Each talent replaces one reagent EP.");
    out["batch"] = order.batch;
    out["reagents_ep"] = ep - order.substitute;
    out["source_talents"] = order.substitute;
    int i = 0;
    for (string group : {"aspect", "delivery", "effect"}) {
        bool rushed = order.rush[i++];
        out["rush"].append(rushed);
        if (rushed) {
            out["dc"] = out["dc"].asInt() + 5;
            out["seconds"] = out["seconds"].asInt() -
                             30 * gameCatalog()["alchemy"][group][out[group].asString()]["minutes"].asInt();
        }
    }
    return out;
}
// Partial drafts may still add a body and extend its duration.
string artificePsalmRestriction(const string& kind, const J& p, bool partial) {
    if (kind == "endless" && p["uri_cost"].asInt() > 7)
        return "Even a medium vessel supports at most 7 Uri.";
    if (kind == "perpetual") {
        auto& stages = p["mechanisms"];
        if (stages.size() != 1 || stages[0]["id"] == "sigil" || stages[0]["id"] == "rune")
            return "Use only one Contact, Projectile or Area.";
        for (auto& e : p["effects"])
            if (e["minutes"].asInt() <= 0)
                return "Perpetual effects must have a listed duration.";
    }
    if (kind == "construct") {
        bool body = false;
        for (auto& e : p["effects"]) {
            auto k = e["kind"].asString();
            if ((k == "conjuration_illusion" && !e["illusion"].asBool() && e["size"] != "area") ||
                (k == "transmutation" && e["operation"] != "reverse_transmutation")) {
                if (body)
                    return "A stable construct needs a single body.";
                if (!partial && !e["permanent"].asBool() && e["minutes"].asInt() < 120)
                    return "The body must endure at least two hours. Increase duration.";
                body = true;
            } else if (!(k == "evocation" || k == "displacement" || e["target"] == "object" || k == "blessing" ||
                         k == "cloak"))
                return "Additional effects must act on the construct itself.";
        }
        if (!partial && !body)
            return "Use a physical conjuration or object transmutation.";
    }
    return {};
}
// Artificing produces a construction plan. No free starting equipment or assumed die rolls.
J artificeJson(const Character& c, const Artifice& a) {
    J out;
    check(a.kind == "endless" || a.kind == "perpetual" || a.kind == "construct", "Select an artifice path.");
    check(!a.psalm.aspect.empty(), "Compose the psalm to bind.");
    auto p = checkedSpell(c, a.psalm);
    auto restriction = artificePsalmRestriction(a.kind, p);
    check(restriction.empty(), restriction);
    int cost = a.psalm.uriCost;
    check(cost <= INT_MAX - 200, "Artifice cost exceeds the supported range.");
    out["kind"] = a.kind;
    out["psalm"] = p;
    out["tool"] = "artificers_implements";
    out["minutes"] = 120;
    for (auto& aspect : p["aspects"])
        out["source_by_aspect"][aspect.asString()] = 3;
    out["check"] = "thaumetic_study";
    for (auto& aspect : p["aspects"]) {
        auto id = aspect.asString();
        bool invoked = find(a.psalm.invocationAspects.begin(), a.psalm.invocationAspects.end(), id) !=
                       a.psalm.invocationAspects.end();
        out["study_by_aspect"][id] = invoked ? "invocation" : schoolOf(id);
    }
    out["source_extra"] = 0;
    if (a.kind == "endless") {
        check(a.vessel == "small" || a.vessel == "medium", "Choose an enchanted vessel.");
        check(a.power == "ley_line" || a.power == "intersection", "Select a power connection.");
        // These charges belong to an already enchanted item, not to a new
        // enchantment cast by the artificer. The original enchanter may differ.
        check(a.charges >= 1 && a.charges <= 15, "Choose the existing enchantment's charge count (1–15).");
        check(a.control.empty() && !a.command, "Endless items cannot use construct controls.");
        int vesselLimit = a.vessel == "small" ? 2 : 4;
        check(a.powerLimit >= 0 && a.powerLimit <= 4, "Invalid ley line capacity.");
        int sustainable = a.powerLimit ? min(vesselLimit, a.powerLimit) : vesselLimit;
        int excess = cost - sustainable;
        check(cost - vesselLimit <= 3,
              "The vessel cannot sustain this psalm. Choose a larger vessel or reduce Uri.");
        check(excess <= 3, "The power connection is too weak. Raise its supply or reduce Uri.");
        if (a.powerLimit)
            out["power_limit_uri"] = a.powerLimit;
        out["requires"] = "matching_enchanted_item";
        out["vessel"] = a.vessel;
        out["power"] = a.power;
        out["charges"] = a.charges;
        out["dc"] = 30 - a.charges - (a.power == "intersection" ? 5 : 0);
        out["cooldown_seconds"] = array<int, 4>{0, 60, 1200, 3600}[max(0, excess)];
        out["failure"] = "destroy_item_and_source";
        out["exclusive"] = true;
        out["on_power_loss"] = "suspend_until_reconnected";
    } else {
        check(a.power.empty() && !a.charges && !a.powerLimit,
              "Only endless enchantments use a power line and charges.");
        out["source_extra"] = cost;
        if (a.kind == "perpetual") {
            check(a.control.empty() &&
                      (a.vessel == "silver" || a.vessel == "adamantine" || a.vessel == "cyclops_eye"),
                  "Choose a fine housing.");
            int tier = cost <= 2 ? 0 : cost <= 4 ? 1 : 2;
            int quality = a.vessel == "silver" ? 0 : a.vessel == "adamantine" ? 1 : 2;
            check(quality >= tier, "Improve the housing for this Uri cost.");
            check(!a.command || c.characterClass == "magus", "Only a Magus may add a command word.");
            out["vessel"] = a.vessel;
            out["advantage"] = quality > tier;
            out["command"] = a.command;
            if (a.command)
                out["toggle_word"] = "selah";
            out["dc"] = 12 + cost + (a.command ? 3 : 0);
            out["failure"] = "vessel_explosion";
            out["application"] = array<string, 3>{"closest_contact", "continuous_beam",
                                                  "continuous_area"}[a.psalm.mechanisms[0].index()];
        } else {
            check(a.vessel.empty() && !a.command, "A construct is its own vessel.");
            check(a.control == "attunement" || a.control == "contact" || a.control == "intruder" ||
                      a.control == "sunrise",
                  "Choose construct control.");
            out["control"] = a.control;
            out["permanent"] = true;
            out["replay_target"] = "construct";
            out["reverse_or_delay"] = true;
            out["enchantment_uses_same_control"] = true;
            out["dc"] = 10 + cost;
            out["failure"] = "lose_materials";
            if (a.control == "attunement") {
                out["attune_minutes"] = 60;
                out["attunement_limit"] = 1 + max(0, c.attributes[2] - 5) / 2;
            }
            if (a.control == "intruder")
                out["condition"] = "hostile_enters_5_ft";
            if (a.control == "sunrise")
                out["condition"] = "at_dawn";
        }
    }
    return out;
}
J designJson(const Character& c) {
    J j(Json::objectValue);
    for (auto& f : c.designs.formulas)
        j["alchemy"].append(formulaJson(f));
    for (auto& a : c.designs.artifices)
        j["artifices"].append(artificeJson(c, a));
    for (auto& p : c.designs.psalms)
        j["psalms"].append(checkedSpell(c, p));
    if (!c.designs.nextRest.empty()) {
        check(c.characterClass == "magus", "Only a Magus prepares a Grimoire list.");
        Character trial = c;
        trial.memorizedPsalms.clear();
        for (int index : c.designs.nextRest) {
            check(index >= 0 && index < int(c.designs.psalms.size()), "Missing Grimoire psalm.");
            trial.memorizedPsalms.push_back(c.designs.psalms[index]);
            j["memorize_after_rest"].append(index);
        }
        string error;
        if (!validateOrdinaryMemorizedPsalms(trial, error))
            throw invalid_argument(error);
    }
    return j;
}
Designs readDesigns(const Character& c, const J& j) {
    Designs book;
    for (auto& i : j["memorize_after_rest"])
        book.nextRest.push_back(i.asInt());
    for (auto& p : j["psalms"])
        book.psalms.push_back(readPsalm(c, p));
    for (auto& f : j["alchemy"]) {
        Formula v{f["aspect"].asString(), f["delivery"].asString(), f["effect"].asString(), f["result"].asString()};
        book.formulas.push_back(v);
    }
    for (auto& a : j["artifices"])
        book.artifices.push_back({a["kind"].asString(), a["vessel"].asString(), a["power"].asString(),
                                  a["control"].asString(), a["charges"].asInt(), a["command"].asBool(),
                                  readPsalm(c, a["psalm"]), a.get("power_limit_uri", 0).asInt()});
    return book;
}
} // namespace thaumaturge
