#include "thaumaturge/creation.hpp"
#include <algorithm>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>

namespace thaumaturge {
namespace {
using J = Json::Value;
using Strings = std::vector<std::string>;
const Strings kinds = {"damage",  "cure",         "blessing",   "curse", "cloak",     "conjuration_illusion",
                       "control", "displacement", "divination", "drain", "evocation", "projection",
                       "summon",  "transmutation"};
const Strings mechanisms = {"contact", "projectile", "area_of_effect", "rune", "sigil"};
const Strings triggers = {"touch", "approach", "break_seal"};
const Strings modes = {"single", "series"};
const Strings sizes = {"miniscule", "tiny", "small", "medium", "large", "huge", "colossal"};
template <class T> bool has(const T& range, const std::string& id) {
    return std::find(range.begin(), range.end(), id) != range.end();
}
int index(const Strings& ids, const std::string& id) {
    auto i = std::find(ids.begin(), ids.end(), id);
    if (i == ids.end())
        throw std::invalid_argument("Unknown option: " + id);
    return int(i - ids.begin());
}
void require(bool ok, const std::string& message) {
    if (!ok)
        throw std::invalid_argument(message);
}
void bounded(int n) {
    require(n >= 0 && n <= 10000, "Component increments must be between 0 and 10000.");
}
const J& variants() {
    return gameCatalog()["variants"];
}
bool uses(const PsalmDefinition& p, const std::string& id) {
    return std::any_of(p.mechanisms.begin(), p.mechanisms.end(),
                       [&](auto& m) { return mechanisms.at(m.index()) == id; });
}
bool compatible(const Character& c, const PsalmDefinition& p, const J& v, bool cantrip) {
    if (cantrip && v["kind"] == "summon")
        return false;
    if (v.isMember("requires") && !uses(p, v["requires"].asString()))
        return false;
    if (v["kind"] == "control" && v["size"] == "colossal" && c.race != "pale_elf" && c.race != "high_elf")
        return false;
    if (!p.targetItem.empty() && v["kind"] != "blessing" && v["item"] != p.targetItem)
        return false;
    for (auto& a : v["aspects"])
        if (a == "*" || a == p.aspect || has(p.additionalAspects, a.asString()))
            return true;
    return false;
}
template <size_t I = 0> PsalmEffect buildEffect(size_t kind, const std::string& id) {
    if constexpr (I < std::variant_size_v<PsalmEffect>) {
        if (kind == I) {
            std::variant_alternative_t<I, PsalmEffect> e{};
            e.variant = id;
            return e;
        }
        return buildEffect<I + 1>(kind, id);
    } else
        throw std::invalid_argument("Unknown effect kind");
}
} // namespace
const Json::Value& gameCatalog() {
    static const J data = [] {
        raceDefinitions(); // lock the configured data directory before reading any dependent file
        classDetails();
        languageDefinitions();
        potionDefinitions();
        invocationRules();
        thaumaturgyMechanisms();
        sourceDefinitions();
        std::ifstream input(ruleDataDirectory() + "/game.json");
        J d;
        Json::CharReaderBuilder reader;
        reader["rejectDupKeys"] = true;
        reader["failIfExtra"] = true;
        std::string errors;
        if (!input || !Json::parseFromStream(reader, input, &d, &errors))
            throw std::invalid_argument("Invalid game catalog: " + errors);
        for (auto& group : d["presets"].getMemberNames()) {
            if (group == "identity" || group == "soulbound")
                continue;
            for (auto& v : d["presets"][group])
                require(!v["trigger"].asString().empty() && !v["action"].asString().empty(),
                        "Missing trigger or action for " + group);
        }
        for (auto group : {"form", "appearance", "motion", "sound"})
            require(d["descriptors"].isMember(group), "Missing descriptor group");
        for (auto& t : traitDefinitions())
            require(!t.requiresVariant || d["presets"].isMember(t.id), "Missing trait variants: " + t.id);
        std::set<std::string> habitats;
        auto description = [&](const std::string& key) {
            require(d["guide"][key].isString() && !d["guide"][key].asString().empty(),
                    "Missing class guide: " + key);
        };
        for (auto& job : classDetails()) {
            description(job.coreAbility);
            for (auto& name : job.startingAbilities)
                description(name);
            for (auto& [tenet, abilities] : job.tierOneAbilities) {
                description(tenet);
                for (auto& name : abilities)
                    description(name);
                for (auto& tier : job.progression.at(tenet))
                    for (auto& name : tier)
                        description(name);
            }
        }
        for (const auto& skill : skillDefinitions()) {
            require(!d["skill_descriptions"][skill.id].asString().empty(), "Missing skill guide: " + skill.id);
            std::set<std::string> actions;
            for (const auto& purpose : d["presets"]["specialized"])
                if (purpose["skill"] == skill.id)
                    actions.insert(purpose["action"].asString());
            require(actions.contains("advantage") && actions.contains("cancel_disadvantage"),
                    "Missing Atlantean functions for " + skill.id);
        }
        const auto& alchemy = d["alchemy"];
        for (auto group : {"aspect", "delivery", "effect"}) {
            require(alchemy[group].isObject() && !alchemy[group].empty(), "Missing alchemy components");
            for (auto& item : alchemy[group])
                require(item["ep"].asInt() > 0 && item["minutes"].asInt() > 0 && !item["rule"].asString().empty(),
                        "Incomplete alchemy component");
        }
        for (auto& aspect : alchemy["aspect"])
            for (auto& effect : alchemy["effect"].getMemberNames()) {
                const auto& results = aspect["results"][effect];
                require(results.isArray(), "Missing alchemy outcome: " + effect);
                std::set<std::string> unique;
                for (const auto& id : results) {
                    require(id.isString() && !id.asString().empty() && unique.insert(id.asString()).second,
                            "Invalid alchemy outcome");
                    const auto& outcome = alchemy["outcomes"][id.asString()];
                    require(!outcome["description"].asString().empty() && outcome["deliveries"].isArray() &&
                                !outcome["deliveries"].empty(),
                            "Incomplete alchemy result");
                    for (auto& method : outcome["deliveries"])
                        require(alchemy["delivery"].isMember(method.asString()), "Unknown potion delivery");
                }
            }
        int guardians = 0;

        for (auto& race : raceDefinitions())
            index(sizes, d["sizes"][race.id].asString());
        for (auto group : {"identity", "specialized", "commandments", "soulbound", "ally", "insane", "missing_limb",
                           "nemesis", "obsessed", "phobia", "quirk", "vow"})
            require(d["presets"][group].isObject() && !d["presets"][group].empty(),
                    "Missing preset group: " + std::string(group));
        for (auto& id : d["presets"]["commandments"].getMemberNames()) {
            const auto& command = d["presets"]["commandments"][id];
            require(!d["commandment_descriptions"][id].asString().empty() &&
                        !command["trigger"].asString().empty() && command["action"] == "gain_one_favor",
                    "Invalid commandment: " + id);
        }
        for (auto& id : d["presets"]["soulbound"].getMemberNames())
            require(std::any_of(equipmentDefinitions().begin(), equipmentDefinitions().end(),
                                [&](auto& e) { return e.id == id && e.category == "weapon"; }),
                    "Invalid soulbound weapon " + id);
        for (auto& group : d["descriptors"]) {
            std::set<std::string> unique;
            require(group.isArray() && !group.empty(), "Empty descriptor group");
            for (auto& s : group)
                require(s.isString() && !s.asString().empty() && unique.insert(s.asString()).second,
                        "Invalid descriptor");
        }
        for (auto& profile : d["profiles"]) {
            index(sizes, profile["size"].asString());
            index({"beast", "cohort", "summon", "mount", "guardian"}, profile["kind"].asString());
            if (profile["kind"] == "beast") {
                require(profile["habitats"].isArray() && !profile["habitats"].empty(),
                        "Missing companion habitats");
                for (auto& h : profile["habitats"])
                    habitats.insert(h.asString());
            }
            if (profile["kind"] == "guardian") {
                ++guardians;
                for (auto& other : d["profiles"]) {
                    if (other["kind"] != "guardian" || other["range_ft"].asInt() <= profile["range_ft"].asInt())
                        continue;
                    for (int i : {3, 5})
                        require(profile["attributes"][i].asInt() >= other["attributes"][i].asInt(),
                                "Guardian speed/strength must decrease over range");
                }
            }
            require(profile["power"].isInt() && profile["power"].asInt() > 0 && profile["attributes"].size() == 6 &&
                        profile["quantity"].asInt() > 0 && !profile["ability"].asString().empty(),
                    "Invalid companion profile");
            for (auto& a : profile["attributes"])
                require(a.isInt() && a.asInt() > 0 && a.asInt() <= 15, "Invalid creature attribute");
            if (profile["kind"] == "guardian")
                require(profile["range_ft"].asInt() > 0 && profile["target"].isString() &&
                            profile["resolution"].isString(),
                        "Incomplete guardian");
            if (profile["kind"] == "mount")
                require(profile["price"].asInt() > 0 && profile["capacity_ep"].asInt() > 0,
                        "Invalid mount price or capacity");
        }
        require(guardians >= 2, "Missing guardian choices");
        require(habitats == std::set<std::string>{"forest", "jungle", "desert", "grasslands", "marine", "coastal",
                                                  "arctic", "tundra", "swamp", "marsh", "mountains", "caves"},
                "Invalid beast habitat coverage");
        std::set<std::string> seen;
        for (auto& id : d["variants"].getMemberNames()) {
            const auto& v = d["variants"][id];
            auto k = v["kind"].asString();
            index(kinds, k);
            seen.insert(k);
            require(v["aspects"].isArray() && !v["aspects"].empty(), "Missing aspect list");
            for (auto& a : v["aspects"])
                require(a == "*" || has(thaumaturgyAspects(), a.asString()), "Invalid aspect in " + id);
            if (v.isMember("requires"))
                index(mechanisms, v["requires"].asString());
            if (v.isMember("size") && v["size"] != "area")
                index(sizes, v["size"].asString());
            if (k == "summon")
                require(d["profiles"].isMember(id) && d["profiles"][id]["kind"] == "summon",
                        "Missing summon target");
            if (k == "control" || k == "cloak" || k == "conjuration_illusion" || k == "transmutation")
                require(v["size"].isString(), "Missing size in " + id);
            if (v["size"] == "area")
                require(v["requires"] == "area_of_effect", "Invalid area variant");
            if (v.isMember("item"))
                require(d["presets"]["soulbound"].isMember(v["item"].asString()), "Invalid conjuration target");
            if (k == "blessing" || k == "curse")
                require(v["modifier"].isInt() && v["attribute"].isString(), "Missing attribute modifier");
            if (k == "control")
                index({"object", "living", "spirit"}, v["target"].asString());
            if (k == "conjuration_illusion")
                require(v["illusion"].isBool() && v["template"].isString(), "Missing conjuration template");
            if (k == "damage")
                require(v["damage_type"].isString() && v["roll"] == "will", "Missing damage parameters");
            if (k == "transmutation")
                require(v["material"].isString() && v["operation"].isString(), "Missing transformation");
        }
        require(seen.size() == thaumaturgyEffects().size(), "Missing spell variants");
        return d;
    }();
    return data;
}
Strings presetOptions(const std::string& group) {
    return gameCatalog()["presets"][group].getMemberNames();
}
Strings companionOptions(const std::string& source, const std::string& habitat) {
    Strings ids;
    auto& profiles = gameCatalog()["profiles"];
    for (auto& id : profiles.getMemberNames()) {
        auto& profile = profiles[id];
        auto& kind = profile["kind"];
        if ((source == "orc_guardian_spirit" && kind == "guardian") ||
            (source == "sarophu_cordyceps" && kind == "cohort") || (source == "mount" && kind == "mount") ||
            (kind == "beast" && (source == "wood_elf_animal_bond" ||
                                 (source == "ranger_wildling" && has(profile["habitats"], habitat)))))
            ids.push_back(id);
    }
    return ids;
}
CompanionSelection makeCompanion(const std::string& id, const std::string& source, const std::string& name,
                                 const std::string& biome, const std::string& habitat) {
    require(has(companionOptions(source, habitat), id), "Incompatible companion profile");
    return {id, name, source, biome, gameCatalog()["profiles"][id]["quantity"].asInt(), id, habitat};
}
std::string casterSize(const Character& c) {
    return gameCatalog()["sizes"][c.race].asString();
}
Strings effectOptions(const Character& c, const PsalmDefinition& p, bool cantrip) {
    Strings ids;
    for (auto& id : variants().getMemberNames())
        if (compatible(c, p, variants()[id], cantrip))
            ids.push_back(id);
    return ids;
}
std::map<std::string, int> availableEffectCosts(const Character& c, const PsalmDefinition& p, bool cantrip,
                                                int ceiling, std::optional<Carrier> target) {
    std::map<std::string, int> costs;
    auto trial = p;
    std::string error;
    for (const auto& id : effectOptions(c, p, cantrip)) {
        if (p.mechanisms.empty())
            continue;
        const auto& v = variants()[id];
        for (auto& stage : p.mechanisms) {
            if (target && stage.index() != size_t(*target))
                continue;
            if (v.isMember("requires") && v["requires"] != mechanisms.at(stage.index()))
                continue;
            trial.effects.push_back(makeEffect(id, Carrier(stage.index())));
            if (finalizePsalm(c, trial, cantrip, error) && trial.uriCost <= ceiling)
                costs[id] = trial.uriCost;
            trial.effects.pop_back();
            if (costs.contains(id))
                break;
        }
    }
    return costs;
}
Strings availableDeliveries(const Character& c, const PsalmDefinition& p, const std::string& id, bool cantrip,
                            int replacing) {
    Strings result;
    auto trial = p;
    if (replacing < 0)
        trial.effects.push_back(makeEffect(id));
    auto& effect = replacing < 0 ? trial.effects.back() : trial.effects.at(replacing);
    std::string error;
    for (auto& m : p.mechanisms) {
        bindEffect(effect, Carrier(m.index()));
        if (finalizePsalm(c, trial, cantrip, error))
            result.push_back(mechanisms.at(m.index()));
    }
    return result;
}
std::optional<Carrier> carrierOf(const PsalmEffect& e) {
    return std::visit([](auto& v) { return v.carrier; }, e);
}
void bindEffect(PsalmEffect& e, Carrier carrier) {
    std::visit([&](auto& v) { v.carrier = carrier; }, e);
}
PsalmEffect makeEffect(const std::string& id, std::optional<Carrier> carrier) {
    auto e = buildEffect(index(kinds, variants()[id]["kind"].asString()), id);
    if (carrier)
        bindEffect(e, *carrier);
    return e;
}
namespace {
int priceEffect(const Character& c, const PsalmDefinition& p, const PsalmEffect& effect, J& row, bool cantrip) {
    auto id = std::visit([](auto& e) { return e.variant; }, effect);
    const J& v = variants()[id];
    auto k = kinds.at(effect.index());
    require(v["kind"] == k && compatible(c, p, v, cantrip), "Incompatible effect: " + id);
    row = v;
    row["id"] = id;
    int n = std::visit(
        [](auto& e) {
            if constexpr (requires { e.increments; })
                return e.increments;
            else
                return 0;
        },
        effect);
    bounded(n);
    row["increments"] = n;
    auto size = v["size"].asString();
    const bool area = size == "area";
    if (k == "damage" || k == "cure") {
        row["instances"] = 1 + n;
        return (k == "damage" ? 1 : 4) + 2 * n;
    }
    if (k == "blessing" || k == "curse") {
        row["minutes"] = (k == "curse" ? 5 : 60) * (1 + n);
        return (k == "curse" ? 2 : 3) + n;
    }
    if (k == "cloak") {
        row["minutes"] = 30 * (1 + n);
        return (area ? 2 : size == "small" ? 1 : size == "medium" ? 3 : 4) + n;
    }
    if (k == "conjuration_illusion") {
        row["minutes"] = 60 * (1 + n);
        if (area)
            return 2 + n;
        int rank = index(sizes, size);
        return n + (v["illusion"].asBool() ? (rank <= 4 ? 1 : 3) : (rank < 3 ? 1 : rank <= 4 ? 3 : 4));
    }
    if (k == "control") {
        bool object = v["target"] == "object";
        row["minutes"] = object ? 60 : 10;
        return object                    ? (index(sizes, size) < index(sizes, casterSize(c)) ? 1 : 3)
               : v["target"] == "spirit" ? 2
                                         : 4;
    }
    if (k == "displacement") {
        if (id == "blink") {
            require(n == 0, "Blink inherits Sigil range");
            return 3;
        }
        row["range_ft"] = 15 * (1 + n);
        row["maximum_size"] = sizes.at(std::min(6, index(sizes, casterSize(c)) + 1));
        return 2 + n;
    }
    if (k == "divination") {
        auto& d = std::get<Divination>(effect);
        for (int x : {d.pastHours, d.futureHalfHours, d.miles, d.areaIncrements})
            bounded(x);
        row["past"] = d.pastHours;
        row["future"] = d.futureHalfHours;
        row["distance"] = d.miles;
        row["duration"] = d.areaIncrements;
        if (id == "detect_living") {
            require(!(d.pastHours || d.futureHalfHours || d.miles), "Area divination only supports duration");
            row["minutes"] = 10 * (1 + d.areaIncrements);
            return d.areaIncrements;
        }
        require(!d.areaIncrements, "Normal divination does not support duration");
        row["past_hours"] = 3 + d.pastHours;
        row["future_minutes"] = 30 * (1 + d.futureHalfHours);
        row["range_miles"] = 1 + d.miles;
        return 1 + d.pastHours + d.futureHalfHours + d.miles;
    }
    if (k == "drain")
        return 3;
    if (k == "evocation") {
        row["actions"] = 1 + n;
        return 3 + n;
    }
    if (k == "projection")
        return 1;
    if (k == "summon") {
        row["target_requirement"] = "located_or_bonded";
        row["check"] = "opposed_will";
        row["controlled"] = false;
        row["duration"] = "until_entity_departs";
        row["entity"] = gameCatalog()["profiles"][id];
        int highest = 0;
        for (auto& a : row["entity"]["attributes"])
            highest = std::max(highest, a.asInt());
        return summonUriCostForTargetHighestAttribute(highest);
    }
    if (v["permanent"].asBool())
        require(!n, "Permanent changes have no duration");
    else
        row["minutes"] = 30 * (1 + n);
    return (size == "large" || size == "huge" ? 4 : 2) + n;
}
std::string titleCase(std::string text) {
    bool capital = true;
    for (char& ch : text) {
        if (ch == '_')
            ch = ' ';
        if (capital && ch >= 'a' && ch <= 'z')
            ch -= 32;
        capital = ch == ' ';
    }
    return text;
}
// Describe the first effect in release order, not the order in which the player edited it.
std::string psalmTitle(const PsalmDefinition& p, const J& spell) {
    const J* first = &spell["effects"][0];
    for (auto& row : spell["effects"])
        if (row["stage"].asInt() < (*first)["stage"].asInt())
            first = &row;
    auto id = (*first)["id"].asString();
    auto method = (*first)["delivery"].asString();
    static const std::map<std::string, std::string> subjects{{"heat", "Flame"},
                                                             {"cold", "Frost"},
                                                             {"electric", "Lightning"},
                                                             {"blunt", "Force"},
                                                             {"metaphysical", "Spirit"},
                                                             {"poison", "Venom"},
                                                             {"heal_wound", "Healing"},
                                                             {"restore_fatigue", "Renewal"},
                                                             {"burning_field", "Burning Ground"},
                                                             {"lift_curse", "Release"}};
    auto subject = subjects.contains(id) ? subjects.at(id) : titleCase(id);
    // Size is part of the variant ID, but belongs before the object in a title.
    auto size = (*first).get("size", "").asString();
    if (!size.empty() && id.ends_with("_" + size)) {
        auto base = id.substr(0, id.size() - size.size() - 1);
        if (base == "conjure_wall")
            base = "wall";
        else if (base == "illusion_decoy")
            base = "illusory_double";
        else if (base == "mend_armor")
            base = "armor_mending";
        else if (base == "move_object")
            base = "telekinesis";
        else if (base == "possess_living")
            base = "possession";
        else if (base == "bind_spirit")
            base = "spirit_binding";
        else if (base == "reverse_flesh_change")
            base = "restoration";
        if (size == "miniscule")
            size = "minuscule";
        if (size == "area")
            size = "encircling";
        subject = titleCase(size + " " + base);
    }
    std::string title;
    if ((*first)["kind"] == "summon")
        title = "Summon " + subject;
    else if (method == "rune" || method == "sigil")
        title = titleCase(method) + " of " + subject;
    else if (subjects.contains(id) && id != "burning_field")
        title = (method == "contact" ? "Touch of " : method == "projectile" ? "Bolt of " : "Circle of ") + subject;
    else
        title = subject;
    if (p.descriptors.contains("appearance"))
        title = titleCase(p.descriptors.at("appearance")) + " " + title;
    else if (p.descriptors.contains("motion"))
        title = titleCase(p.descriptors.at("motion")) + " " + title;
    if (!p.targetItem.empty())
        title += " of the " + titleCase(p.targetItem);
    return title;
}
J compile(const Character& c, const PsalmDefinition& p, bool cantrip) {
    J out;
    require(!cantrip || p.targetItem.empty(), "An item psalm is not a cantrip");
    require(!casterSize(c).empty() && !p.effects.empty() && !p.mechanisms.empty(),
            "Select an aspect, effect and mechanism");
    std::set<std::string> aspects, invoked;
    auto add = [&](const std::string& a) {
        require(has(thaumaturgyAspects(), a) && aspects.insert(a).second, "Invalid or duplicate aspect");
        out["aspects"].append(a);
    };
    add(p.aspect);
    for (auto& a : p.additionalAspects)
        add(a);
    for (auto& a : p.invocationAspects) {
        require(aspects.contains(a) && invoked.insert(a).second, "Invalid Invocation");
        out["invocation"].append(a);
    }
    require(p.targetItem.empty() ||
                (c.characterClass == "scion" && gameCatalog()["presets"]["soulbound"].isMember(p.targetItem) &&
                 p.effects.size() == 1),
            "Invalid soulbound target");
    out["target_item"] = p.targetItem;
    out["caster_size"] = casterSize(c);
    out["delivery"] = modes.at(static_cast<size_t>(p.delivery));
    require((p.delivery == Delivery::Single) == (p.mechanisms.size() == 1),
            "Select a combination for multiple mechanisms");
    int lowest = std::numeric_limits<int>::max();
    long long cost = p.additionalAspects.size();
    out["aspect_uri"] = int(cost);
    out["invocation_talents"] = int(invoked.size());
    std::string label, summary;
    std::set<std::string> used;
    for (auto& m : p.mechanisms) {
        J row;
        auto id = mechanisms.at(m.index());
        row["id"] = id;
        require(used.insert(id).second, "Duplicate mechanism");
        auto& list = thaumaturgyMechanisms();
        auto it = std::find_if(list.begin(), list.end(), [&](auto& x) { return x.id == id; });
        require(it != list.end(), "Missing mechanism");
        int price = it->baseUriCost;
        if (std::holds_alternative<Contact>(m))
            row["hit_skill"] = "fighting";
        if (std::holds_alternative<Sigil>(m)) {
            row["target"] = "surface_in_line_of_sight";
            row["visible_before_activation"] = true;
            row["delay_rounds"] =
                std::any_of(
                    p.effects.begin(), p.effects.end(),
                    [](const auto& e) { return std::visit([](const auto& v) { return v.variant == "blink"; }, e); })
                    ? 0
                    : 1;
            row["immediate_activation_talents"] = row["delay_rounds"];
        }
        if (auto q = std::get_if<Projectile>(&m)) {
            row["hit_skill"] = "aim";
            bounded(q->extraRange);
            row["increments"] = q->extraRange;
            row["precision"] = q->precision;
            row["range_ft"] = 40 * (1 + q->extraRange);
            price += q->extraRange + q->precision;
        }
        if (auto q = std::get_if<Area>(&m)) {
            row["hit_attribute"] = "speed";
            row["shared_damage_roll"] = true;
            row["connected_area"] = true;
            bounded(q->extraRadius);
            row["increments"] = q->extraRadius;
            row["radius_ft"] = 15 * (1 + q->extraRadius);
            price += q->extraRadius;
        }
        if (auto q = std::get_if<Rune>(&m)) {
            row["consumed_on_trigger"] = true;
            row["target"] = "inscribed_surface";
            row["trigger"] = triggers.at(static_cast<size_t>(q->trigger));
            if (q->trigger == Trigger::Approach)
                row["trigger_radius_ft"] = 5;
        }
        row["uri"] = price;
        cost += price;
        lowest = std::min(lowest, price);
        row["optional_uri"] = price - it->baseUriCost;
        out["mechanisms"].append(row);
        label += " " + id;
        if (row.isMember("range_ft"))
            label += " " + row["range_ft"].asString() + "ft";
        if (row.isMember("radius_ft"))
            label += " " + row["radius_ft"].asString() + "ft";
        if (row.isMember("trigger"))
            label += " " + row["trigger"].asString();
        if (row["precision"].asBool())
            label += " precise";
    }
    std::set<std::string> singletons;
    std::map<std::string, int> sequence;
    // Keep the authored array editable, but sign only the actual order of execution.
    std::vector<std::string> summaries(p.mechanisms.size());
    for (auto& e : p.effects) {
        J row;
        int price = priceEffect(c, p, e, row, cantrip);
        auto binding = carrierOf(e);
        require(binding || p.mechanisms.size() == 1, "Assign every effect to a delivery stage.");
        auto carrier = binding ? size_t(*binding) : p.mechanisms.front().index();
        auto at =
            std::find_if(p.mechanisms.begin(), p.mechanisms.end(), [&](auto& m) { return m.index() == carrier; });
        require(at != p.mechanisms.end(), "Effect is bound to a missing delivery.");
        auto method = mechanisms.at(carrier);
        require(!row.isMember("requires") || row["requires"] == method,
                "This effect requires " + row.get("requires", "").asString() + ".");
        row["delivery"] = method;
        int stage = int(at - p.mechanisms.begin());
        row["stage"] = stage + 1;
        row["sequence"] = ++sequence[method];
        cost += price;
        auto k = row["kind"].asString();
        if (k == "blessing" || k == "curse" || k == "damage" || k == "cure")
            require(singletons.insert(method + ":" + k).second,
                    "Use instance increments instead of repeating " + k);
        row["uri"] = price;
        row["optional_steps"] = k == "divination" ? row["past"].asInt() + row["future"].asInt() +
                                                        row["distance"].asInt() + row["duration"].asInt()
                                                  : row["increments"].asInt();
        row["uri_per_step"] = (k == "damage" || k == "cure") ? 2 : 1;
        out["effects"].append(row);
        auto& stageText = summaries[stage];
        if (!stageText.empty())
            stageText += " then ";
        stageText += row["id"].asString();
        if (p.mechanisms.size() > 1)
            stageText += " via " + method;
        if (row["increments"].asInt())
            stageText += " +" + row["increments"].asString();
        if (k == "divination")
            for (auto key : {"past", "future", "distance", "duration"})
                if (row[key].asInt())
                    stageText += " " + std::string(key) + "+" + row[key].asString();
    }
    for (auto& part : summaries)
        if (!part.empty()) {
            if (!summary.empty())
                summary += " then ";
            summary += part;
        }
    require(cost <= std::numeric_limits<int>::max(), "Uri cost overflow");
    std::string name;
    for (auto& [group, id] : p.descriptors) {
        require(has(gameCatalog()["descriptors"][group], id), "Unknown descriptor: " + id);
        out["descriptors"][group] = id;
        name += id + " ";
    }
    auto prefix = name.size();
    name += p.aspect;
    for (auto& a : p.additionalAspects)
        name += " + " + a;
    if (p.delivery != Delivery::Single)
        label += " " + out["delivery"].asString();
    for (auto& a : p.invocationAspects)
        label += " invoke " + a;
    out["signature"] =
        name.substr(prefix) + " " + summary + label + (p.targetItem.empty() ? "" : " for " + p.targetItem);
    out["effect"] = summary;
    out["uri_cost"] = int(cost);
    if (!p.customName.empty()) {
        require(p.customName.find_first_not_of(' ') != std::string::npos &&
                    std::none_of(p.customName.begin(), p.customName.end(),
                                 [](unsigned char ch) { return ch < 32 || ch == 127; }),
                "Use a single line of visible text for the psalm name.");
        out["custom_name"] = p.customName;
        out["name"] = p.customName;
    } else {
        // Preserve exact, previously generated schema-54 titles on reimport.
        auto oldTitle =
            titleCase(name + " " + summary + label + (p.targetItem.empty() ? "" : " for " + p.targetItem));
        out["name"] = p.name == oldTitle ? oldTitle : psalmTitle(p, out);
    }

    int discount = p.mechanisms.size() > 1 && selectedClassAbilityPoints(c, "Multiphasic Casting") ? lowest : 0;
    out["multiphasic_discount"] = discount;
    out["after_multiphasic"] = int(cost) - discount;
    if (c.characterClass == "scion") {
        out["extension_units"] = std::max(0, (int(cost) - discount - 1) / 3);
    }
    out["effect_order"] = "stage_then_sequence";
    out["linked_duration"] = "longest";
    return out;
}
} // namespace
PsalmPayment psalmPayment(const Character& c, const PsalmDefinition& p, int available) {
    require(available >= 0, "Negative Source budget");
    auto quote = compile(c, p, false);
    PsalmPayment result;
    result.baseUri = quote["uri_cost"].asInt();
    result.uriAfterReductions = quote["after_multiphasic"].asInt();
    result.invocationTalents = quote["invocation_talents"].asInt();
    // Do not waive the final mechanism or apply Multiphasic Casting twice.
    std::map<int, int, std::greater<int>> savings;
    auto& delivery = quote["mechanisms"];
    int cheapest = 0;
    for (int i = 1; i < int(delivery.size()); ++i)
        if (delivery[i]["uri"].asInt() < delivery[cheapest]["uri"].asInt())
            cheapest = i;
    bool freeMechanism = delivery.size() > 1 && selectedClassAbilityPoints(c, "Multiphasic Casting");
    int retained = -1;
    for (int i = 0; i < int(delivery.size()); ++i) {
        if (freeMechanism && i == cheapest)
            continue;
        if (retained < 0 || delivery[i]["uri"].asInt() < delivery[retained]["uri"].asInt())
            retained = i;
    }
    for (int i = 0; i < int(delivery.size()); ++i) {
        if (freeMechanism && i == cheapest)
            continue;
        if (i == retained)
            savings[1] += delivery[i]["optional_uri"].asInt();
        else
            ++savings[delivery[i]["uri"].asInt()];
    }
    savings[1] += quote["aspect_uri"].asInt();
    std::set<std::string> seen;
    for (auto& row : quote["effects"]) {
        if (!seen.insert(row["kind"].asString()).second)
            ++savings[row["uri"].asInt()];
        else
            savings[row["uri_per_step"].asInt()] += row["optional_steps"].asInt();
    }
    for (auto& [value, count] : savings) {
        if (value <= 0)
            continue;
        int spend = std::min(available, count);
        result.uriAfterReductions -= value * spend;
        result.optionalTalents += spend;
        available -= spend;
    }
    if (c.characterClass == "scion")
        result.scionExtensionUnits = std::max(0, (result.uriAfterReductions - 1) / 3);
    return result;
}

bool finalizePsalm(const Character& c, PsalmDefinition& p, bool cantrip, std::string& error) {
    error.clear();
    try {
        auto j = compile(c, p, cantrip);
        p.uriCost = j["uri_cost"].asInt();
        p.signature = j["signature"].asString();
        p.name = j["name"].asString();
        p.effect = j["effect"].asString();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}
bool validatePsalm(const Character& c, const PsalmDefinition& p, bool cantrip, std::string& error) {
    auto copy = p;
    if (!finalizePsalm(c, copy, cantrip, error))
        return false;
    if (copy.uriCost != p.uriCost || copy.signature != p.signature || copy.name != p.name ||
        copy.effect != p.effect) {
        error = "Psalm does not match its components";
        return false;
    }
    return true;
}
J psalmJson(const Character& c, const PsalmDefinition& p) {
    return compile(c, p, false);
}
PsalmDefinition readPsalm(const Character& c, const J& j) {
    PsalmDefinition p;
    p.customName = j.get("custom_name", "").asString();
    p.name = j["name"].asString();
    for (auto& a : j["aspects"])
        if (p.aspect.empty())
            p.aspect = a.asString();
        else
            p.additionalAspects.push_back(a.asString());
    for (auto& a : j["invocation"])
        p.invocationAspects.push_back(a.asString());
    p.delivery = Delivery(index(modes, j["delivery"].asString()));
    p.targetItem = j["target_item"].asString();
    for (auto& g : j["descriptors"].getMemberNames())
        p.descriptors[g] = j["descriptors"][g].asString();
    for (auto& row : j["mechanisms"]) {
        switch (index(mechanisms, row["id"].asString())) {
        case 0:
            p.mechanisms.emplace_back(Contact{});
            break;
        case 1:
            p.mechanisms.emplace_back(Projectile{row["increments"].asInt(), row["precision"].asBool()});
            break;
        case 2:
            p.mechanisms.emplace_back(Area{row["increments"].asInt()});
            break;
        case 3:
            p.mechanisms.emplace_back(Rune{Trigger(index(triggers, row["trigger"].asString()))});
            break;
        case 4:
            p.mechanisms.emplace_back(Sigil{});
            break;
        }
    }
    for (auto& row : j["effects"]) {
        auto e = makeEffect(row["id"].asString(), Carrier(index(mechanisms, row["delivery"].asString())));
        std::visit(
            [&](auto& x) {
                if constexpr (requires { x.increments; })
                    x.increments = row["increments"].asInt();
            },
            e);
        if (auto d = std::get_if<Divination>(&e)) {
            d->pastHours = row["past"].asInt();
            d->futureHalfHours = row["future"].asInt();
            d->miles = row["distance"].asInt();
            d->areaIncrements = row["duration"].asInt();
        }
        p.effects.push_back(e);
    }
    auto result = compile(c, p, false);
    require(result == j, "Saved psalm differs from calculated components");
    p.uriCost = j["uri_cost"].asInt();
    p.signature = j["signature"].asString();
    p.name = j["name"].asString();
    p.effect = j["effect"].asString();
    return p;
}
} // namespace thaumaturge
