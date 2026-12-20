#ifdef NDEBUG
#undef NDEBUG
#endif
#include <thaumaturge/session.hpp>
#include <thaumaturge/serialization.hpp>
#include <cassert>
#include <algorithm>
#include <iostream>
using namespace thaumaturge;
void completeChoices(CreationPlan& p) {
    if (p.race.empty())
        p.race = "human";
    if (p.profession.empty())
        p.profession = "warrior";
    p.identity = genderOptions(p.race).front();
    for (int i = 0; i < 20; i++) {
        auto b = evaluate(p);
        bool filled = false;
        for (auto& d : b.choices)
            if (p.picks[d.key].empty() && !d.options.empty()) {
                p.picks[d.key] = d.options.front();
                filled = true;
                break;
            }
        if (!filled)
            return;
    }
    assert(false);
}
void testRoute(std::string race, std::string job, std::string tenet = "", std::string ability = "") {
    CreationPlan p;
    p.race = race;
    p.profession = job;
    p.name = "Test";
    p.traits = {{"attractive", {}}, {"legendary", {}}, {"noble", {}}};
    if (!evaluate(p).hero.literate)
        p.traits.front().id = "literate";
    if (!tenet.empty()) {
        p.picks["tenet0"] = tenet;
        p.picks["power"] = ability;
    }
    completeChoices(p);
    assert(evaluate(p).frontier() >= Section::Psalms);
    suggestPsalms(p);
    distributeRanks(p);
    auto b = evaluate(p);
    if (!b.ready()) {
        for (auto& i : b.issues)
            std::cerr << race << "/" << job << " " << ability << ": " << i.reason << '\n';
    }
    assert(b.ready());
    if (!ability.empty())
        assert(selectedClassAbilityPoints(b.hero, ability));
    auto grants = startingSkillGrants(b.hero);
    for (auto& s : b.hero.skills) {
        int bonus = 0;
        for (auto& grant : grants)
            if (grant.skill == s.id && grant.specialization == s.specialization) {
                assert(!grant.source.empty());
                bonus += grant.points;
            }
        assert(bonus == s.bonus);
    }
    auto j = toJson(b.hero);
    assert(toJson(fromJsonValidated(j)) == j);
}
void testEditing() {
    CreationSession session;
    assert(!session.current.ready());
    CreationPlan p;
    p.name = "Aster";
    p.traits = {{"noble", {}}, {"attractive", {}}, {"legendary", {}}};
    completeChoices(p);
    distributeRanks(p);
    session.commit(p);
    const auto original = toJson(session.current.hero);
    assert(session.current.ready());
    auto trial = session.current.hero;
    std::string error;
    assert(purchaseStartingEquipment(trial, "pack", 1, "standard", error));
    assert(purchaseStartingEquipment(trial, "rope", 10, "standard", error));
    p.gear = trial.inventory;
    assert(!evaluate(p).ready());
    assert(evaluate(p).equipment.pockets == 10 * EncumbranceSubunitsPerEp);
    autoPack(p);
    assert(evaluate(p).equipment.pockets == 0);
    session.commit(p);
    auto& b = session.current;
    assert(b.ready() && b.equipment.contents.at("pack") == 10 * EncumbranceSubunitsPerEp);
    assert(b.hero.resources == 945 && b.equipment.load == EncumbranceSubunitsPerEp);
    p.gear.back().quantity++;
    assert(!evaluate(p).ready());
    session.undo();
    assert(toJson(b.hero) == original);
    session.redo();
    assert(b.hero.resources == 945);
    p = session.plan;
    p.gear.clear();
    session.commit(p);
    assert(toJson(b.hero) == original);
    trial = b.hero;
    assert(purchaseStartingEquipment(trial, "sword", 6, "standard", error));
    p.gear = trial.inventory;
    session.commit(p);
    assert(b.ready() && b.equipment.overloaded());
    p.gear.clear();
    p.profession = "magus";
    session.commit(p);
    assert(!b.ready() && b.spellCount == 3 && b.hero.inventory.front().id == "magus_grimoire");
    session.undo();
    assert(b.ready() && b.spellCount == 0);
    session.redo();
    assert(b.hero.inventory.size() == 1);
    p = session.plan;
    completeChoices(p);
    suggestPsalms(p);
    session.commit(p);
    assert(b.ready());
    auto magus = b.hero;
    magus.designs.psalms.push_back(magus.cantrips.at(0));
    magus.designs.nextRest = {0};
    auto saved = toJson(magus);
    auto read = fromJsonValidated(saved);
    assert(read.designs.nextRest == magus.designs.nextRest && read.memorizedPsalms.empty());
    assert(read.cantrips.size() == 3);
    magus.designs.nextRest.push_back(0);
    bool rejected = false;
    try {
        designJson(magus);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);
    auto old = b.hero.attributes;
    p.adjustments[0] = -1;
    p.adjustments[5] = 1;
    auto adjusted = evaluate(p);
    assert(adjusted.hero.attributes[0] == old[0] - 1);
    assert(adjusted.equipment.limit == b.equipment.limit + 1);
}

