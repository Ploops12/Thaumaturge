#include "thaumaturge/session.hpp"
#include <algorithm>
#include <stdexcept>

namespace thaumaturge {
using namespace std;
namespace {
template <class T> bool has(const T& v, const string& s) {
    return find(v.begin(), v.end(), s) != v.end();
}
template <class T> const auto& lookup(const T& v, const string& id) {
    auto it = find_if(v.begin(), v.end(), [&](auto& x) { return x.id == id; });
    if (it == v.end())
        throw invalid_argument("Unknown choice: " + id);
    return *it;
}
string keyOf(const Skill& s) {
    return s.id + (s.specialization.empty() ? "" : "." + s.specialization);
}
Skill& ensure(Character& c, const string& key) {
    for (auto& s : c.skills)
        if (keyOf(s) == key)
            return s;
    auto dot = key.find('.');
    auto base = key.substr(0, dot);
    auto& d = lookup(skillDefinitions(), base);
    return c.skills.emplace_back(Skill{d.id, d.attribute, 0, 0, dot == string::npos ? "" : key.substr(dot + 1)});
}
const Options attrs = {"focus", "endurance", "intelligence", "speed", "will", "strength"};
} // namespace
const Options& skillKeys() {
    static const Options ids = [] {
        Options keys;
        for (auto& s : skillDefinitions()) {
            if (!s.specializationRequired)
                keys.push_back(s.id);
            for (auto& spec : s.specializations)
                keys.push_back(s.id + "." + spec);
        }
        return keys;
    }();
    return ids;
}
string schoolOf(const string& aspect) {
    for (auto& school : thaumaturgySchools())
        if (has(school.aspects, aspect))
            return school.id;
    return {};
}
const EquipmentDefinition& equipmentById(const string& id) {
    return lookup(equipmentDefinitions(), id);
}
void applyRacialBonus(Character& c, const string& id, int points) {
    ensure(c, id).bonus += points;
}
void learnNomadLanguage(Character& c, const string& name) {
    const auto& r = lookup(raceDefinitions(), c.race);
    for (auto& x : languageDefinitions())
        if (x.name == name) {
            (x.speakable && (r.speakableLanguages.empty() || has(r.speakableLanguages, name))
                 ? c.languages
                 : c.understoodLanguages)
                .push_back(name);
            c.classLanguages.push_back(name);
            return;
        }
    throw invalid_argument("Unknown language: " + name);
}
int minimumPsalmSkill(const Character& c, const string& primary, const Options& additional,
                      const Options& invocation) {
    auto aspects = additional;
    aspects.push_back(primary);
    int minimum = INT_MAX;
    for (auto& a : aspects) {
        auto school = has(invocation, a) ? "invocation" : schoolOf(a);
        auto it = find_if(c.skills.begin(), c.skills.end(),
                          [&](auto& x) { return x.id == "thaumetic_study" && x.specialization == school; });
        if (it == c.skills.end())
            return 0;
        minimum = min(minimum, totalSkillValue(c, *it));
    }
    return minimum;
}
int rankCap(const Character& c, const SkillDefinition& d) {
    return has(lookup(raceDefinitions(), c.race).uncappedSkills, d.id) ? 22 : c.attributes[int(d.attribute)];
}
bool CreationBuild::ready() const {
    return none_of(issues.begin(), issues.end(), [](auto& i) { return !i.warning; });
}
Section CreationBuild::frontier() const {
    auto last = Section::Review;
    for (auto& i : issues)
        if (!i.warning)
            last = min(last, i.section);
    return last;
}
CreationSession::CreationSession() : current(evaluate(plan)) {}
void CreationSession::commit(CreationPlan next) {
    auto build = evaluate(next);
    if (past.size() >= 100)
        past.erase(past.begin());
    past.push_back(move(plan));
    future.clear();
    plan = move(next);
    current = move(build);
}
void CreationSession::undo() {
    if (past.empty())
        return;
    future.push_back(move(plan));
    plan = move(past.back());
    past.pop_back();
    current = evaluate(plan);
}
void CreationSession::redo() {
    if (future.empty())
        return;
    past.push_back(move(plan));
    plan = move(future.back());
    future.pop_back();
    current = evaluate(plan);
}
EquipmentPreview inspectEquipment(const Character& c) {
    EquipmentPreview e;
    e.load = calculateExactEncumbranceSubunits(c);
    e.limit = carryLimit(c);
    for (auto& x : c.inventory) {
        if (x.storage == "person" && usesPocketCapacity(equipmentById(x.id)))
            e.pockets += itemSubunits(x) * x.quantity;
        e.contents[x.storage] += itemSubunits(x) * x.quantity;
        e.slots[x.storage] += x.quantity;
    }
    validateEquipmentStorage(c, e.storageError);
    return e;
}

// Rebuild all grants and derived totals from intent, never by undoing bonuses in place.
CreationBuild evaluate(CreationPlan& p) {
    using enum Section;
    CreationBuild b;
    if (none_of(raceDefinitions().begin(), raceDefinitions().end(), [&](auto& r) { return r.id == p.race; })) {
        p.race.clear();
        p.profession.clear();
        p.identity.clear();
        p.picks.clear();
        p.spells.clear();
        p.bound.reset();
        b.issues.push_back({Race, "Choose a race to begin."});
        return b;
    }
    const auto& r = lookup(raceDefinitions(), p.race);
    if (!p.profession.empty() && !isClassAllowed(p.race, p.profession))
        p.profession.clear();
    const ClassDefinition empty{};
    const auto& cls = p.profession.empty() ? empty : lookup(classDetails(), p.profession);
    const auto genders = genderOptions(p.race);
    if (genders.size() == 1)
        p.identity = genders.front();
    else if (!has(genders, p.identity))
        p.identity.clear();
    auto& c = b.hero;
    c = createCharacter(p.name, p.race, p.profession);
    c.sexGenderContext = p.identity;
    if (p.profession != "magus")
        p.designs.nextRest.clear();

    string error;
    auto issue = [&](Section where, string reason, bool warning = false) {
        if (!reason.empty())
            b.issues.push_back({where, reason, warning});
    };
    auto pick = [&](Section section, string key, string label, Options options) {
        auto& val = p.picks[key];
        if (!has(options, val)) {
            val.clear();
            issue(section, "Choose " + label + ".");
        }
        b.choices.push_back({section, key, label, move(options)});
        return val;
    };
    auto chooseMany = [&](Section s, string key, string label, Options options, int count) {
        Options selected;
        for (int i = 0; i < count; i++) {
            auto v = pick(s, key + to_string(i), label + " " + to_string(i + 1), options);
            if (!v.empty())
                selected.push_back(v);
            erase(options, v);
        }
        return selected;
    };
    if (p.name.find_first_not_of(" \n\r\t") == string::npos)
        issue(Review, "Enter a character name.");
    if (p.identity.empty())
        issue(Race, "Choose a gender.");
    if (p.profession.empty())
        issue(Class, "Choose a class.");
    int balance = 0, removed = 0;
    for (int n : p.adjustments) {
        balance += n;
        removed += max(0, -n);
    }
    if (balance || removed > 2)
        issue(Attributes, "Redistribute the remaining attribute points.");
    for (int i = 0; i < 6; i++)
        c.attributes[i] += p.adjustments[i];
    auto companion = [&](Section where, string source, string key, string label, string name, string habitat = "") {
        auto id = pick(where, source, label, companionOptions(source, habitat));
        if (id.empty())
            return;
        if (name.find_first_not_of(" \t") == string::npos &&
            (source == "wood_elf_animal_bond" || source == "ranger_wildling"))
            issue(where, "Name your companion.");
        if (source == "orc_guardian_spirit")
            name = id;
        if (!key.empty())
            c.racialChoices[key] = id;
        c.companions.push_back(makeCompanion(id, source, name, habitat.empty() ? "" : c.wildernessBiome, habitat));
    };
    if (r.id == "orc")
        companion(Race, "orc_guardian_spirit", "guardian_spirit", "Guardian spirit", "");
    if (r.id == "wood_elf")
        companion(Race, "wood_elf_animal_bond", "animal_bond_species", "Animal bond", p.petName);
    if (r.id == "sarophu")
        companion(Race, "sarophu_cordyceps", "cordyceps_entourage", "Cordyceps", "");
    if (r.id == "drakari")
        c.racialChoices["heartfire_aspect"] = pick(Race, "heart", "Inherited element", heartfireAspects());
    c.designs = p.designs;
    const auto& schools = lookup(skillDefinitions(), "thaumetic_study").specializations;
    for (auto& x : r.bonuses) {
        if (x.skill == "choose") {
            auto v = pick(Race, "racial_skill", "Specialized skill", skillKeys());
            c.racialChoices["specialized_skill_bonus"] = v;
            if (r.id == "atlantean")
                c.racialChoices["specialized_function"] = pick(Race, "specialized", "Built for", purposeOptions(v));
            if (!v.empty())
                applyRacialBonus(c, v, x.points);
        } else if (x.specialization == "choose") {
            auto v = pick(Race, "racial_study", "Study bonus", schools);
            c.racialChoices["thaumetic_study_bonus_school"] = v;
            if (!v.empty())
                applyRacialBonus(c, x.skill + "." + v, x.points);
        }
    }
    auto grant = [&](const string& key, const string& value) {
        if (!value.empty() && !applyClassCreationChoice(c, key, value, error))
            issue(Class, error);
    };
    auto job = cls.id;
    if (job == "magus")
        grant("prodigy_specialization", pick(Class, "prodigy", "Prodigy (+3)", schools));
    if (job == "scion")
        c.thaumaturgyAspect = pick(Class, "scion", "Inborn power", thaumaturgyAspects());
    if (job == "ranger") {
        c.wildernessBiome = pick(Class, "biome", "Wildling biome",
                                 {"forest & jungle", "desert & grasslands", "marine & coastal", "arctic & tundra",
                                  "swamp & marsh", "mountains & caves"});
        auto pos = c.wildernessBiome.find(" & ");
        auto habitat = c.wildernessBiome.empty()
                           ? string{}
                           : pick(Class, "habitat", "Beast habitat",
                                  {c.wildernessBiome.substr(0, pos), c.wildernessBiome.substr(pos + 3)});
        if (!habitat.empty())
            companion(Class, "ranger_wildling", "", "Wildling beast", p.beastName, habitat);
        c.favoritePrey =
            pick(Class, "prey", "Favorite prey", lookup(skillDefinitions(), "creature_study").specializations);
    }
    if (job == "prophet")
        c.commandments = chooseMany(Class, "command", "Commandment", presetOptions("commandments"), p.commandments);
    if (job == "nomad")
        for (auto& v : chooseMany(Class, "varied", "Varied experience (+2)", skillKeys(), 3))
            grant("varied_experience", v);
    if (job == "berserker")
        for (auto& v : chooseMany(Class, "berserk", "Empowered attribute", attrs, 2))
            grant("berserk_attributes", v);
    if (!job.empty())
        c.tenets = chooseMany(Class, "tenet", "Tenet", cls.tenets, 3);
    Options powers;
    for (auto& tenet : c.tenets)
        for (auto& a : cls.tierOneAbilities.at(tenet))
            powers.push_back(a);
    string ability = job.empty() ? string{} : pick(Class, "power", "Tier I ability", powers);
    for (auto& tenet : c.tenets)
        if (has(cls.tierOneAbilities.at(tenet), ability)) {
            if (!applyTierOneAbilitySelection(c, ability, tenet, 1, error))
                issue(Class, error);
            break;
        }
    if (ability == "Whirlwind Howl")
        grant("whirlwind_howl_aspect", pick(Class, "howl", "Whirlwind Howl", thaumaturgyAspects()));
    if (ability == "Cultural Immersion") {
        Options languages;
        for (auto& x : languageDefinitions())
            if (x.speakable && (r.speakableLanguages.empty() || has(r.speakableLanguages, x.name)))
                languages.push_back(x.name);
        grant("cultural_immersion_language", pick(Class, "immersion", "Rough speech", languages));
    }
    c.traits = p.traits;
    for (auto& t : c.traits) {
        if (t.id == "literate")
            c.literate = true;
        if (t.id == "illiterate")
            c.literate = false;
        if (t.id == "noble")
            c.resources += 500;
    }
    if (!validateTraits(c, error))
        issue(Skills, error);
    map<string, string> selected;
    for (auto& group : r.languageChoices) {
        Options options = group.options;
        for (auto& dep : r.languageChoiceDependencies)
            if (dep.dependentChoice == group.label) {
                if (selected[dep.prerequisiteChoice].empty()) {
                    options.clear();
                    continue;
                }
                const auto& allowed = dep.allowedOptionsByPrerequisite.at(selected.at(dep.prerequisiteChoice));
                erase_if(options, [&](auto& v) { return !has(allowed, v); });
            }
        for (int i = 0; i < group.count; i++) {
            erase_if(options, [&](auto& v) { return has(c.languages, v); });
            auto v = pick(Race, "lang:" + group.label + to_string(i),
                          group.label + (group.count > 1 ? " " + to_string(i + 1) : ""), options);
            selected[group.label] = v;
            if (!v.empty())
                c.languages.push_back(v);
        }
    }
    if (ability == "Linguist") {
        Options options = linguistLanguageOptions();
        erase_if(options, [&](auto& v) { return has(c.languages, v) || has(c.understoodLanguages, v); });
        for (auto& v : chooseMany(Class, "linguist", "Linguist", options, 3))
            grant("linguist_languages", v);
    }
    if (job == "nomad") {
        Options options;
        for (auto& x : languageDefinitions())
            if (!has(c.languages, x.name) && !has(c.understoodLanguages, x.name))
                options.push_back(x.name);
        auto name = pick(Class, "nomad", "Well-traveled", options);
        if (!name.empty())
            learnNomadLanguage(c, name);
    }
    erase_if(p.picks, [&](auto& kv) {
        return none_of(b.choices.begin(), b.choices.end(), [&](auto& x) { return x.key == kv.first; });
    });
    b.spellCount = job == "magus"   ? 3
                   : job == "scion" ? 5 + (ability == "Expanded Mind")
                                    : (ability == "Nature Bond" || ability == "Searing Anger");
    if (ability != "Soulbound Sword" || (p.bound && p.bound->aspect != c.thaumaturgyAspect))
        p.bound.reset();
    if (int(p.spells.size()) > b.spellCount)
        p.spells.resize(b.spellCount);
    if (job == "scion")
        erase_if(p.spells, [&](auto& s) { return s.aspect != c.thaumaturgyAspect; });
    if (job == "scion")
        c.memorizedPsalms = p.spells;
    if (job == "magus")
        c.cantrips = p.spells;
    if (ability == "Nature Bond")
        c.rangerCantrips = p.spells;
    if (ability == "Searing Anger")
        c.berserkCantrips = p.spells;
    if (ability == "Soulbound Sword")
        c.soulboundSwordPsalm = p.bound;
    if (int(p.spells.size()) != b.spellCount)
        issue(Psalms, "Select " + to_string(b.spellCount) + " class psalms.");
    if (ability == "Soulbound Sword" && !p.bound)
        issue(Psalms, "Compose your Soulbound Sword psalm.");
    for (auto& d : skillDefinitions())
        if (!d.specializationRequired)
            ensure(c, d.id);
    for (auto& [key, n] : p.ranks)
        if (n > 0)
            ensure(c, key).ranks = n;
    for (auto& [school, n] : requiredCantripRanks(c))
        if (n > 0) {
            auto& sk = ensure(c, "thaumetic_study." + school);
            sk.ranks = max(sk.ranks, n);
        }
    for (auto& sk : c.skills)
        b.spent += sk.ranks;
    if (!validateSkillAllocation(c, b.spent, error))
        issue(b.spent < 22 ? Psalms : Skills,
              b.spent < 22 ? "Return to Traits & Skills to finish allocating 22 ranks." : error);
    if (!validateAnimalCompanionControl(c, error))
        issue(Class, error, true);
    if (b.frontier() > Skills && !validateRaceCreation(c, error))
        issue(Class, error);
    if (b.frontier() > Psalms && !validateClassProgression(c, error))
        issue(b.spellCount ? Psalms : Class, error);
    for (auto x : p.gear) {
        for (auto& enchant : x.enchantments)
            enchant.creatorWill = c.attributes[4];
        c.resources -= x.quantity * x.resourcesEach;
        c.inventory.push_back(move(x));
    }
    if (!has(companionOptions("mount"), p.mount))
        p.mount.clear();
    if (any_of(p.gear.begin(), p.gear.end(), [](auto& x) { return x.storage == "saddle_bags"; })) {
        if (p.mount.empty())
            issue(Equipment, "Choose a mount for your saddle bags.");
        else
            c.mount = MountSelection{p.mountName, p.mount};
        c.resources -= gameCatalog()["profiles"][p.mount]["price"].asInt();
    } else if (none_of(p.gear.begin(), p.gear.end(), [](auto& x) { return x.id == "saddle_bags"; }))
        p.mount.clear();
    for (auto& [currency, n] : p.coins)
        if (n > 0 && !exchangeResourcesForCurrency(c, currency, n * 4, error))
            issue(Equipment, error);
    b.equipment = inspectEquipment(c);
    c.totalEncumbrance = int((b.equipment.load + EncumbranceSubunitsPerEp - 1) / EncumbranceSubunitsPerEp);
    if (!validateEquipmentAllocation(c, error))
        issue(Equipment, error);
    if (b.equipment.overloaded())
        issue(Equipment, "Overloaded: disadvantage on physical skills.", true);
    try {
        designJson(c);
    } catch (const std::exception& ex) {
        issue(Psalms, ex.what());
    }
    if (b.ready() && !validateCharacterCreation(c, b.spent, error))
        issue(Review, error);
    return b;
}
void distributeRanks(CreationPlan& p) {
    auto b = evaluate(p);
    if (p.race.empty())
        return;
    auto& c = b.hero;
    Options priority = {"thaumetic_study.elemental",
                        "thaumetic_study.nature",
                        "fighting",
                        "perception",
                        "animal_handling",
                        "acrobatics",
                        "healing",
                        "aim",
                        "survival"};
    for (auto& d : skillDefinitions())
        if (!d.specializationRequired)
            priority.push_back(d.id);
    for (auto& id : priority) {
        if (b.spent >= 22)
            break;
        auto& s = ensure(c, id);
        int add = min(22 - b.spent, rankCap(c, lookup(skillDefinitions(), s.id)) - s.ranks);
        if (add > 0) {
            s.ranks += add;
            p.ranks[id] = s.ranks;
            b.spent += add;
        }
    }
}
void autoPack(CreationPlan& p) {
    // Keep manually assigned items where they are. Try special-purpose storage first.
    Options containers;
    for (auto& x : p.gear)
        if (equipmentById(x.id).category == "container" &&
            (x.id != "saddle_bags" ||
             any_of(p.gear.begin(), p.gear.end(), [](auto& i) { return i.storage == "saddle_bags"; })))
            containers.push_back(x.id);
    stable_sort(containers.begin(), containers.end(), [](auto& a, auto& b) {
        return equipmentById(a).allowedContents.size() > equipmentById(b).allowedContents.size();
    });
    for (auto& x : p.gear) {
        const auto& d = equipmentById(x.id);
        if (x.storage != "person" || d.category == "container" || x.wornQuantity || d.category == "weapon" ||
            d.category == "armor")
            continue;
        for (auto& id : containers) {
            x.storage = id;
            auto b = evaluate(p);
            auto& why = b.equipment.storageError;
            if (why.empty() || why.starts_with("Loose pocket")) {
                const auto& bag = equipmentById(id);
                int count = 0;
                for (auto& y : p.gear)
                    if (y.id == id)
                        count += y.quantity;
                if ((!bag.containerCapacityEp ||
                     b.equipment.contents[id] <= bag.containerCapacityEp * count * EncumbranceSubunitsPerEp) &&
                    (!bag.containerSlots || b.equipment.slots[id] <= bag.containerSlots * count))
                    break;
            }
            x.storage = "person";
        }
    }
}
PsalmPreview previewPsalm(const CreationPlan& plan, const CreationBuild& b, const PsalmDraft& d,
                          CreationPlan* result) {
    PsalmPreview v;
    auto& p = v.spell;
    p = d.spell;
    auto& err = v.error;
    auto& c = b.hero;
    if (d.use == PsalmUse::Enchant || d.use == PsalmUse::BuyScroll) {
        err = "Enchantments are available only during play.";
        return v;
    }
    bool cls = d.use == PsalmUse::Class || d.use == PsalmUse::Bound;
    v.cantrip = cls && c.characterClass != "scion";
    if (v.cantrip)
        v.ceiling = c.characterClass == "berserker" ? 4 : cantripStudyCeiling(c, p);
    if (!cls && d.use != PsalmUse::Practice && d.use != PsalmUse::Written && d.use != PsalmUse::Design &&
        d.use != PsalmUse::Artifice)
        v.ceiling = c.attributes[2];
    if (p.aspect.empty())
        err = "Choose a primary aspect.";
    else if (d.use == PsalmUse::Bound && p.targetItem.empty())
        err = "Choose a weapon to bind.";
    else if (p.mechanisms.empty())
        err = "Choose a delivery mechanism.";
    else if (p.mechanisms.size() > 1 && p.delivery == Delivery::Single)
        err = "Multiple deliveries must run in series.";
    else if (p.effects.empty())
        err = "Choose an effect.";
    if (!err.empty())
        return v;
    if ((d.use == PsalmUse::Enchant || d.use == PsalmUse::Written) &&
        (d.item < 0 || d.item >= int(plan.gear.size()))) {
        err = "Select an inventory item.";
        return v;
    }
    if (d.index >= 0 && d.use != PsalmUse::Design && d.use != PsalmUse::Artifice) {
        int count = d.use == PsalmUse::Class     ? int(plan.spells.size())
                    : d.use == PsalmUse::Written ? int(plan.gear[d.item].writtenPsalms.size())
                    : d.use == PsalmUse::Enchant ? int(plan.gear[d.item].enchantments.size())
                                                 : 0;
        if (d.index >= count) {
            err = "This psalm is no longer present.";
            return v;
        }
    }
    if (d.use == PsalmUse::Enchant && plan.gear.at(d.item).id != "scroll" &&
        plan.gear.at(d.item).id != "enchanted_scroll")
        v.ceiling = min(v.ceiling, minimumPsalmSkill(c, p.aspect, p.additionalAspects, p.invocationAspects));
    if (!finalizePsalm(c, p, v.cantrip, err))
        return v;
    v.breakdown = psalmJson(c, p);
    if (d.use == PsalmUse::Practice || d.use == PsalmUse::Artifice)
        return v;
    if (d.use == PsalmUse::Design) {
        if (result) {
            *result = plan;
            auto& list = result->designs.psalms;
            if (d.index < 0)
                list.push_back(p);
            else
                list.at(d.index) = p;
        }
        return v;
    }
    if (p.uriCost > v.ceiling) {
        err = v.ceiling < 1 ? "Increase the relevant study skill or choose a different aspect."
                            : "Above the " + to_string(v.ceiling) + " Uri limit.";
        return v;
    }
    CreationPlan next = plan;
    if (cls) {
        Options aspects = p.additionalAspects;
        aspects.push_back(p.aspect);
        for (auto& a : aspects) {
            if (c.characterClass == "ranger" && schoolOf(a) != "nature") {
                err = "Nature Bond requires Nature aspects.";
                return v;
            }
            if (c.characterClass != "berserker" && !canMemorizePsalmInSchool(c, schoolOf(a))) {
                err = "Select Literate to memorize this psalm.";
                return v;
            }
        }
        if (c.characterClass == "scion" &&
            (p.aspect != c.thaumaturgyAspect || aspects.size() != 1 || !p.invocationAspects.empty())) {
            err = "Use only the Inborn Power aspect.";
            return v;
        }
        if (c.characterClass == "berserker" && !p.invocationAspects.empty()) {
            err = "Searing Anger cannot use Invocation.";
            return v;
        }
        if (d.use == PsalmUse::Bound) {
            Character trial = c;
            trial.soulboundSwordPsalm.reset();
            if (!applySoulboundSwordPsalm(trial, p, p.targetItem, err))
                return v;
            next.bound = p;
        } else {
            if (!p.targetItem.empty() || (next.bound && next.bound->signature == p.signature)) {
                err = "Choose a distinct class psalm.";
                return v;
            }
            if (d.index >= 0)
                next.spells.erase(next.spells.begin() + d.index);
            if (int(next.spells.size()) >= b.spellCount) {
                err = "No free class slots.";
                return v;
            }
            if (any_of(next.spells.begin(), next.spells.end(),
                       [&](auto& x) { return x.signature == p.signature; })) {
                err = "Already known. Change a mechanical component.";
                return v;
            }
            next.spells.insert(d.index < 0 ? next.spells.end() : next.spells.begin() + d.index, p);
        }
    } else {
        Character trial = c;
        int item = d.item;
        if (d.use == PsalmUse::BuyScroll) {
            if (!purchaseStartingEquipment(trial, "enchanted_scroll", 1, "standard", err))
                return v;
            item = int(next.gear.size());
            next.gear.push_back(trial.inventory.back());
        }
        auto& x = next.gear.at(item);
        if (d.use == PsalmUse::Written) {
            if (d.index >= 0)
                x.writtenPsalms.erase(x.writtenPsalms.begin() + d.index);
            if (!applyStartingScrollPsalm(c, x, p, err))
                return v;
        } else {
            if (d.index >= 0) {
                auto refund = x.enchantments.at(d.index).purchaseCost;
                trial.resources += refund;
                x.resourcesEach -= refund;
                x.enchantments.erase(x.enchantments.begin() + d.index);
            }
            ItemEnchantment e;
            static_cast<PsalmDefinition&>(e) = p;
            e.charges = d.charges;
            e.school = schoolOf(p.aspect);
            if (!applyStartingEnchantment(trial, x, e, err))
                return v;
        }
    }
    if (result)
        *result = move(next);
    return v;
}
void suggestPsalms(CreationPlan& p) {
    auto b = evaluate(p);
    auto& c = b.hero;
    PsalmDraft d;
    auto& s = d.spell;
    s.mechanisms = {Contact{}};
    s.aspect = c.characterClass == "scion" ? c.thaumaturgyAspect : c.characterClass == "ranger" ? "life" : "fire";
    if (c.characterClass == "magus") {
        auto study = p.picks.at("prodigy");
        if (study.empty())
            return;
        if (study == "invocation")
            s.invocationAspects = {s.aspect};
        else
            s.aspect = lookup(thaumaturgySchools(), study).aspects.front();
        if (!c.literate && canMemorizePsalmInSchool(c, "nature")) {
            s.aspect = "life";
            s.invocationAspects.clear();
        }
    }
    auto ids = effectOptions(c, s, true);
    stable_sort(ids.begin(), ids.end(), [](auto& x, auto& y) {
        auto weight = [](auto& id) {
            auto kind = gameCatalog()["variants"][id]["kind"].asString();
            return kind == "damage"         ? 0
                   : kind == "cloak"        ? 1
                   : kind == "displacement" ? 2
                   : kind == "blessing"     ? 3
                                            : 4;
        };
        return weight(x) < weight(y);
    });
    for (auto& id : ids) {
        if (int(p.spells.size()) >= b.spellCount)
            break;
        s.effects = {makeEffect(id)};
        if (previewPsalm(p, b, d, &p).error.empty())
            b = evaluate(p);
    }
    if (!p.bound && selectedClassAbilityPoints(c, "Soulbound Sword")) {
        d.use = PsalmUse::Bound;
        s.targetItem = "sword";
        s.effects = {makeEffect("conjure_sword")};
        previewPsalm(p, b, d, &p);
    }
}
} // namespace thaumaturge