void testWorkshop() {
    CreationPlan p;
    p.name = "Aster";
    p.traits = {{"noble", {}}, {"attractive", {}}, {"legendary", {}}};
    completeChoices(p);
    distributeRanks(p);
    auto b = evaluate(p);
    PsalmDraft d;
    d.use = PsalmUse::Practice;
    auto& spell = d.spell;
    assert(spell.aspect.empty() && spell.effects.empty() && spell.mechanisms.empty());
    assert(!previewPsalm(p, b, d).error.empty());
    spell.aspect = "fire";
    spell.effects = {makeEffect("heat"), makeEffect("burning_field")};
    spell.mechanisms = {Projectile{}, Area{}};
    assert(!previewPsalm(p, b, d).error.empty());
    spell.delivery = Delivery::Series;
    bindEffect(spell.effects[0], Carrier::Projectile);
    bindEffect(spell.effects[1], Carrier::Area);
    auto v = previewPsalm(p, b, d);
    assert(v.error.empty() && v.spell.uriCost == 7);
    d.use = PsalmUse::BuyScroll;
    assert(!previewPsalm(p, b, d).error.empty());
    spell.mechanisms = {Contact{}};
    spell.delivery = Delivery::Single;
    assert(!previewPsalm(p, b, d).error.empty());
    spell.effects.resize(1);
    bindEffect(spell.effects[0], Carrier::Contact);
    CreationPlan next = p;
    assert(!previewPsalm(p, b, d, &next).error.empty());
    auto trial = b.hero;
    std::string error;
    assert(purchaseStartingEquipment(trial, "scroll", 1, "standard", error));
    next.gear.push_back(trial.inventory.back());
    b = evaluate(next);
    assert(b.ready() && b.hero.resources == 980);
    d.use = PsalmUse::Enchant;
    d.item = 0;
    assert(!previewPsalm(next, b, d).error.empty());
    d.use = PsalmUse::Written;
    d.index = -1;
    assert(previewPsalm(next, b, d, &next).error.empty());
    b = evaluate(next);
    assert(b.ready() && b.hero.inventory.front().writtenPsalms.size() == 1);
    assert(!previewPsalm(next, b, d).error.empty());
    auto json = toJson(b.hero);
    assert(toJson(fromJsonValidated(json)) == json);
}

void testDesigns() {
    CreationPlan p;
    p.name = "Ibis";
    p.traits = {{"attractive", {}}, {"legendary", {}}, {"noble", {}}};
    completeChoices(p);
    distributeRanks(p);
    auto c = evaluate(p).hero;
    auto invalid = [](auto fn) {
        try {
            fn();
        } catch (const std::exception&) {
            return true;
        }
        return false;
    };
    Formula f{"incendiary", "draught", "damage", "heat"};
    auto recipeBase = formulaJson(f);
    assert(!recipeBase.isMember("batch") && !recipeBase.isMember("rush") && !recipeBase.isMember("source_talents"));
    auto quote = brewQuote(f, {5, 3, {true, true, false}});
    assert(quote["dc"] == 25 && quote["seconds"] == 1350 && quote["reagents_ep"] == 37);
    assert(quote["use"]["onset_seconds"] == 600);
    assert(quote["tool"] == "alchemists_tools");
    const auto& catalog = gameCatalog()["alchemy"];
    for (auto& aspect : catalog["aspect"].getMemberNames())
        for (auto& delivery : catalog["delivery"].getMemberNames())
            for (auto& effect : catalog["effect"].getMemberNames()) {
                Formula choice{aspect, delivery, effect, {}};
                auto ids = formulaOptions(choice);
                for (auto& result : catalog["aspect"][aspect]["results"][effect]) {
                    choice.result = result.asString();
                    if (find(ids.begin(), ids.end(), choice.result) == ids.end()) {
                        assert(invalid([&] { formulaJson(choice); }));
                        continue;
                    }
                    auto recipe = formulaJson(choice);
                    assert(recipe["result"] == choice.result && recipe["dc"] == 15);
                    assert(recipe["reagents_ep"].asInt() > 0 && recipe["seconds"].asInt() > 0);
                    assert(!recipe["use"].empty());
                }
            }
    assert(formulaOptions({"incendiary", "grenade", "resistance", {}}).empty());
    assert(invalid([&] { formulaJson({"incendiary", "grenade", "resistance", "extinguish_fire"}); }));
    assert(invalid([&] { formulaJson({"incendiary", "draught", "formation", "ice_barrier"}); }));
    c.designs.formulas.push_back(f);
    assert(invalid([&] { brewQuote(f, {6}); }));
    assert(invalid([&] { brewQuote(f, {1, 9}); }));
    assert(invalid([&] { formulaJson({"incendiary", "oil", "formation", "vine_net"}); }));
    assert(invalid([&] { formulaJson({"toxin", "oil", "formation", ""}); }));
    Artifice a{"endless", "small", "intersection", "", 2};
    std::string err;
    auto& s = a.psalm;
    s.aspect = "fire";
    s.effects = {makeEffect("heat")};
    s.mechanisms = {Contact{}};
    assert(finalizePsalm(c, s, false, err));
    assert(s.name == "Touch of Flame");
    auto legacy = psalmJson(c, s);
    legacy["name"] = "Fire Heat Contact";
    assert(psalmJson(c, readPsalm(c, legacy)) == legacy);
    s.customName = "Brazier's Kiss";
    assert(finalizePsalm(c, s, false, err));
    assert(artificeJson(c, a)["dc"] == 23);
    auto test = a;
    test.power = "ley_line";
    test.charges = 5; // The maker of the existing enchantment need not be the artificer.
    test.psalm.mechanisms = {Projectile{2, false}};
    assert(finalizePsalm(c, test.psalm, false, err));
    assert(test.psalm.uriCost == 4);
    auto quoteItem = artificeJson(c, test);
    assert(quoteItem["dc"] == 25 && quoteItem["cooldown_seconds"] == 1200);
    test.vessel = "medium";
    assert(artificeJson(c, test)["cooldown_seconds"] == 0);
    test.powerLimit = 3;
    assert(artificeJson(c, test)["cooldown_seconds"] == 60);
    test.powerLimit = 1;
    assert(artificeJson(c, test)["cooldown_seconds"] == 3600);
    test.power = "intersection";
    assert(artificeJson(c, test)["dc"] == 20 && artificeJson(c, test)["cooldown_seconds"] == 3600);
    c.designs.artifices.push_back(test);
    test.powerLimit = -1;
    assert(invalid([&] { artificeJson(c, test); }));
    test.power.clear();
    assert(invalid([&] { artificeJson(c, test); }));
    s.customName.clear();
    assert(finalizePsalm(c, s, false, err));
    assert(artificeJson(c, a)["study_by_aspect"]["fire"] == "elemental");
    c.designs.artifices.push_back(a);
    c.designs.psalms.push_back(s);
    a.kind = "perpetual";
    a.vessel = "silver";
    a.power.clear();
    a.charges = 0;
    assert(invalid([&] { artificeJson(c, a); }));
    s.effects = {makeEffect("conjure_wall_small")};
    assert(finalizePsalm(c, s, false, err));
    assert(artificeJson(c, a)["dc"] == 13);
    a.powerLimit = 1;
    assert(invalid([&] { artificeJson(c, a); }));
    a.powerLimit = 0;
    a.command = true;
    assert(invalid([&] { artificeJson(c, a); }));
    auto magus = c;
    magus.characterClass = "magus";
    assert(artificeJson(magus, a)["dc"] == 16);
    a.command = false;
    c.designs.artifices.push_back(a);
    a.kind = "construct";
    a.vessel.clear();
    a.control = "attunement";
    assert(invalid([&] { artificeJson(c, a); }));
    std::get<ScalableEffect<EffectKind::Conjuration>>(s.effects[0]).increments = 1;
    assert(finalizePsalm(c, s, false, err));
    assert(artificeJson(c, a)["dc"] == 12);
    c.designs.artifices.push_back(a);
    auto json = toJson(c);
    assert(toJson(fromJsonValidated(json)) == json);
    for (auto field : {"batch", "source_talents", "rush"}) {
        auto forged = json;
        forged["designs"]["alchemy"][0][field] = 1;
        assert(invalid([&] { fromJsonValidated(forged); }));
    }
    json["designs"]["alchemy"][0]["dc"] = 1;
    assert(invalid([&] { fromJsonValidated(json); }));
    p.race = "atlantean";
    p.picks["racial_skill"] = "aim";
    p.picks["specialized"] = purposeOptions("aim").front();
    evaluate(p);
    assert(!p.picks.at("specialized").empty());
    p.picks["racial_skill"] = "healing";
    evaluate(p);
    assert(p.picks.at("specialized").empty());
}

void testHeartfire() {
    CreationPlan p;
    p.race = "drakari";
    p.profession = "warrior";
    p.name = "Ember";
    p.traits = {{"noble", {}}, {"attractive", {}}, {"legendary", {}}};
    completeChoices(p);
    distributeRanks(p);
    p.picks["heart"] = "light";
    assert(!evaluate(p).ready() && p.picks.at("heart").empty());
    for (auto id : {"fire", "earth", "air", "water"}) {
        p.picks["heart"] = id;
        auto build = evaluate(p);
        assert(build.ready() && !gameCatalog()["heartfire_descriptions"][id].asString().empty());
        auto json = toJson(build.hero);
        assert(!json.isMember("designs"));
        const auto& effects = json["racial_effects"];
        const auto& h = effects["heartfire"];
        assert(h["elemental_aspect"] == id && h["determined_by"] == "draconic_parentage");
        assert(h["requires_psalm"] == false && h["uri_spent"] == 0);
        assert(h["free_effect_uri_equivalent_limit"] == 2 && h["minor_fatigue_per_two_uri_over_limit"] == 1);
        assert(h["unlimited_duration"] == true && h["maximum_concurrent_applications"] == 1);
        const auto& loss = effects["extinguished"];
        assert(loss["active_at_creation"] == false && loss["death_within_days"] == 5);
        assert(loss["attribute_modifiers"]["strength"] == -5 && loss["attribute_modifiers"]["endurance"] == -5);
        assert(loss["loses_effects"][0] == "heartfire" && loss["loses_effects"][1] == "dragon_bones");
        assert(toJson(fromJsonValidated(json)) == json);
    }
    auto b = evaluate(p);
    auto json = toJson(b.hero);
    json["racial_choices"]["heartfire_aspect"] = "light";
    bool rejected = false;
    try {
        fromJsonValidated(json);
    } catch (const std::exception&) {
        rejected = true;
    }
    assert(rejected);
    auto withSource = b.hero;
    std::string error;
    assert(purchaseMundaneSource(withSource, "coal", 1, error, EquipmentPhase::Adventure));
    assert(recalculateEquipmentEncumbrance(withSource, error));
    rejected = false;
    try {
        fromJsonValidated(toJson(withSource));
    } catch (const std::exception&) {
        rejected = true;
    }
    assert(rejected);
}
int main() {
    testHeartfire();
    testDesigns();
    CreationPlan p;
    assert(evaluate(p).frontier() == Section::Race && p.race.empty());
    p.race = "pale_elf";
    assert(evaluate(p).hero.sexGenderContext == "ungendered");
    p.race = "orc";
    evaluate(p);
    assert(p.identity.empty());
    assert(p.picks.at("orc_guardian_spirit").empty());
    p.identity = "female";
    p.picks["orc_guardian_spirit"] = "mirror";
    assert(evaluate(p).frontier() == Section::Class);
    p.race = "golem";
    assert(evaluate(p).frontier() == Section::Race && p.identity == "ungendered" &&
           !p.picks.contains("orc_guardian_spirit"));
    auto incomplete = evaluate(p);
    for (auto& d : incomplete.choices)
        if (d.key.starts_with("lang:"))
            p.picks[d.key] = d.options.front();
    p.profession = "warrior";
    p.adjustments[1] = -1;
    assert(evaluate(p).frontier() == Section::Race);
    p.adjustments = {};
    p.picks["tenet0"] = "tower";
    p.picks["power"] = "Deflect";
    evaluate(p);
    assert(p.picks.at("power") == "Deflect");
    p.picks["tenet0"] = "slayer";
    evaluate(p);
    assert(p.picks.at("power").empty());
    p = {};
    p.race = "gorgon";
    p.profession = "ranger";
    completeChoices(p);
    auto ranger = evaluate(p);
    int beast = -1, prey = -1;
    for (int i = 0; i < int(ranger.choices.size()); ++i) {
        if (ranger.choices[i].key == "ranger_wildling")
            beast = i;
        if (ranger.choices[i].key == "prey")
            prey = i;
    }
    assert(beast >= 0 && prey > beast);
    assert(p.picks.at("lang:Regional language0") == "Abephon");
    p.picks["lang:Common language0"] = "Cathui";
    p.picks["biome"] = "marine & coastal";
    evaluate(p);
    assert(p.picks.at("lang:Regional language0").empty());
    assert(p.picks.at("habitat").empty() && !p.picks.contains("ranger_wildling"));
    p.profession = "scion";
    completeChoices(p);
    p.race = "atlantean";
    evaluate(p);
    assert(p.profession.empty() && !p.picks.contains("scion"));
    assert(p.picks.at("specialized").empty() && p.picks.at("racial_skill").empty());
    assert(genderOptions("pale_elf") == Options{"ungendered"});
    assert(genderOptions("human") == Options({"male", "female"}));
    testEditing();
    testWorkshop();
    for (auto& job : classDetails()) {
        for (auto& r : raceDefinitions())
            if (isClassAllowed(r.id, job.id))
                testRoute(r.id, job.id);
        for (auto& [t, list] : job.tierOneAbilities)
            for (auto& a : list)
                testRoute("human", job.id, t, a);
    }
}
